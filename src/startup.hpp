#pragma once
#include "win.hpp"
#include <shlwapi.h>
#include <winver.h>
#ifdef _MSC_VER
#pragma comment(lib,"version.lib")
#endif

namespace di {
enum class StartupState { Off, On, Conflict, Unavailable };
inline constexpr auto startupMarker=L"DIsland managed sign-in shortcut";
struct ShortcutFile {
 HANDLE h;
 ~ShortcutFile(){if(h&&h!=INVALID_HANDLE_VALUE)CloseHandle(h);}
};
inline StartupState inspectStartupFile(HANDLE h,const std::filesystem::path& exe,std::filesystem::path* managed=nullptr){
 BY_HANDLE_FILE_INFORMATION info{};
 if(!GetFileInformationByHandle(h,&info))return StartupState::Unavailable;
 if((info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY))||
    info.nFileSizeHigh||!info.nFileSizeLow||info.nFileSizeLow>1024*1024)return StartupState::Conflict;
 std::vector<BYTE> bytes(info.nFileSizeLow);DWORD actual=0;
 if(!ReadFile(h,bytes.data(),info.nFileSizeLow,&actual,nullptr)||actual!=info.nFileSizeLow)return StartupState::Unavailable;
 ComPtr<IStream> stream;stream.Attach(SHCreateMemStream(bytes.data(),actual));
 ComPtr<IShellLinkW> link;ComPtr<IPersistStream> persist;
 if(!stream)return StartupState::Unavailable;
 if(FAILED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&link)))||
    FAILED(link.As(&persist)))return StartupState::Unavailable;
 if(FAILED(persist->Load(stream.Get())))return StartupState::Conflict;
 wchar_t target[32768]{},description[128]{};
 if(FAILED(link->GetDescription(description,static_cast<int>(std::size(description))))||
    FAILED(link->GetPath(target,static_cast<int>(std::size(target)),nullptr,SLGP_RAWPATH))||
    wcscmp(description,startupMarker))return StartupState::Conflict;
 if(managed)*managed=target;
 if(_wcsicmp(target,exe.c_str()))return StartupState::Conflict;
 return StartupState::On;
}
inline StartupState startupState(const std::filesystem::path& dir,const std::filesystem::path& exe){
 std::error_code ec;
 if(dir.empty()||exe.empty()||!std::filesystem::is_directory(dir,ec))return StartupState::Unavailable;
 auto shortcut=dir/L"DIsland.lnk";
 ShortcutFile file{CreateFileW(shortcut.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                               FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_BACKUP_SEMANTICS,nullptr)};
 if(file.h==INVALID_HANDLE_VALUE)return GetLastError()==ERROR_FILE_NOT_FOUND?StartupState::Off:StartupState::Unavailable;
 return inspectStartupFile(file.h,exe);
}
inline HRESULT setStartup(const std::filesystem::path& dir,const std::filesystem::path& exe,bool enabled){
 auto state=startupState(dir,exe);auto dest=dir/L"DIsland.lnk";
 if(state==StartupState::Conflict)return HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS);
 if(state==StartupState::Unavailable)return E_FAIL;
 if((state==StartupState::On)==enabled)return S_OK;
 if(!enabled){
  // Recheck and delete through the same handle. A different shortcut replacing
  // the path between the initial check and the open is never removed.
  ShortcutFile file{CreateFileW(dest.c_str(),GENERIC_READ|DELETE,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                                FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_BACKUP_SEMANTICS,nullptr)};
  if(file.h==INVALID_HANDLE_VALUE){const auto error=GetLastError();return error==ERROR_FILE_NOT_FOUND?S_OK:HRESULT_FROM_WIN32(error);}
  auto locked=inspectStartupFile(file.h,exe);
  if(locked!=StartupState::On)return locked==StartupState::Conflict?HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS):E_FAIL;
  FILE_DISPOSITION_INFO disposition{TRUE};
  return SetFileInformationByHandle(file.h,FileDispositionInfo,&disposition,sizeof disposition)?S_OK:HRESULT_FROM_WIN32(GetLastError());
 }
 ComPtr<IShellLinkW> link;ComPtr<IPersistFile> persist;
 HRESULT hr=CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&link));
 if(FAILED(hr)||FAILED(hr=link->SetPath(exe.c_str()))||
    FAILED(hr=link->SetWorkingDirectory(exe.parent_path().c_str()))||
    FAILED(hr=link->SetDescription(startupMarker))||FAILED(hr=link.As(&persist)))return hr;
 GUID id{};hr=CoCreateGuid(&id);if(FAILED(hr))return hr;wchar_t name[40]{};StringFromGUID2(id,name,40);
 const auto staging=dir/(std::wstring(L"DIsland-")+name+L".tmp");
 hr=persist->Save(staging.c_str(),FALSE);persist.Reset();link.Reset();
 if(SUCCEEDED(hr)&&!MoveFileW(staging.c_str(),dest.c_str()))hr=HRESULT_FROM_WIN32(GetLastError());
 if(FAILED(hr))DeleteFileW(staging.c_str());
 return hr;
}
inline std::filesystem::path startupFolder(){
 PWSTR p=nullptr;if(FAILED(SHGetKnownFolderPath(FOLDERID_Startup,0,nullptr,&p)))return {};
 std::filesystem::path dir(p);CoTaskMemFree(p);return dir;
}
inline std::filesystem::path executablePath(){
 wchar_t p[32768]{};const auto n=GetModuleFileNameW(nullptr,p,static_cast<DWORD>(std::size(p)));
 return n&&n<std::size(p)?std::filesystem::path(std::wstring(p,n)):std::filesystem::path{};
}

