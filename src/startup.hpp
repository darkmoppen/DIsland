#pragma once
#include "win.hpp"
#include <shlwapi.h>

namespace di {
enum class StartupState { Off, On, Conflict, Unavailable };
inline constexpr auto startupMarker=L"DIsland managed sign-in shortcut";
struct ShortcutFile {
 HANDLE h;
 ~ShortcutFile(){if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}
};
inline StartupState inspectStartupFile(HANDLE h,const std::filesystem::path& exe){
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
    wcscmp(description,startupMarker)||_wcsicmp(target,exe.c_str()))return StartupState::Conflict;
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
}
