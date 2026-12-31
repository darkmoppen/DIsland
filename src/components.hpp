#pragma once
// Optional packages are provisioned on explicit request only.
namespace di::components {
namespace fs=std::filesystem;
enum class Kind { Frame, Lively, FFmpeg };
inline bool present(const fs::path& path){
 std::error_code ec;
 return path.is_absolute()&&fs::is_regular_file(path,ec);
}
inline fs::path managed(Kind kind){
 auto root=fs::path(configdir())/L"Dependencies";
 if(kind==Kind::Frame)return root/L"frame-3.3.0/bin/frame-tools.exe";
 if(kind==Kind::FFmpeg)return root/L"ffmpeg-9.1/ffmpeg-9.1-essentials_build/bin/ffmpeg.exe";
 return {};
}
inline fs::path workerPath(fs::path picked){
 if(_wcsicmp(picked.filename().c_str(),L"frame-rust.exe")==0)picked=picked.parent_path()/L"bin/frame-tools.exe";
 if(_wcsicmp(picked.filename().c_str(),L"frame-tools.exe")||!present(picked)||!present(picked.parent_path()/L"libmpv-2.dll"))return {};
 return picked.make_preferred();
}
inline std::wstring detect(Kind kind,const std::wstring& user){
 auto local=fs::path(configdir()).parent_path();
 if(kind==Kind::Frame){
  for(auto path:{fs::path(user),managed(kind),local/L"Programs/frame-rust/bin/frame-tools.exe"}){
   const auto exe=workerPath(path);if(!exe.empty())return exe.wstring();
  }
  return {};
 }
 if(present(user))return user;
 if(kind==Kind::Lively){
  for(auto hive:{HKEY_CURRENT_USER,HKEY_LOCAL_MACHINE}){
   auto dir=reg(hive,L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\{E3E43E1B-DEC8-44BF-84A6-243DBA3F2CB1}_is1",L"InstallLocation");
   auto candidate=fs::path(dir)/L"Lively.exe";
   if(present(candidate))return candidate.wstring();
  }
  for(auto path:{local/L"Programs/Lively Wallpaper/Lively.exe",fs::path(L"C:/Program Files/Lively Wallpaper/Lively.exe"),
      fs::path(L"C:/Program Files (x86)/Lively Wallpaper/Lively.exe"),local/L"Microsoft/WindowsApps/livelycu.exe"})
   if(present(path))return path.make_preferred().wstring();
  return {};
 }
 auto path=managed(kind);if(present(path))return path.make_preferred().wstring();
 // Do not auto-run a binary from the current working directory.
 std::wstring dirs(32768,L'\0');
 auto n=GetEnvironmentVariableW(L"PATH",dirs.data(),DWORD(dirs.size()));
 if(n&&n<dirs.size()){
  std::wistringstream input(dirs.substr(0,n));std::wstring folder;
  while(std::getline(input,folder,L';')){
   if(folder.size()>1&&folder.front()==L'"'&&folder.back()==L'"')folder=folder.substr(1,folder.size()-2);
   auto exe=fs::path(folder)/L"ffmpeg.exe";if(present(exe))return exe.wstring();
  }
 }
 return {};
}
struct Setup {
 fs::path dir;
 HANDLE child{};
 bool cancelled=false;
 ~Setup(){
  if(child){
   const bool done=WaitForSingleObject(child,0)==WAIT_OBJECT_0;CloseHandle(child);
   if(!done)return;
  }
  std::error_code ec;if(!dir.empty())fs::remove_all(dir,ec);
 }
 int wait(HWND owner){
  di::Popup box{L"Optional setup",L"Preparing download...",{{IDCANCEL,L"Cancel"}}};
  box.progress=[this](di::Popup& ui,bool cancel){
   if(WaitForSingleObject(child,0)==WAIT_OBJECT_0){
    DWORD exitCode=1;GetExitCodeProcess(child,&exitCode);
    ui.result=cancelled?2:int(exitCode);ui.done=true;return;
   }
   if(cancel&&ui.rows.front().id){
    std::ofstream(dir/L"cancel").put('1');cancelled=true;
    ui.body=L"Cancelling download...";ui.rows.front().id=0;
   }
   if(cancelled)return;
   std::ifstream in(dir/L"progress");std::string line;
   if(std::getline(in,line)&&!line.empty()){
    ui.body=utf8(line);
    if(line.starts_with("Complete")||line.starts_with("Finishing"))ui.rows.front()={0,L"Finishing setup"};
   }
  };
  int result=box.show(owner);
  return box.done?result:-1;
 }
 bool install(HWND owner,Kind kind,bool recording){
  const auto label=kind==Kind::Frame?L"Frame":kind==Kind::Lively?L"Lively":L"FFmpeg";
  auto message=kind==Kind::Frame?
   L"Download Frame Rust 3.3.0 from GitHub (54 MB) for this Windows account and use its wallpaper worker?":
   kind==Kind::Lively?L"Download Lively Wallpaper 2.2.1.0 from GitHub (218 MB) and open its installer? Choose the default folder for automatic detection.":
   recording?L"Recording needs FFmpeg. Download FFmpeg 9.1 Essentials from gyan.dev (120 MB) for this Windows account and continue to recording?":
   L"Download FFmpeg 9.1 Essentials from gyan.dev (120 MB) for this Windows account?";
  if(di::notice(owner,message,L"DIsland · Optional setup",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES)return false;
  return run(owner,label);
 }
 bool run(HWND owner,const std::wstring& label){
  INT_PTR code=-1;
  try{
   auto base=fs::path(configdir())/L"Dependencies";fs::create_directories(base);
   auto work=base/(L"Setup-"+release_update::ticket());
   if(!fs::create_directory(work))throw std::runtime_error("setup folder");
   dir=work;
   auto module=GetModuleHandleW(nullptr);
   auto r=FindResourceW(module,MAKEINTRESOURCEW(220),RT_RCDATA);
   auto data=r?LockResource(LoadResource(module,r)):nullptr;
   if(!data)throw std::runtime_error("setup resource");
   const auto script=dir/L"setup.ps1";
   std::ofstream out(script,std::ios::binary);out.write(static_cast<const char*>(data),SizeofResource(module,r));out.close();
   if(!out)throw std::runtime_error("setup file");
   wchar_t sys[MAX_PATH]{};auto n=GetSystemDirectoryW(sys,MAX_PATH);
   if(!n||n>=MAX_PATH)throw std::runtime_error("system path");
   const auto exe=fs::path(sys)/L"WindowsPowerShell\\v1.0\\powershell.exe";
   auto cmd=quote(exe.wstring())+L" -NoProfile -NonInteractive -NoLogo -ExecutionPolicy RemoteSigned -File "+quote(script.wstring())+L" -Component "+label;
   STARTUPINFOW si{sizeof si};PROCESS_INFORMATION pi{};
   if(!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,sys,&si,&pi))throw std::runtime_error("PowerShell");
   CloseHandle(pi.hThread);child=pi.hProcess;
   code=wait(owner);
  }catch(...){code=-1;}
  if(code!=0&&code!=2)di::notice(owner,code==11?L"The download did not match its expected hash. Nothing was installed.":
    code==12?L"The package is missing a required component. Choose an executable in Settings.":
    code==13?L"A managed component folder is incomplete. Choose another executable or move the incomplete folder and retry.":
    L"Setup failed. Check your connection and Windows PowerShell, then retry or choose an existing installation.",L"DIsland",MB_ICONWARNING);
  return code==0;
 }
};
}
