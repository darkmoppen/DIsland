#pragma once
#include <d3dcompiler.h>
#include <condition_variable>
#include <future>
#pragma comment(lib,"d3dcompiler.lib")
#pragma comment(lib,"d3d11.lib")
#pragma comment(lib,"dxgi.lib")
#pragma comment(lib,"dcomp.lib")
#pragma comment(lib,"dwmapi.lib")
#pragma comment(lib,"windowscodecs.lib")
#pragma comment(lib,"ole32.lib")
#pragma comment(lib,"uuid.lib")

namespace wallpaper {
inline void log(const char* message){
 OutputDebugStringA(("[DIsland wallpaper] "+std::string(message)+"\n").c_str());
}
constexpr UINT done=WM_APP+117;
constexpr int rates[]={0,30,60,90,120,144};
struct Request {
 HWND owner{};
 unsigned id{},display{};
 std::wstring path;
 int mode{},effect{},ms=1200,fps{},origin{},x=50,y=50,angle=30,soft=5,easing=2;
 int x1=25,y1=10,x2=25,y2=100,amplitude=8,frequency=3,count=12;
 POINT point{};
 bool sync{},preview{};
};
struct Vec {float x,y,z,w;};
struct Params {Vec oldMap,newMap,background,geometry,motion,style,detail;};
inline Vec mapping(RECT monitor,RECT desktop,int mode,float iw,float ih){
 RECT r=mode==5?desktop:monitor;
 float w=float(r.right-r.left),h=float(r.bottom-r.top);
 float scale=mode==3?std::min(w/iw,h/ih):std::max(w/iw,h/ih);
 if(mode==2){iw=w;ih=h;}
 if(mode>=3){iw*=scale;ih*=scale;}
 float x=mode==1?0:r.left+floorf((w-iw)/2),y=mode==1?0:r.top+floorf((h-ih)/2);
 return {(monitor.left-x)/iw,(monitor.top-y)/ih,1/iw,1/ih};
}
constexpr char shader[]=R"shader(
cbuffer Params {
 float4 oldMap,newMap,bg,geometry,motion,style,detail;
};
Texture2D beforeImage:register(t0),afterImage:register(t1);
SamplerState linearClamp:register(s0);
float4 vs(uint id:SV_VertexID):SV_Position {
 return float4(id==2?3:-1,id==1?3:-1,0,1);
}
float3 wallpaperColor(Texture2D tex,float2 p,float4 transform,float tile) {
 float2 uv=transform.xy+p*transform.zw;
 if(tile)uv=frac(uv);
 if(any(uv<0)||any(uv>1))return bg.rgb;
 float4 c=tex.SampleLevel(linearClamp,uv,0);
 return c.rgb+bg.rgb*(1-c.a);
}
float4 ps(float4 pos:SV_Position):SV_Target {
 float3 a=wallpaperColor(beforeImage,pos.xy,oldMap,bg.w);
 float3 b=wallpaperColor(afterImage,pos.xy,newMap,detail.w);
 float t=motion.z;
 if(t<=0)return float4(a,1);
 if(t>=1)return float4(b,1);
 int fx=(int)motion.w;
 float2 size=geometry.zw,p=geometry.xy+pos.xy,center=motion.xy;
 float radius=length(max(center,size-center));
 float r=length(p-center);
 float s=min(size.x,size.y),edge=.75+style.y*s*.12;
 float d=0;
 if(fx==1||fx==9) {
  d=lerp(-edge,radius+edge,t)-r;
  if(fx==9)d+=sin(r*36/s-t*15)*sin(t*3.141593)*s*.054;
 } else if(fx==3)d=r-lerp(radius+edge,-edge,t);
 else if(fx==2){
  float amp=style.z*s;
  d=p.y-lerp(size.y+amp+edge,-amp-edge,t)+amp*sin(6.283185*(style.w*p.x/size.x-t));
 } else if(fx==4){
  float pitch=dot(abs(float2(cos(style.x),sin(style.x))),size)/detail.x;
  float u=dot(p-size*.5,float2(cos(style.x),sin(style.x)))/pitch;
  edge=min(edge,pitch*.2);
  d=lerp(-edge,pitch*.5+edge,t)-abs(frac(u)-.5)*pitch;
 } else if(fx==7||fx==8){
  float2 dir=float2(cos(style.x),sin(style.x));
  float reach=dot(abs(dir),size)*.5+edge;
  d=lerp(-reach,reach,t)-dot(dir,p-size*.5);
 } else if(fx==10){
  uint2 cell=(uint2)floor(p/max(2,s/128));
  uint hash=cell.x*1597334677u+cell.y*3812015801u;
  hash=(hash^(hash>>16))*2246822519u;
  d=lerp(-edge,s+edge,t)-s*((hash>>8)/16777216.0);
 }
 float blend=fx==6?t:smoothstep(-edge,edge,d);
 return float4(lerp(a,b,blend),1);
}
)shader";
struct Image {
 ComPtr<ID3D11ShaderResourceView> view;
 UINT w{},h{};
};
struct Renderer {
 ComPtr<ID3D11Device> device;
 ComPtr<ID3D11DeviceContext> context;
 ComPtr<ID3D11VertexShader> vs;
 ComPtr<ID3D11PixelShader> ps;
 ComPtr<ID3D11Buffer> buffer;
 ComPtr<ID3D11SamplerState> sampler;
 ComPtr<IWICImagingFactory> wic;
 Renderer(D3D_DRIVER_TYPE type=D3D_DRIVER_TYPE_HARDWARE){
  ck(D3D11CreateDevice(nullptr,type,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context));
  auto compile=[](const char* entry,const char* profile){
   ComPtr<ID3DBlob> code,errors;
   HRESULT hr=D3DCompile(shader,sizeof(shader)-1,nullptr,nullptr,nullptr,entry,profile,D3DCOMPILE_ENABLE_STRICTNESS,0,&code,&errors);
   if(errors)log(static_cast<char*>(errors->GetBufferPointer()));
   ck(hr);return code;
  };
  auto v=compile("vs","vs_4_0"),p=compile("ps","ps_4_0");
  ck(device->CreateVertexShader(v->GetBufferPointer(),v->GetBufferSize(),nullptr,&vs));
  ck(device->CreatePixelShader(p->GetBufferPointer(),p->GetBufferSize(),nullptr,&ps));
  D3D11_BUFFER_DESC b{};b.ByteWidth=sizeof(Params);b.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
  ck(device->CreateBuffer(&b,nullptr,&buffer));
  D3D11_SAMPLER_DESC s{};s.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;s.MaxAnisotropy=1;
  s.AddressU=s.AddressV=s.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;s.ComparisonFunc=D3D11_COMPARISON_NEVER;
  ck(device->CreateSamplerState(&s,&sampler));
  context->VSSetShader(vs.Get(),nullptr,0);context->PSSetShader(ps.Get(),nullptr,0);
  context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
  context->PSSetConstantBuffers(0,1,buffer.GetAddressOf());context->PSSetSamplers(0,1,sampler.GetAddressOf());
  ck(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic)));
 }
 Image upload(UINT w,UINT h,const void* bytes){
  D3D11_TEXTURE2D_DESC desc{};
  desc.Width=w;desc.Height=h;desc.MipLevels=desc.ArraySize=desc.SampleDesc.Count=1;
  desc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;desc.Usage=D3D11_USAGE_IMMUTABLE;desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
  D3D11_SUBRESOURCE_DATA data{bytes,w*4,0};ComPtr<ID3D11Texture2D> texture;
  ck(device->CreateTexture2D(&desc,&data,&texture));
  Image img;img.w=w;img.h=h;ck(device->CreateShaderResourceView(texture.Get(),nullptr,&img.view));return img;
 }
 Image decode(const std::wstring& path){
  ComPtr<IWICBitmapDecoder> decoder;ComPtr<IWICBitmapFrameDecode> frame;ComPtr<IWICFormatConverter> converter;
  ck(wic->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&decoder));
  ck(decoder->GetFrame(0,&frame));UINT w,h;ck(frame->GetSize(&w,&h));
  if(!w||!h||w>16384||h>16384||w*h>100000000)throw std::runtime_error("unsupported image dimensions");
  ck(wic->CreateFormatConverter(&converter));
  ck(converter->Initialize(frame.Get(),GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
  std::vector<BYTE> bytes(w*h*4);ck(converter->CopyPixels(nullptr,w*4,UINT(bytes.size()),bytes.data()));
  auto image=upload(w,h,bytes.data());log("texture uploaded");return image;
 }
 void draw(ID3D11RenderTargetView* target,float width,float height,const Image& old,const Image& next,const Params& params){
  D3D11_VIEWPORT viewport{0,0,width,height,0,1};
  context->RSSetViewports(1,&viewport);context->OMSetRenderTargets(1,&target,nullptr);
  ID3D11ShaderResourceView* images[]={old.view.Get(),next.view.Get()};
  context->PSSetShaderResources(0,2,images);
  context->UpdateSubresource(buffer.Get(),0,nullptr,&params,0,0);
  context->Draw(3,0);
 }
};