// Only a shortcut with our own marker can follow DIsland to a new directory.
// Rename the open file by handle, then use the existing no-overwrite writer.
inline bool migrateStartup(const std::filesystem::path& dir,const std::filesystem::path& exe){
 namespace fs=std::filesystem;
 if(dir.empty()||!exe.is_absolute())return false;
 auto link=dir/L"DIsland.lnk";
 ShortcutFile file{CreateFileW(link.c_str(),GENERIC_READ|DELETE,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                      FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_BACKUP_SEMANTICS,nullptr)};
 if(file.h==INVALID_HANDLE_VALUE)return false;
 fs::path old;
 if(inspectStartupFile(file.h,exe,&old)!=StartupState::Conflict||!old.is_absolute())return false;
 GUID id{};wchar_t text[40]{};
 if(FAILED(CoCreateGuid(&id))||!StringFromGUID2(id,text,40))return false;
 auto backup=dir/(std::wstring(L"DIsland-")+text+L".bak");
 auto rename=[&](const fs::path& to){
  const auto bytes=DWORD(to.native().size()*sizeof(wchar_t));
  std::vector<BYTE> storage(sizeof(FILE_RENAME_INFO)+bytes);
  auto info=reinterpret_cast<FILE_RENAME_INFO*>(storage.data());
  info->ReplaceIfExists=FALSE;info->FileNameLength=bytes;
  memcpy(info->FileName,to.c_str(),bytes);
  return SetFileInformationByHandle(file.h,FileRenameInfo,info,DWORD(storage.size()))!=FALSE;
 };
 if(!rename(backup))return false;
 if(FAILED(setStartup(dir,exe,true))){rename(link);return false;}
 FILE_DISPOSITION_INFO dispose{TRUE};SetFileInformationByHandle(file.h,FileDispositionInfo,&dispose,sizeof dispose);
 return true;
}
inline unsigned long long appVersion(const std::filesystem::path& path){
 DWORD ignored=0;auto n=GetFileVersionInfoSizeW(path.c_str(),&ignored);
 if(!n||n>16*1024*1024)return 0;
 std::vector<BYTE> bytes(n);void* data=nullptr;UINT len=0;
 if(!GetFileVersionInfoW(path.c_str(),0,n,bytes.data())||
    !VerQueryValueW(bytes.data(),L"\\StringFileInfo\\040904b0\\ProductName",&data,&len)||!len||
    _wcsicmp(static_cast<const wchar_t*>(data),L"DIsland")||
    !VerQueryValueW(bytes.data(),L"\\",&data,&len)||len<sizeof(VS_FIXEDFILEINFO))return 0;
 const auto info=static_cast<VS_FIXEDFILEINFO*>(data);
 return (static_cast<unsigned long long>(info->dwFileVersionMS)<<32)|info->dwFileVersionLS;
}
inline UINT handoffMessage(){static auto msg=RegisterWindowMessageW(L"DIsland.RequestHandoff.1");return msg;}
inline HANDLE acquireLaunch(const wchar_t* name,const wchar_t* windowClass){
 // Serialize simultaneous launches. Waiting for process exit allows the old
 // copy to finish the file, release the tray and unregister its hotkeys.
 const auto gateName=std::wstring(name)+L"-launch";
 ShortcutFile gate{CreateMutexW(nullptr,TRUE,gateName.c_str())};
 if(!gate.h||GetLastError()==ERROR_ALREADY_EXISTS)return nullptr;
 struct Release{HANDLE h;~Release(){ReleaseMutex(h);}} release{gate.h};
 auto claim=[&]()->HANDLE{
  HANDLE h=CreateMutexW(nullptr,FALSE,name);
  if(h&&GetLastError()==ERROR_ALREADY_EXISTS){CloseHandle(h);return nullptr;}
  return h;
 };
 if(auto first=claim())return first;
 HWND old=FindWindowW(windowClass,L"DIsland");
 if(!old)return claim();
 DWORD pid=0;GetWindowThreadProcessId(old,&pid);
 if(!pid)return nullptr;
 ShortcutFile process{OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,pid)};
 if(!process.h)return claim();
 wchar_t path[32768]{};DWORD count=DWORD(std::size(path));
 if(!QueryFullProcessImageNameW(process.h,0,path,&count))return nullptr;
 const auto installed=appVersion(path),incoming=appVersion(executablePath());
 if(!installed||!incoming||installed>incoming){
  MessageBoxW(nullptr,L"A newer or unrecognized copy is running. It was left open.",L"DIsland",MB_ICONINFORMATION);
  return nullptr;
 }
 DWORD_PTR reply=0;
 if(!handoffMessage()||!SendMessageTimeoutW(old,handoffMessage(),0,0,SMTO_ABORTIFHUNG|SMTO_BLOCK,4000,&reply)||reply==2){
  MessageBoxW(nullptr,L"DIsland is busy. Finish any open dialogs and try again.",L"DIsland",MB_ICONINFORMATION);return nullptr;
 }
 if(!reply){
  // Older releases only know WM_CLOSE. Fullscreen consumes the first close.
  PostMessageW(old,WM_CLOSE,0,0);
  if(WaitForSingleObject(process.h,1250)==WAIT_TIMEOUT&&IsWindow(old)){
   DWORD still=0;GetWindowThreadProcessId(old,&still);if(still==pid)PostMessageW(old,WM_CLOSE,0,0);
  }
 }
 if(WaitForSingleObject(process.h,30000)!=WAIT_OBJECT_0){
  MessageBoxW(nullptr,L"The existing copy is still closing. Wait for recording to finish, then launch again.",L"DIsland",MB_ICONINFORMATION);
  return nullptr;
 }
 return claim();
}
}
