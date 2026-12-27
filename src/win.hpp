#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <cwctype>
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <dwmapi.h>
#include <commdlg.h>
#include <wrl/client.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <d2d1_1.h>
#include <d2d1helper.h>
#include <d2d1_1helper.h>
#include <cstring>
#include <iterator>
#include <cwchar>
#include <dwrite_1.h>
#include <dcomp.h>
#include <wincodec.h>
#include <winhttp.h>
#include <chrono>
#include <functional>
#include <memory>
#include <mutex>
#include <random>
#include <thread>
#include <atomic>
#include <stdexcept>
#include "core.hpp"
using Microsoft::WRL::ComPtr;
using namespace std::chrono_literals;
inline void ck(HRESULT h){if(FAILED(h))throw std::runtime_error("Windows graphics/API failure: "+std::to_string((unsigned)h));}
inline std::wstring utf8(const std::string& s){if(s.empty())return {};int n=MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),nullptr,0);std::wstring w(n,0);MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),w.data(),n);return w;}
inline std::string utf8(const std::wstring& w){if(w.empty())return {};int n=WideCharToMultiByte(CP_UTF8,0,w.data(),(int)w.size(),nullptr,0,nullptr,nullptr);std::string s(n,0);WideCharToMultiByte(CP_UTF8,0,w.data(),(int)w.size(),s.data(),n,nullptr,nullptr);return s;}
inline std::wstring reg(HKEY root,const wchar_t* path,const wchar_t* key){wchar_t b[1024]{};DWORD n=sizeof b;return RegGetValueW(root,path,key,RRF_RT_REG_SZ,nullptr,b,&n)==ERROR_SUCCESS?b:L"Unknown";}
inline std::wstring user(){wchar_t b[256]{};DWORD n=256;return GetUserNameW(b,&n)?b:L"User";}
inline std::wstring computer(){wchar_t b[256]{};DWORD n=256;return GetComputerNameW(b,&n)?b:L"PC";}
inline std::wstring timefmt(const wchar_t* f){SYSTEMTIME t;GetLocalTime(&t);wchar_t b[128]{};GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT,0,&t,f,b,128);return b;}
inline std::wstring datefmt(const wchar_t* f){SYSTEMTIME t;GetLocalTime(&t);wchar_t b[128]{};GetDateFormatEx(LOCALE_NAME_USER_DEFAULT,0,&t,f,b,128,nullptr);return b;}
inline std::wstring upper(std::wstring s){for(auto&c:s)c=std::towupper(c);return s;}
inline std::wstring pick(HWND owner,bool folder=false){ComPtr<IFileOpenDialog>d;if(FAILED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&d))))return {};DWORD opt;d->GetOptions(&opt);d->SetOptions(opt|FOS_FORCEFILESYSTEM|(folder?FOS_PICKFOLDERS:0));if(FAILED(d->Show(owner)))return {};ComPtr<IShellItem> item;if(FAILED(d->GetResult(&item)))return {};PWSTR p=nullptr;if(FAILED(item->GetDisplayName(SIGDN_FILESYSPATH,&p)))return {};std::wstring s=p;CoTaskMemFree(p);return s;}
inline std::wstring configdir(){PWSTR p=nullptr;std::wstring s;if(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&p))){s=p;CoTaskMemFree(p);}else s=L".";s+=L"\\DIsland";std::error_code ec;std::filesystem::create_directories(s,ec);return s;}
struct Config {
 unsigned long long revision=1;
 mutable std::map<std::wstring,std::optional<int>,std::less<>> numericSettings;
 std::wstring path=configdir()+L"\\settings.ini";
 Config(){
  if(!std::filesystem::exists(path)){
   std::ofstream file{std::filesystem::path(path),std::ios::binary};
   file.put(char(0xff));file.put(char(0xfe));
  }
 }
 std::wstring get(const wchar_t* key,const wchar_t* fallback=L"") const {
  std::vector<wchar_t> value(8192);
  GetPrivateProfileStringW(L"DIsland",key,fallback,value.data(),static_cast<DWORD>(value.size()),path.c_str());
  return value.data();
 }
 int num(const wchar_t* key,int fallback,int lo,int hi) const {
  auto found=numericSettings.find(key);
  if(found==numericSettings.end()){
   std::optional<int> number;
   const auto raw=get(key);
   if(!raw.empty())try{number=std::stoi(raw);}catch(...){}
   found=numericSettings.emplace(key,number).first;
  }
  return found->second?std::clamp(*found->second,lo,hi):fallback;
 }
 bool put(const wchar_t* key,const std::wstring& value){
  if(!WritePrivateProfileStringW(L"DIsland",key,value.c_str(),path.c_str()))return false;
  numericSettings.erase(key);++revision;return true;
 }
 bool put(const wchar_t* key,int value){return put(key,std::to_wstring(value));}
};
inline bool fullscreen(){HWND w=GetForegroundWindow();if(!w||w==GetShellWindow())return false;wchar_t cls[100]{};GetClassNameW(w,cls,100);if(!wcscmp(cls,L"Progman")||!wcscmp(cls,L"WorkerW")||!wcsncmp(cls,L"DIsland",7))return false;RECT r{};GetWindowRect(w,&r);MONITORINFO m{sizeof m};GetMonitorInfoW(MonitorFromWindow(w,MONITOR_DEFAULTTONEAREST),&m);return r.left<=m.rcMonitor.left&&r.top<=m.rcMonitor.top&&r.right>=m.rcMonitor.right&&r.bottom>=m.rcMonitor.bottom;}
inline HMONITOR widgetFullscreenMonitor(HWND w){
 if(!w||w==GetShellWindow()||!IsWindowVisible(w)||IsIconic(w))return nullptr;
 DWORD pid=0;GetWindowThreadProcessId(w,&pid);
 if(pid==GetCurrentProcessId())return nullptr;
 wchar_t cls[24]{};GetClassNameW(w,cls,24);
 if(!wcscmp(cls,L"Progman")||!wcscmp(cls,L"WorkerW"))return nullptr;
 const auto style=GetWindowLongPtrW(w,GWL_STYLE);
 const bool framedOrMaximized=(style&WS_CAPTION)==WS_CAPTION||IsZoomed(w);
 RECT r{};MONITORINFO m{sizeof m};const auto monitor=MonitorFromWindow(w,MONITOR_DEFAULTTONULL);
 if(!monitor||!GetMonitorInfoW(monitor,&m))return nullptr;
 if(FAILED(DwmGetWindowAttribute(w,DWMWA_EXTENDED_FRAME_BOUNDS,&r,sizeof r))&&!GetWindowRect(w,&r))return nullptr;
 const auto bounds=m.rcMonitor;
 return di::widgetFullscreenCovers({r.left,r.top,r.right,r.bottom},
   {bounds.left,bounds.top,bounds.right,bounds.bottom},framedOrMaximized)?monitor:nullptr;
}
inline HWND desktopIconHost(){
 HWND desktop=GetShellWindow();
 // Explorer may host the desktop icons in a WorkerW rather than Progman.
 for(auto w=GetTopWindow(nullptr);w;w=GetWindow(w,GW_HWNDNEXT)){
  wchar_t cls[24]{};GetClassNameW(w,cls,24);
  if((!wcscmp(cls,L"WorkerW")||!wcscmp(cls,L"Progman"))&&FindWindowExW(w,nullptr,L"SHELLDLL_DefView",nullptr)){
   desktop=w;break;
  }
 }
 return desktop;
}
inline bool desktopAboveWidget(HWND host,HWND widget){
 if(!host||host==widget||!IsWindowVisible(host))return false;
 // Show Desktop can move Explorer above an entirely visible, non-iconic
 // widget after the foreground notification. Verify the actual stacking.
 for(HWND w=GetWindow(widget,GW_HWNDPREV);w;w=GetWindow(w,GW_HWNDPREV))
  if(w==host)return true;
 return false;
}
inline HWND desktopWidgetAnchor(HWND widget){
 HWND desktop=desktopIconHost();
 // SetWindowPos inserts below its anchor. Use the desktop's upper sibling
 // to keep the widget above the desktop but underneath regular apps.
 auto after=desktop?GetWindow(desktop,GW_HWNDPREV):GetForegroundWindow();
 if(after==widget)after=nullptr;
 return after&&!(GetWindowLongPtrW(after,GWL_EXSTYLE)&WS_EX_TOPMOST)?after:HWND_NOTOPMOST;
}

// Lower-case executable name of a process ("" when it cannot be opened).
inline std::wstring processImage(DWORD pid){std::wstring out;HANDLE h=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);if(!h)return out;wchar_t b[MAX_PATH*2]{};DWORD n=(DWORD)(sizeof b/sizeof b[0]);if(QueryFullProcessImageNameW(h,0,b,&n)){std::wstring p(b,n);auto k=p.find_last_of(L"\\/");if(k!=std::wstring::npos)p=p.substr(k+1);for(auto&c:p)c=(wchar_t)towlower(c);out=p;}CloseHandle(h);return out;}