inline HWND desktopHost(){
 HWND prog=FindWindowW(L"Progman",nullptr);
 DWORD pid{};GetWindowThreadProcessId(GetShellWindow(),&pid);
 auto shell=[&](HWND h){DWORD owner{};return h&&pid&&GetWindowThreadProcessId(h,&owner)&&owner==pid;};
 if(!shell(prog))return nullptr;
 // Raised desktop: wallpaper WorkerW is a sibling below DefView inside Progman.
 if(HWND icons=FindWindowExW(prog,nullptr,L"SHELLDLL_DefView",nullptr)){
  HWND worker=FindWindowExW(prog,icons,L"WorkerW",nullptr);
  if(shell(worker)&&IsWindowVisible(worker))return worker;
 }
 // Classic desktop: a separate WorkerW follows the icon host in Z order.
 for(HWND h=GetTopWindow(nullptr);h;h=GetWindow(h,GW_HWNDNEXT)){
  if(!shell(h)||!FindWindowExW(h,nullptr,L"SHELLDLL_DefView",nullptr))continue;
  HWND worker=FindWindowExW(nullptr,h,L"WorkerW",nullptr);
  if(shell(worker)&&IsWindowVisible(worker)&&!FindWindowExW(worker,nullptr,L"SHELLDLL_DefView",nullptr))return worker;
  break;
 }
 return nullptr;
}
inline HWND acquireHost(){
 if(auto h=desktopHost())return h;
 if(auto prog=FindWindowW(L"Progman",nullptr))
  SendMessageTimeoutW(prog,0x052c,0xd,1,SMTO_ABORTIFHUNG|SMTO_BLOCK,500,nullptr);
 return desktopHost();
}
inline LRESULT CALLBACK surfaceProc(HWND h,UINT m,WPARAM w,LPARAM l){
 if(m==WM_NCHITTEST)return HTTRANSPARENT;
 if(m==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
 if(m==WM_ERASEBKGND)return 1;
 return DefWindowProcW(h,m,w,l);
}
struct Surface {
 RECT rect{};
 HWND hwnd{};
 std::wstring monitor;
 Image old;
 Params params{};
 ComPtr<IDXGISwapChain1> chain;
 ComPtr<ID3D11RenderTargetView> target;
 ComPtr<IDCompositionTarget> root;
 ComPtr<IDCompositionVisual> visual;
 ~Surface(){if(hwnd&&IsWindow(hwnd))DestroyWindow(hwnd);}
 void create(HWND host,Renderer& gpu,IDXGIFactory2* factory,IDCompositionDevice* composition){
  WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);wc.lpfnWndProc=surfaceProc;wc.lpszClassName=L"DIslandDesktopTransition";
  if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)throw std::runtime_error("surface class");
  POINT at{rect.left,rect.top};RECT bounds{};
  int w=rect.right-rect.left,h=rect.bottom-rect.top;
  if(!ScreenToClient(host,&at)||!GetClientRect(host,&bounds)||at.x<0||at.y<0||at.x+w>bounds.right||at.y+h>bounds.bottom)
   throw std::runtime_error("desktop host does not cover monitor");
  hwnd=CreateWindowExW(WS_EX_NOREDIRECTIONBITMAP|WS_EX_NOACTIVATE|WS_EX_TRANSPARENT,wc.lpszClassName,L"",
   WS_CHILD|WS_DISABLED,at.x,at.y,w,h,host,nullptr,wc.hInstance,nullptr);
  RECT actual{};
  if(!hwnd||!GetWindowRect(hwnd,&actual)||!EqualRect(&rect,&actual))throw std::runtime_error("desktop child geometry");
  DXGI_SWAP_CHAIN_DESC1 desc{};desc.Width=w;desc.Height=h;desc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;
  desc.SampleDesc.Count=1;desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;desc.BufferCount=2;
  desc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;desc.AlphaMode=DXGI_ALPHA_MODE_PREMULTIPLIED;
  ck(factory->CreateSwapChainForComposition(gpu.device.Get(),&desc,nullptr,&chain));
  ComPtr<ID3D11Texture2D> back;ck(chain->GetBuffer(0,IID_PPV_ARGS(&back)));
  ck(gpu.device->CreateRenderTargetView(back.Get(),nullptr,&target));
  ck(composition->CreateTargetForHwnd(hwnd,FALSE,&root));ck(composition->CreateVisual(&visual));
  ck(visual->SetContent(chain.Get()));ck(root->SetRoot(visual.Get()));
 }
};
inline std::wstring wallpaperPath(IDesktopWallpaper* api,LPCWSTR monitor){
 LPWSTR p{};ck(api->GetWallpaper(monitor,&p));
 std::wstring value=p?p:L"";CoTaskMemFree(p);return value;
}
inline Params parameters(const Request& q,RECT rect,RECT desk,const Image& old,const Image& next,int mode,COLORREF bg){
 RECT area=q.sync?desk:rect;
 float w=float(area.right-area.left),h=float(area.bottom-area.top);
 float x=w*.5f,y=h*.5f;
 if(q.origin==1||q.origin==2){x=std::clamp(float(q.point.x-area.left),0.f,w);y=std::clamp(float(q.point.y-area.top),0.f,h);}
 if(q.origin>=3){x=w*q.x/100;y=h*q.y/100;}
 int angle=q.effect==7?((q.angle+45)/90)*90:q.angle;
 return {mapping(rect,desk,mode,float(old.w),float(old.h)),mapping(rect,desk,q.mode,float(next.w),float(next.h)),
  {GetRValue(bg)/255.f,GetGValue(bg)/255.f,GetBValue(bg)/255.f,float(mode==1)},
  {float(rect.left-area.left),float(rect.top-area.top),w,h},{x,y,0,float(q.effect)},
  {angle*.01745329252f,q.soft*.01f,q.amplitude*.01f,float(q.frequency)},{float(q.count),0,0,float(q.mode==1)}};
}

