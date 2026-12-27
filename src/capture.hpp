#pragma once
#include "win.hpp"
#include "core.hpp"
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <mmreg.h>
#include <functional>
#include <future>
#include <thread>
#include <atomic>
#include <charconv>
#include <string_view>

// Capture audio from the current default playback device, never from the microphone.
struct CaptureAudio {
 ComPtr<IAudioClient> client;
 ComPtr<IAudioCaptureClient> source;
 std::ofstream raw;
 std::wstring format;
 UINT rate=0,channels=0,align=0;
 uint64_t written=0,epoch=0;
 bool failed=false;

 static uint64_t now100ns(){
  LARGE_INTEGER counter{},freq{};QueryPerformanceCounter(&counter);QueryPerformanceFrequency(&freq);
  return static_cast<uint64_t>(counter.QuadPart/freq.QuadPart)*10000000+
    static_cast<uint64_t>((counter.QuadPart%freq.QuadPart)*10000000/freq.QuadPart);
 }
 bool open(const std::wstring& path){
  failed=false;written=0;epoch=0;raw.clear();
  ComPtr<IMMDeviceEnumerator> devices;ComPtr<IMMDevice> device;
  if(FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,IID_PPV_ARGS(&devices)))||
     FAILED(devices->GetDefaultAudioEndpoint(eRender,eConsole,&device))||
     FAILED(device->Activate(__uuidof(IAudioClient),CLSCTX_ALL,nullptr,reinterpret_cast<void**>(client.GetAddressOf()))))return false;
  WAVEFORMATEX* mix=nullptr;
  if(FAILED(client->GetMixFormat(&mix)))return false;
  auto tag=static_cast<DWORD>(mix->wFormatTag);
  if(tag==WAVE_FORMAT_EXTENSIBLE&&mix->cbSize>=22)tag=reinterpret_cast<WAVEFORMATEXTENSIBLE*>(mix)->SubFormat.Data1;
  unsigned bits=mix->wBitsPerSample;
  format=tag==WAVE_FORMAT_IEEE_FLOAT&&bits==32?L"f32le":
    tag==WAVE_FORMAT_PCM&&bits==16?L"s16le":tag==WAVE_FORMAT_PCM&&bits==24?L"s24le":
    tag==WAVE_FORMAT_PCM&&bits==32?L"s32le":L"";
  rate=mix->nSamplesPerSec;channels=mix->nChannels;align=mix->nBlockAlign;
  HRESULT hr=format.empty()?E_FAIL:client->Initialize(AUDCLNT_SHAREMODE_SHARED,AUDCLNT_STREAMFLAGS_LOOPBACK,10000000,0,mix,nullptr);
  CoTaskMemFree(mix);
  if(FAILED(hr)||FAILED(client->GetService(IID_PPV_ARGS(&source))))return false;
  raw.open(std::filesystem::path(path),std::ios::binary);
  return static_cast<bool>(raw);
 }
 bool begin(){
  if(FAILED(client->Start())){failed=true;return false;}
  epoch=now100ns();return true;
 }
 void silence(uint64_t frames){
  const char zero[4096]{};
  while(frames&&raw){auto n=std::min<uint64_t>(frames,sizeof zero/align);
   raw.write(zero,static_cast<std::streamsize>(n*align));written+=n;frames-=n;}
 }
 void pump(){
  if(!source||failed||!epoch)return;
  for(;;){
   UINT pending=0,frames=0;DWORD flags=0;BYTE* data=nullptr;UINT64 timestamp=0;
   if(FAILED(source->GetNextPacketSize(&pending))){failed=true;return;}
   if(!pending)return;
   if(FAILED(source->GetBuffer(&data,&frames,&flags,nullptr,&timestamp))){failed=true;return;}
   uint64_t expected=written,skip=0;
   if(!(flags&AUDCLNT_BUFFERFLAGS_TIMESTAMP_ERROR)&&timestamp){
    expected=timestamp>epoch?(timestamp-epoch)*rate/10000000:0;
    if(timestamp<epoch)skip=std::min<uint64_t>(frames,(epoch-timestamp)*rate/10000000);
    else if(expected>written+rate/40&&expected-written<rate*60ull)silence(expected-written);
    else if(written>expected+rate/40)skip=std::min<uint64_t>(frames,written-expected);
   }
   uint64_t count=frames-skip;
   if(count&&data&&!(flags&AUDCLNT_BUFFERFLAGS_SILENT)){
    raw.write(reinterpret_cast<const char*>(data+skip*align),static_cast<std::streamsize>(count*align));written+=count;
   }else if(count)silence(count);
   source->ReleaseBuffer(frames);
   if(!raw){failed=true;return;}
  }
 }
 void close(bool pad=false){
  if(pad&&epoch){
   pump();auto elapsed=now100ns()-epoch,expected=elapsed*rate/10000000;
   if(!failed&&expected>written&&expected-written<rate*60ull)silence(expected-written);
   if(!raw)failed=true;
  }
  if(client&&epoch)client->Stop();
  source.Reset();client.Reset();epoch=0;
  if(raw.is_open()){raw.close();if(raw.fail())failed=true;}
 }
};

