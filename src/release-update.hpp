#pragma once
#include "update-config.h"
#include <filesystem>
#include <fstream>
#include <mutex>
#include <thread>
#include <memory>
#include <sstream>

namespace release_update {
constexpr UINT completed=WM_APP+46;
constexpr UINT_PTR timerId=0xD151;
using path=std::filesystem::path;
struct Handle {
    HANDLE h{};
    ~Handle(){if(h)CloseHandle(h);}
    Handle(const Handle&)=delete;
    explicit Handle(HANDLE value):h(value){}
};
inline std::wstring ticket(){
    GUID id{}; wchar_t text[40]{};
    if(FAILED(CoCreateGuid(&id))||StringFromGUID2(id,text,40)!=39)throw std::runtime_error("Update ID failed");
    std::wstring result(text+1,36);
    for(auto& c:result)if(c>=L'A'&&c<=L'F')c+=L'a'-L'A';
    return result;
}
struct Result {std::wstring status,tag,hash; bool prepared=false;};
struct Inbox {std::mutex mutex;std::optional<Result> result;};
inline void extract(const path& file){
    auto module=GetModuleHandleW(nullptr);
    auto r=FindResourceW(module,MAKEINTRESOURCEW(210),RT_RCDATA);
    auto data=r?LockResource(LoadResource(module,r)):nullptr;
    if(!data)throw std::runtime_error("Missing embedded updater");
    std::ofstream out(file,std::ios::binary);out.exceptions(std::ios::failbit|std::ios::badbit);
    out.write(static_cast<const char*>(data),SizeofResource(module,r));out.close();
}
inline Result runWorker(const std::wstring& tag,const std::wstring& hash){
    auto id=ticket();
    auto dir=std::filesystem::temp_directory_path()/(L"DIsland-update-"+id);
    if(!std::filesystem::create_directory(dir))throw std::runtime_error("Cannot create update workspace");
    struct Cleanup {
        path dir; bool handed=false;
        ~Cleanup(){if(!handed){std::error_code ec;for(auto name:{L"release.ps1",L"result"})std::filesystem::remove(dir/name,ec);std::filesystem::remove(dir,ec);}}
    } cleanup{dir};
    auto script=dir/L"release.ps1";extract(script);
    Handle prepared(CreateEventW(nullptr,TRUE,FALSE,(L"Local\\DIsland-prepared-"+id).c_str()));
    if(!prepared.h||GetLastError()==ERROR_ALREADY_EXISTS)throw std::runtime_error("Cannot create update event");
    wchar_t sys[MAX_PATH];auto n=GetSystemDirectoryW(sys,MAX_PATH);
    if(!n||n>=MAX_PATH)throw std::runtime_error("Cannot locate Windows PowerShell");
    auto exe=path(sys)/L"WindowsPowerShell\\v1.0\\powershell.exe";
    // All variable command arguments are generated locally or validated tokens.
    auto cmd=L"\""+exe.wstring()+L"\" -NoLogo -NoProfile -NonInteractive -ExecutionPolicy RemoteSigned -File \""+
        script.wstring()+L"\" -Repository "+DISLAND_REPO_W+L" -Version "+DISLAND_VERSION_W;
    if(tag.empty())cmd+=L" -Mode Check";
    else cmd+=L" -Mode Install -Tag "+tag+L" -Digest "+hash+L" -ParentId "+std::to_wstring(GetCurrentProcessId())+L" -Ticket "+id;
    STARTUPINFOW si{sizeof si};PROCESS_INFORMATION pi{};
    if(!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,sys,&si,&pi))
        throw std::runtime_error("Cannot start Windows PowerShell");
    Handle process(pi.hProcess), thread(pi.hThread);
    HANDLE signals[]={pi.hProcess,prepared.h};
    auto wait=WaitForMultipleObjects(2,signals,FALSE,INFINITE);
    if(wait==WAIT_OBJECT_0+1&&!tag.empty()){cleanup.handed=true;return {L"Restarting DIsland...",{},{},true};}
    std::ifstream in(dir/L"result",std::ios::binary);
    std::string line;std::getline(in,line);
    if(line.starts_with("\xef\xbb\xbf"))line.erase(0,3);
    if(line.empty())return {L"Update helper failed. Check that Windows PowerShell is available."};
    if(line.starts_with("AVAILABLE ")){
        std::istringstream tokens(line.substr(10));std::string t,d,extra;
        if(!(tokens>>t>>d)||tokens>>extra||t.size()<2||t.size()>32||t[0]!='v'||
           t.find_first_not_of("0123456789.",1)!=t.npos||d.size()!=64||d.find_first_not_of("0123456789abcdef")!=d.npos)
            return {L"Invalid response from update helper."};
        return {L"Update available: "+utf8(t),utf8(t),utf8(d)};
    }
    return {utf8(line.substr(0,512))};
}