class Engine {
 std::mutex lock;
 std::condition_variable wake;
 Request pending;
 bool stopping=false;
 std::thread worker;
 std::atomic<unsigned> generation{},display{};
 bool current(const Request& q)const{return generation==q.id;}
 bool commit(const Request& q){
  if(!current(q))return false;
  ComPtr<IDesktopWallpaper> api;
  if(FAILED(CoCreateInstance(CLSID_DesktopWallpaper,nullptr,CLSCTX_ALL,IID_PPV_ARGS(&api))))return false;
  DESKTOP_WALLPAPER_POSITION position{};
  if(!current(q))return false;
  if(FAILED(api->GetPosition(&position))||int(position)!=q.mode)
   if(FAILED(api->SetPosition(static_cast<DESKTOP_WALLPAPER_POSITION>(q.mode))))return false;
  if(!current(q))return false;
  bool ok=SUCCEEDED(api->SetWallpaper(nullptr,q.path.c_str()));
  log(ok?"Windows wallpaper committed":"Windows wallpaper failed");return ok;
 }
 bool animate(const Request& q,std::shared_future<bool>& applied){
  ComPtr<IDesktopWallpaper> api;
  ck(CoCreateInstance(CLSID_DesktopWallpaper,nullptr,CLSCTX_ALL,IID_PPV_ARGS(&api)));
  DESKTOP_WALLPAPER_POSITION mode{};COLORREF bg{};UINT n{};
  ck(api->GetPosition(&mode));ck(api->GetBackgroundColor(&bg));ck(api->GetMonitorDevicePathCount(&n));
  RECT desk{GetSystemMetrics(SM_XVIRTUALSCREEN),GetSystemMetrics(SM_YVIRTUALSCREEN)};
  desk.right=desk.left+GetSystemMetrics(SM_CXVIRTUALSCREEN);desk.bottom=desk.top+GetSystemMetrics(SM_CYVIRTUALSCREEN);
  Renderer gpu;
  ComPtr<IDXGIDevice> dx;ComPtr<IDXGIAdapter> adapter;ComPtr<IDXGIFactory2> factory;ComPtr<IDCompositionDevice> comp;
  ck(gpu.device.As(&dx));ck(dx->GetAdapter(&adapter));ck(adapter->GetParent(IID_PPV_ARGS(&factory)));
  ck(DCompositionCreateDevice(dx.Get(),IID_PPV_ARGS(&comp)));
  log("loading incoming texture");auto next=gpu.decode(q.path);
  std::vector<std::unique_ptr<Surface>> screens;
  std::map<std::wstring,Image> cache;
  for(UINT i=0;i<n;++i){
   if(!current(q))return false;
   LPWSTR name{};ck(api->GetMonitorDevicePathAt(i,&name));
   auto screen=std::make_unique<Surface>();screen->monitor=name;CoTaskMemFree(name);
   HRESULT hr=api->GetMonitorRECT(screen->monitor.c_str(),&screen->rect);
   ck(hr);if(hr==S_FALSE||IsRectEmpty(&screen->rect))continue;
   auto path=wallpaperPath(api.Get(),screen->monitor.c_str());
   if(path.empty())throw std::runtime_error("no current static image");
   if(!cache.contains(path)){log("loading current texture");cache.emplace(path,gpu.decode(path));}
   screen->old=cache.at(path);
   screen->params=parameters(q,screen->rect,desk,screen->old,next,mode,bg);
   screens.push_back(std::move(screen));
  }
  if(screens.empty()||screens.size()!=size_t(GetSystemMetrics(SM_CMONITORS)))throw std::runtime_error("monitor topology mismatch");
  if(!current(q))return false;
  HWND host=acquireHost();
  if(!host)throw std::runtime_error("no safe desktop host");
  for(auto& s:screens)s->create(host,gpu,factory.Get(),comp.Get());
  log("desktop surfaces hosted");
  auto frame=[&](float t){
   MSG msg{};while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE))DispatchMessageW(&msg);
   if(q.display!=display||!IsWindow(host))throw std::runtime_error("display or Explorer changed");
   for(auto& s:screens){
    if(GetParent(s->hwnd)!=host)throw std::runtime_error("lost desktop child");
    s->params.motion.z=t;
    gpu.draw(s->target.Get(),float(s->rect.right-s->rect.left),float(s->rect.bottom-s->rect.top),s->old,next,s->params);
    ck(s->chain->Present(0,0));
   }
   ck(comp->Commit());ck(DwmFlush());
  };
  frame(0);ck(comp->WaitForCommitCompletion());
  if(!current(q))return false;
  for(auto& s:screens){
   ShowWindow(s->hwnd,SW_SHOWNOACTIVATE);
   if(!IsWindowVisible(s->hwnd))throw std::runtime_error("desktop surface hidden");
  }
  ck(DwmFlush());log("old wallpaper first frame presented");
  if(!q.preview)applied=std::async(std::launch::async,[this,&q]{
   if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))return false;
   bool result=commit(q);CoUninitialize();return result;
  });
  using Clock=std::chrono::steady_clock;
  auto start=Clock::now();
  double deadline=0;
  bool committed=false;
  for(;;){
   if(!current(q))return false;
   if(!committed&&applied.valid()&&applied.wait_for(0ms)==std::future_status::ready){
    committed=applied.get();if(!committed)return false;
   }
   double elapsed=std::chrono::duration<double>(Clock::now()-start).count();
   double duration=q.ms*.001;
   bool end=elapsed>=duration*(q.preview?2:1);
   if(!end&&elapsed<deadline){ck(DwmFlush());continue;}
   if(q.fps)deadline=(floor(elapsed*q.fps)+1)/q.fps;
   double time=q.preview&&elapsed>duration?2*duration-elapsed:elapsed;
   frame(float(di::transitionProgress(time,q.ms,q.easing,q.x1*.01,q.y1*.01,q.x2*.01,q.y2*.01)));
   if(end)break;
  }
  if(!committed&&applied.valid()){
   while(applied.wait_for(0ms)!=std::future_status::ready){
    if(!current(q))return false;
    ck(DwmFlush());
   }
   committed=applied.get();
  }
  if(!q.preview&&!committed)return false;
  if(!q.preview){
   auto limit=Clock::now()+2s;
   for(;;){
    if(!current(q))return false;
    bool match=SUCCEEDED(api->GetPosition(&mode))&&int(mode)==q.mode;
    for(auto& s:screens)match=match&&!_wcsicmp(wallpaperPath(api.Get(),s->monitor.c_str()).c_str(),q.path.c_str());
    if(match)break;
    if(Clock::now()>=limit){log("handoff path unconfirmed");break;}
    ck(DwmFlush());
   }
  }
  ck(comp->WaitForCommitCompletion());ck(DwmFlush());
  log("transition completed");return true;
 }
 void process(const Request& q){
  log("activation");
  bool ok=false;
  std::shared_future<bool> applied;
  if(q.effect){
   try{ok=animate(q,applied);}
   catch(const std::exception& e){
    log("animation fallback");log(e.what());
    if(applied.valid())ok=applied.get();
    else if(!q.preview)ok=commit(q);
   }
  }else{log("skipped: off, reduced motion or live provider");if(!q.preview)ok=commit(q);}
  if(current(q))PostMessageW(q.owner,done,q.id,ok?(q.preview?2:1):0);
  else log("superseded");
 }
 void run(){
  auto hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
  for(;;){
   std::unique_lock guard(lock);
   wake.wait(guard,[this]{return stopping||pending.id;});
   if(stopping)break;
   Request q=std::move(pending);pending={};guard.unlock();
   process(q);
  }
  if(SUCCEEDED(hr))CoUninitialize();
 }
public:
 ~Engine(){
  {std::lock_guard guard(lock);stopping=true;++generation;}
  wake.notify_one();if(worker.joinable())worker.join();
 }
 void cancel(){std::lock_guard guard(lock);++generation;pending={};}
 void displayChanged(){++display;}
 bool latest(WPARAM id)const{return generation==id;}
 void submit(Request q){
  std::lock_guard guard(lock);
  if(!worker.joinable())worker=std::thread([this]{run();});
  q.id=++generation;q.display=display.load();pending=std::move(q);wake.notify_one();
 }
};
}