struct Recorder {
 HANDLE process=nullptr,input=nullptr,progress=nullptr;
 bool stopping=false,muxing=false,withAudio=false;
 std::wstring message=L"Ready",output,videoPath,audioPath,muxPath,workDir,exe,logPath;
 ULONGLONG started=0,stopDeadline=0;
 CaptureAudio audio;
 std::jthread audioWorker;
 std::atomic_bool audioGo=false;
 uint64_t audioStart=0,videoStart=0;
 std::string progressBuffer;

 explicit Recorder(std::wstring log={}):logPath(std::move(log)){}
 bool running()const{return process!=nullptr;}
 static std::wstring quoted(const std::wstring& text){return L"\""+text+L"\"";}
 static void remove(const std::wstring& path){std::error_code error;if(!path.empty())std::filesystem::remove(path,error);}
 void readVideoClock(){
  if(!progress)return;
  DWORD available=0,read=0;char bytes[1024];
  while(PeekNamedPipe(progress,nullptr,0,nullptr,&available,nullptr)&&available&&
        ReadFile(progress,bytes,std::min<DWORD>(available,sizeof bytes),&read,nullptr)&&read){
   progressBuffer.append(bytes,read);
   size_t eol=0;
   while((eol=progressBuffer.find('\n'))!=std::string::npos){
    constexpr std::string_view key="out_time_us=";
    if(progressBuffer.starts_with(key)){
     uint64_t us=0;auto begin=progressBuffer.data()+key.size();
     if(std::from_chars(begin,progressBuffer.data()+eol,us).ec==std::errc()&&us>0&&us<5000000){
      auto now=CaptureAudio::now100ns(),epoch=now-us*10;
      if(!videoStart||epoch<videoStart)videoStart=epoch;
     }
    }
    progressBuffer.erase(0,eol+1);
   }
   if(progressBuffer.size()>4096)progressBuffer.clear();
  }
 }
 std::wstring audioAlignment()const{
  if(!audioStart||!videoStart)return {};
  auto delta=static_cast<int64_t>(videoStart)-static_cast<int64_t>(audioStart);
  if(std::abs(delta)<200000||std::abs(delta)>30000000)return {};
  return (delta>0?L" -ss ":L" -itsoffset ")+std::to_wstring(std::abs(delta)/10000000.)+L" ";
 }
 bool prepareAudio(){
  audioGo=false;audioStart=videoStart=0;progressBuffer.clear();
  std::promise<bool> ready;auto result=ready.get_future();
  audioWorker=std::jthread([this,ready=std::move(ready)](std::stop_token stop)mutable{
   if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED))){ready.set_value(false);return;}
   bool available=false;
   try{available=audio.open(audioPath);}catch(const std::exception&){}
   ready.set_value(available);
   if(available){
    while(!audioGo.load()&&!stop.stop_requested())Sleep(2);
    if(!stop.stop_requested()){
     if(audio.begin())audioStart=audio.epoch;
     while(!stop.stop_requested()){audio.pump();readVideoClock();Sleep(10);}
    }
   }
   audio.close(audioGo.load());CoUninitialize();
  });
  return result.get();
 }
 void stopAudio(){
  if(audioWorker.joinable()){audioWorker.request_stop();audioWorker.join();}
 }
 bool publish(const std::wstring& temporary,const std::wstring& destination){
  if(!MoveFileW(temporary.c_str(),destination.c_str()))return false;
  output=destination;return true;
 }
 void recoverVideo(const std::wstring& prefix){
  auto recovery=std::filesystem::path(output).replace_extension().wstring()+L"-video.mp4";
  if(!publish(videoPath,recovery))output=videoPath;
  message=prefix+output;
 }
 bool spawn(const std::wstring& args,bool interactive){
  SECURITY_ATTRIBUTES sa{sizeof sa,nullptr,TRUE};HANDLE read=nullptr,write=nullptr,progressRead=nullptr,progressWrite=nullptr;
  if(interactive){
   if(!CreatePipe(&read,&write,&sa,0))return false;
   if(!SetHandleInformation(write,HANDLE_FLAG_INHERIT,0)){CloseHandle(read);CloseHandle(write);return false;}
  }else read=CreateFileW(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,nullptr);
  if(read==INVALID_HANDLE_VALUE)return false;
  auto log=logPath.empty()?configdir()+L"\\capture.log":logPath;
  HANDLE out=CreateFileW(log.c_str(),GENERIC_WRITE,FILE_SHARE_READ,&sa,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
  if(out==INVALID_HANDLE_VALUE){CloseHandle(read);if(write)CloseHandle(write);return false;}
  if(interactive&&withAudio&&(!CreatePipe(&progressRead,&progressWrite,&sa,0)||
     !SetHandleInformation(progressRead,HANDLE_FLAG_INHERIT,0))){
   if(progressRead)CloseHandle(progressRead);if(progressWrite)CloseHandle(progressWrite);
   CloseHandle(read);CloseHandle(write);CloseHandle(out);return false;
  }
  std::wstring cmd=quoted(exe)+L" -hide_banner -loglevel warning -n "+
   (progressWrite?L"-progress pipe:1 -stats_period 0.10 ":L"")+args;
  STARTUPINFOW si{sizeof si};si.dwFlags=STARTF_USESTDHANDLES;si.hStdInput=read;si.hStdOutput=progressWrite?progressWrite:out;si.hStdError=out;
  PROCESS_INFORMATION pi{};
  bool ok=CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi)!=FALSE;
  CloseHandle(read);CloseHandle(out);if(progressWrite)CloseHandle(progressWrite);
  if(!ok){if(write)CloseHandle(write);if(progressRead)CloseHandle(progressRead);return false;}
  CloseHandle(pi.hThread);process=pi.hProcess;input=write;progress=progressRead;return true;
 }
 void poll(){
  if(!process)return;
  if(WaitForSingleObject(process,0)!=WAIT_OBJECT_0){
   if(!stopping||GetTickCount64()<stopDeadline)return;
   TerminateProcess(process,ERROR_TIMEOUT);
   if(WaitForSingleObject(process,50)!=WAIT_OBJECT_0)return;
  }
  DWORD code=1;GetExitCodeProcess(process,&code);CloseHandle(process);process=nullptr;
  stopAudio();
  if(input){CloseHandle(input);input=nullptr;}
  if(progress){CloseHandle(progress);progress=nullptr;}
  if(muxing){
   if(code==0){
    if(publish(muxPath,output))message=L"Saved: "+output;
    else{output=muxPath;message=L"Recording saved to recovery folder: "+output;}
    remove(videoPath);remove(audioPath);
   }else{remove(muxPath);recoverVideo(L"Audio merge failed; video kept: ");remove(audioPath);}
  }else if(withAudio){
   if(code!=0){message=L"Recorder exited with code "+std::to_wstring(code)+L"; see capture.log";remove(audioPath);}
   else if(!audio.failed&&audio.written&&spawn(L"-nostdin -i "+quoted(videoPath)+audioAlignment()+L" -f "+audio.format+L" -ar "+
      std::to_wstring(audio.rate)+L" -ac "+std::to_wstring(audio.channels)+L" -i "+quoted(audioPath)+
      L" -map 0:v:0 -map 1:a:0 -c:v copy -c:a aac -af apad -shortest -movflags +faststart "+quoted(muxPath),false)){
    stopping=muxing=true;auto now=GetTickCount64();stopDeadline=now+std::clamp<ULONGLONG>((now-started)/3,30000,900000);
    message=L"Adding system audio…";return;
   }else{recoverVideo(L"System audio unavailable; video kept: ");remove(audioPath);}
  }else if(code==0){
   if(publish(videoPath,output))message=L"Saved: "+output;
   else{output=videoPath;message=L"Recording saved to recovery folder: "+output;}
  }else message=L"Recorder exited with code "+std::to_wstring(code)+L"; see capture.log";
  remove(workDir); // only removes the empty directory owned by this recording
  stopping=muxing=false;
 }
 void stop(){
  if(!process||stopping)return;
  stopping=true;stopDeadline=GetTickCount64()+10000;DWORD n=0;
  if(input){if(!WriteFile(input,"q\n",2,&n,nullptr)||n!=2)stopDeadline=GetTickCount64()+2000;CloseHandle(input);input=nullptr;}
  stopAudio();
  message=L"Finalizing recording…";
 }
 ~Recorder(){
  stop();
  for(int i=0;i<2&&process;++i){if(WaitForSingleObject(process,5000)!=WAIT_OBJECT_0){TerminateProcess(process,ERROR_CANCELLED);WaitForSingleObject(process,500);break;}poll();}
  if(process)CloseHandle(process);
  if(input)CloseHandle(input);
  if(progress)CloseHandle(progress);
 }
 static std::wstring directory(std::wstring folder={}){
  if(!folder.empty())return folder;
  PWSTR path=nullptr;
  if(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Videos,0,nullptr,&path))){folder=path;CoTaskMemFree(path);}
  else folder=configdir();
  return folder+L"\\DIsland";
 }
 void start(std::wstring executable,std::wstring folder,int fps,di::CaptureBounds area,bool includeAudio){
  poll();if(running())return;
  if(!area.valid()){message=L"Pick a larger recording area";return;}
  if(executable.empty()){
   wchar_t b[32768]{};DWORD n=SearchPathW(nullptr,L"ffmpeg.exe",nullptr,static_cast<DWORD>(std::size(b)),b,nullptr);
    if(!n||n>=std::size(b)){message=L"Install FFmpeg or choose it in Controls > Recorder setup";return;}executable=b;
  }
  exe=std::move(executable);
  folder=directory(std::move(folder));
  std::error_code ec;std::filesystem::create_directories(folder,ec);
  if(ec){message=L"Cannot create recording folder";return;}
  SYSTEMTIME t;GetLocalTime(&t);wchar_t stamp[64];swprintf(stamp,64,L"%04u%02u%02u-%02u%02u%02u-%03u",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds);
  auto stem=folder+L"\\DIsland-"+stamp;
  GUID id{};wchar_t uniqueness[40]{};
  if(FAILED(CoCreateGuid(&id))||!StringFromGUID2(id,uniqueness,static_cast<int>(std::size(uniqueness)))){
   message=L"Could not allocate a recording session";return;}
  auto directory=folder+L"\\.disland-"+uniqueness;
  if(!std::filesystem::create_directory(directory,ec)||ec){message=L"Could not create a private recording work folder";return;}
  workDir=std::move(directory);output=stem+L".mp4";videoPath=workDir+L"\\video.mp4";
  audioPath=workDir+L"\\audio.pcm";muxPath=workDir+L"\\combined.mp4";
  withAudio=includeAudio;
  if(withAudio&&!prepareAudio()){stopAudio();remove(audioPath);remove(workDir);message=L"System audio unavailable; nothing recorded";return;}
  std::wstring args=L"-f gdigrab -framerate "+std::to_wstring(std::clamp(fps,15,60))+L" -offset_x "+std::to_wstring(area.left)+
   L" -offset_y "+std::to_wstring(area.top)+L" -video_size "+std::to_wstring(area.right-area.left)+L"x"+
   std::to_wstring(area.bottom-area.top)+L" -i desktop -an -c:v libx264 -preset ultrafast -tune zerolatency -pix_fmt yuv420p "+quoted(videoPath);
   if(!spawn(args,true)){stopAudio();remove(audioPath);remove(workDir);message=L"Could not start FFmpeg; see Controls > Recorder setup";return;}
  started=GetTickCount64();audioGo=true;stopping=muxing=false;message=withAudio?L"Recording with system audio":L"Recording without audio";
 }
};

