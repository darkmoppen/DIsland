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
inline INT_PTR CALLBACK chooseProc(HWND h,UINT m,WPARAM w,LPARAM l){
 if(m==WM_INITDIALOG){
  SetDlgItemTextW(h,222,l&1?L"Use Frame Rust":L"Install Frame Rust");
  SetDlgItemTextW(h,223,l&2?L"Use Lively":L"Install Lively");
  return TRUE;
 }
 if(m==WM_CLOSE){EndDialog(h,IDCANCEL);return TRUE;}
 if(m==WM_COMMAND&&(LOWORD(w)==222||LOWORD(w)==223||LOWORD(w)==IDCANCEL)){EndDialog(h,LOWORD(w));return TRUE;}
 return FALSE;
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
 static INT_PTR CALLBACK progress(HWND h,UINT m,WPARAM w,LPARAM l){
  if(m==WM_INITDIALOG){
   SetWindowLongPtrW(h,DWLP_USER,l);SetTimer(h,1,200,nullptr);return TRUE;
  }
  auto p=reinterpret_cast<Setup*>(GetWindowLongPtrW(h,DWLP_USER));
  if(!p)return FALSE;
  if(m==WM_CLOSE||(m==WM_COMMAND&&LOWORD(w)==IDCANCEL)){
   if(IsWindowEnabled(GetDlgItem(h,IDCANCEL))){
    p->cancelled=true;std::ofstream(p->dir/L"cancel").put('1');
    SetDlgItemTextW(h,225,L"Cancelling download...");EnableWindow(GetDlgItem(h,IDCANCEL),FALSE);
   }
   return TRUE;
  }
  if(m==WM_TIMER){
   if(WaitForSingleObject(p->child,0)==WAIT_OBJECT_0){
    DWORD code=1;GetExitCodeProcess(p->child,&code);
    KillTimer(h,1);EndDialog(h,p->cancelled?2:code);return TRUE;
   }
   if(!p->cancelled){
    std::ifstream in(p->dir/L"progress");std::string line;
    if(std::getline(in,line)&&!line.empty()){
     SetDlgItemTextW(h,225,utf8(line).c_str());
     if(line.starts_with("Complete")||line.starts_with("Finishing"))EnableWindow(GetDlgItem(h,IDCANCEL),FALSE);
    }
   }
   return TRUE;
  }
  return FALSE;
 }
 bool install(HWND owner,Kind kind,bool recording){
  const auto label=kind==Kind::Frame?L"Frame":kind==Kind::Lively?L"Lively":L"FFmpeg";
  auto message=kind==Kind::Frame?
   L"Download Frame Rust 3.3.0 from GitHub (54 MB) for this Windows account and use its wallpaper worker?":
   kind==Kind::Lively?L"Download Lively Wallpaper 2.2.1.0 from GitHub (218 MB) and open its installer? Choose the default folder for automatic detection.":
   recording?L"Recording needs FFmpeg. Download FFmpeg 9.1 Essentials from gyan.dev (120 MB) for this Windows account and continue to recording?":
   L"Download FFmpeg 9.1 Essentials from gyan.dev (120 MB) for this Windows account?";
  if(MessageBoxW(owner,message,L"DIsland · Optional setup",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES)return false;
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
   code=DialogBoxParamW(module,MAKEINTRESOURCEW(224),owner,progress,reinterpret_cast<LPARAM>(this));
  }catch(...){code=-1;}
  if(code!=0&&code!=2)MessageBoxW(owner,code==11?L"The download did not match its expected hash. Nothing was installed.":
    code==12?L"The package is missing a required component. Choose an executable in Settings.":
    code==13?L"A managed component folder is incomplete. Choose another executable or move the incomplete folder and retry.":
    L"Setup failed. Check your connection and Windows PowerShell, then retry or choose an existing installation.",L"DIsland",MB_ICONWARNING);
  return code==0;
 }
};
}