class Service {
    HWND owner{},prompt{};
    std::shared_ptr<Inbox> inbox=std::make_shared<Inbox>();
    bool busy=false;
    std::wstring tag,hash;
    long long last=0;
    static constexpr bool configured=sizeof(DISLAND_REPO_W)>sizeof(wchar_t);
    void start(bool installing){
        if(busy)return;
        busy=true;
        status=installing?L"Downloading and verifying the update...":L"Checking GitHub Releases...";
        try {
            std::thread([box=inbox,h=owner,t=installing?tag:L"",d=installing?hash:L""]{
                Result r;
                try{r=runWorker(t,d);}catch(const std::exception& e){r.status=L"Update failed: "+utf8(e.what());}
                {std::lock_guard lock(box->mutex);box->result=std::move(r);}
                PostMessageW(h,completed,0,0);
            }).detach();
        } catch(...){busy=false;status=L"Could not start the update worker.";}
    }
    static INT_PTR CALLBACK dialog(HWND h,UINT m,WPARAM w,LPARAM l){
        auto self=reinterpret_cast<Service*>(GetWindowLongPtrW(h,DWLP_USER));
        if(m==WM_INITDIALOG){
            self=reinterpret_cast<Service*>(l);SetWindowLongPtrW(h,DWLP_USER,l);
            auto text=L"DIsland "+self->tag+L" is available. Update downloads the verified executable and restarts DIsland. Choose Later to keep this version.";
            SetDlgItemTextW(h,212,text.c_str());SetFocus(GetDlgItem(h,IDCANCEL));return FALSE;
        }
        if(!self)return FALSE;
        if(m==WM_CLOSE||(m==WM_COMMAND&&(LOWORD(w)==IDOK||LOWORD(w)==IDCANCEL))){
            self->prompt=nullptr;DestroyWindow(h);
            if(m==WM_COMMAND&&LOWORD(w)==IDOK)self->start(true);
            else self->status=L"Update deferred. Check again any time.";
            return TRUE;
        }
        return FALSE;
    }
public:
    std::wstring status=configured?L"Ready to check for updates.":L"Updates unavailable: no release repository configured.";
    void init(HWND h,Config& cfg){
        owner=h;
        std::wstring args=GetCommandLineW();
        int argc=0;auto argv=CommandLineToArgvW(args.c_str(),&argc);
        if(argv&&argc==2){
            std::wstring arg=argv[1];constexpr std::wstring_view prefix=L"--disland-started=";
            if(arg.starts_with(prefix)){
                auto id=arg.substr(prefix.size());
                if(id.size()==36&&id.find_first_not_of(L"0123456789abcdef-")==id.npos){
                    Handle event(OpenEventW(EVENT_MODIFY_STATE,FALSE,(L"Local\\DIsland-started-"+id).c_str()));
                    if(event.h)SetEvent(event.h);
                }
            }else if(arg==L"--disland-rollback")status=L"Update failed. Your previous executable was restored.";
        }
        LocalFree(argv);
        if(configured){last=_wtoi64(cfg.get(L"releaseLastAttempt").c_str());SetTimer(h,timerId,60000,nullptr);check(cfg,false);}
    }
    void check(Config& cfg,bool manual){
        if(!configured||busy)return;
        if(prompt){if(manual)SetForegroundWindow(prompt);return;}
        auto now=static_cast<long long>(std::time(nullptr));
        if(!manual&&last>0&&now>=last&&now-last<86400)return;
        last=now;cfg.put(L"releaseLastAttempt",std::to_wstring(now));start(false);
    }
    bool handleDialog(MSG& m){return prompt&&IsDialogMessageW(prompt,&m);}
    void finish(){
        std::optional<Result> r;
        {std::lock_guard lock(inbox->mutex);r.swap(inbox->result);}
        if(!r)return;
        busy=false;status=r->status;
        if(r->prepared){PostMessageW(owner,WM_CLOSE,0,0);return;}
        if(!r->tag.empty()){
            tag=r->tag;hash=r->hash;
            prompt=CreateDialogParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(211),owner,dialog,reinterpret_cast<LPARAM>(this));
            if(prompt)ShowWindow(prompt,SW_SHOWNORMAL);else status=L"Could not open update prompt. Check again.";
        }
    }
};
}