struct RegionPicker {
 HWND window=nullptr;
 RECT bounds{};
 POINT anchor{},point{};
 bool dragging=false;
 std::function<void(di::CaptureBounds)> done;
 ~RegionPicker(){if(window)DestroyWindow(window);}

 void finish(bool accept){
  if(!window)return;
  auto region=accept?di::captureBounds({bounds.left+anchor.x,bounds.top+anchor.y,bounds.left+point.x,bounds.top+point.y},
   {bounds.left,bounds.top,bounds.right,bounds.bottom}):di::CaptureBounds{};
  HWND h=window;window=nullptr;dragging=false;
  if(GetCapture()==h)ReleaseCapture();
  DestroyWindow(h);DwmFlush();
  auto callback=std::move(done);if(callback)callback(region);
 }
 static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
  auto*p=reinterpret_cast<RegionPicker*>(GetWindowLongPtrW(h,GWLP_USERDATA));
  if(m==WM_NCCREATE){p=static_cast<RegionPicker*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(p));}
  if(!p)return DefWindowProcW(h,m,w,l);
  switch(m){
  case WM_ERASEBKGND:return 1;
  case WM_LBUTTONDOWN:p->anchor=p->point={GET_X_LPARAM(l),GET_Y_LPARAM(l)};p->dragging=true;SetCapture(h);InvalidateRect(h,nullptr,FALSE);return 0;
  case WM_MOUSEMOVE:if(p->dragging){p->point={GET_X_LPARAM(l),GET_Y_LPARAM(l)};InvalidateRect(h,nullptr,FALSE);}return 0;
  case WM_LBUTTONUP:if(p->dragging){p->point={GET_X_LPARAM(l),GET_Y_LPARAM(l)};p->finish(true);}return 0;
  case WM_RBUTTONUP:case WM_CLOSE:p->finish(false);return 0;
  case WM_KEYDOWN:if(w==VK_ESCAPE){p->finish(false);return 0;}break;
  case WM_CAPTURECHANGED:if(p->dragging)p->finish(false);return 0;
  case WM_PAINT:{
   PAINTSTRUCT ps{};auto dc=BeginPaint(h,&ps);RECT r{};GetClientRect(h,&r);
   FillRect(dc,&r,reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
   if(p->dragging){RECT box{std::min(p->anchor.x,p->point.x),std::min(p->anchor.y,p->point.y),std::max(p->anchor.x,p->point.x),std::max(p->anchor.y,p->point.y)};
    auto border=CreateSolidBrush(RGB(101,208,190));FrameRect(dc,&box,border);DeleteObject(border);
   }
   SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(255,255,255));r.top+=40;
   DrawTextW(dc,L"Drag to record a region  ·  Esc to cancel",-1,&r,DT_TOP|DT_CENTER|DT_SINGLELINE);
   EndPaint(h,&ps);return 0;
  }}
  return DefWindowProcW(h,m,w,l);
 }
 bool show(RECT area,std::function<void(di::CaptureBounds)> callback){
  if(window)return false;
  bounds=area;done=std::move(callback);auto instance=GetModuleHandleW(nullptr);
  WNDCLASSW cls{};cls.hInstance=instance;cls.lpfnWndProc=proc;cls.hCursor=LoadCursorW(nullptr,IDC_CROSS);cls.lpszClassName=L"DIslandRegionPicker";RegisterClassW(&cls);
  window=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_LAYERED,cls.lpszClassName,L"DIsland region selection",WS_POPUP,
   area.left,area.top,area.right-area.left,area.bottom-area.top,nullptr,nullptr,instance,this);
  if(!window){done={};return false;}
  SetLayeredWindowAttributes(window,0,145,LWA_ALPHA);
  ShowWindow(window,SW_SHOW);SetForegroundWindow(window);SetFocus(window);return true;
 }
};
