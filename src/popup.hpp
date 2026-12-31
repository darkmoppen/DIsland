#pragma once
#include <filesystem>
#include <functional>
#include <vector>
#include <commctrl.h>
#pragma comment(lib,"comctl32.lib")

namespace di {
struct PopupRow {int id;std::wstring label;bool checked=false;};
struct Popup {
 std::wstring title,body;
 std::vector<PopupRow> rows;
 int selected=0,first=0,visible=0,result=0,down=-1;
 bool menu=false,done=false;
 std::wstring filename;bool enteringName=false;
 std::function<void(Popup&,bool)> progress;
 inline static HWND active{};
 inline static unsigned background=0x191d29,foreground=0xffffff,accent=0x9be5cb,ink=0x15212a;
 HWND window{};
 int row=36,head=48,pad=10;
 HFONT font{};
 static COLORREF color(unsigned c){return RGB(c>>16,c>>8,c);}
 void finish(int id){
  if(progress){progress(*this,true);return;}
  result=id;done=true;
 }
 void select(int i){
  if(i<0||i>=int(rows.size()))return;
  selected=i;first=std::clamp(first,std::max(0,i-visible+1),i);
  InvalidateRect(window,nullptr,FALSE);
 }
 void paint(){
  PAINTSTRUCT ps{};HDC dest=BeginPaint(window,&ps);RECT client{};GetClientRect(window,&client);
  auto dc=CreateCompatibleDC(dest);auto buffer=CreateCompatibleBitmap(dest,client.right,client.bottom);
  auto old=SelectObject(dc,buffer);auto oldFont=SelectObject(dc,font);
  SelectObject(dc,GetStockObject(DC_BRUSH));SelectObject(dc,GetStockObject(NULL_PEN));
  SetDCBrushColor(dc,color(background));FillRect(dc,&client,(HBRUSH)GetStockObject(DC_BRUSH));SetBkMode(dc,TRANSPARENT);
  auto label=[&](const std::wstring& value,RECT r,unsigned rgb,UINT flags){
   SetTextColor(dc,color(rgb));DrawTextW(dc,value.c_str(),-1,&r,DT_NOPREFIX|flags);
  };
  label(title,{2*pad,pad,client.right-2*pad,row+pad},accent,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS);
  if(enteringName)label(filename+L"|",{2*pad,row+pad,client.right-2*pad,head-pad},foreground,DT_WORDBREAK|DT_END_ELLIPSIS);
  else if(!body.empty())label(body,{2*pad,row+pad,client.right-2*pad,head-pad},foreground,DT_WORDBREAK|DT_END_ELLIPSIS);
  for(int i=first;i<std::min(int(rows.size()),first+visible);++i){
   int y=head+row*(i-first);bool on=i==selected&&rows[i].id;
   if(on){SetDCBrushColor(dc,color(accent));RoundRect(dc,pad,y,client.right-pad,y+row-2,pad*2,pad*2);}
   label((rows[i].checked?L"\u2713  ":L"")+rows[i].label,{2*pad,y,client.right-2*pad,y+row-2},
    on?ink:rows[i].id?foreground:accent,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS);
  }
  if(int(rows.size())>visible){
   int track=visible*row;
   SetDCBrushColor(dc,color(accent));
   Rectangle(dc,client.right-pad+2,head+track*first/int(rows.size()),client.right-3,head+track*(first+visible)/int(rows.size()));
  }
  BitBlt(dest,0,0,client.right,client.bottom,dc,0,0,SRCCOPY);
  SelectObject(dc,oldFont);SelectObject(dc,old);DeleteObject(buffer);DeleteDC(dc);EndPaint(window,&ps);
 }
 static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
  auto p=(Popup*)GetWindowLongPtrW(h,GWLP_USERDATA);
  if(!p)return DefWindowProcW(h,m,w,l);
  auto& a=*p;
  int n=int(a.rows.size()),y=GET_Y_LPARAM(l);
  int item=y<a.head?-1:a.first+(y-a.head)/a.row;
  if(item>=n||item>=a.first+a.visible)item=-1;
  switch(m){
   case WM_ERASEBKGND:return 1;
   case WM_PAINT:a.paint();return 0;
   case WM_TIMER:if(a.progress){a.progress(a,false);InvalidateRect(h,nullptr,FALSE);}return 0;
   case WM_CLOSE:a.finish(0);return 0;
   case WM_ACTIVATE:if(LOWORD(w)==WA_INACTIVE&&a.menu)a.finish(0);break;
   case WM_MOUSEWHEEL:a.first=std::clamp(a.first-GET_WHEEL_DELTA_WPARAM(w)/WHEEL_DELTA*3,0,std::max(0,n-a.visible));InvalidateRect(h,nullptr,FALSE);return 0;
   case WM_MOUSEMOVE:if(a.menu&&item>=0&&item!=a.selected)a.select(item);return 0;
   case WM_LBUTTONDOWN:a.down=item;return 0;
   case WM_LBUTTONUP:if(item>=0&&item==a.down&&a.rows[item].id)a.finish(a.rows[item].id);a.down=-1;return 0;
   case WM_KEYDOWN:
    if(w==VK_ESCAPE)a.finish(0);
    else if(w==VK_RETURN||(!a.enteringName&&w==VK_SPACE)){if(a.rows[a.selected].id)a.finish(a.rows[a.selected].id);}
    else if(w==VK_HOME)a.select(0);
    else if(w==VK_END)a.select(n-1);
    else if(w==VK_NEXT||w==VK_PRIOR)a.select(std::clamp(a.selected+(w==VK_NEXT?1:-1)*a.visible,0,n-1));
    else if(w==VK_TAB||w==VK_UP||w==VK_DOWN){
     int step=w==VK_UP||(w==VK_TAB&&GetKeyState(VK_SHIFT)<0)?-1:1;
     for(int i=0;i<n;++i){a.select((a.selected+step+n)%n);if(a.rows[a.selected].id)break;}
    }
    return 0;
   case WM_CHAR:
    if(a.enteringName){
     if(w==VK_BACK&&!a.filename.empty())a.filename.pop_back();
     else if(w>=32&&w!=127&&a.filename.size()<240)a.filename+=wchar_t(w);
     InvalidateRect(h,nullptr,FALSE);return 0;
    }
    if(w>32)for(int i=1;i<=n;++i){
     int j=(a.selected+i)%n;auto& value=a.rows[j].label;
     if(!value.empty()&&std::towupper(value.front())==std::towupper(wchar_t(w))){a.select(j);break;}
    }
    return 0;
  }
  return DefWindowProcW(h,m,w,l);
 }
 int show(HWND owner,bool anchored=false){
  if(rows.empty())return 0;
  menu=anchored;
  POINT point{};GetCursorPos(&point);
  MONITORINFO info{sizeof info};GetMonitorInfoW(MonitorFromPoint(point,MONITOR_DEFAULTTONEAREST),&info);
  auto area=info.rcWork;
  const int dpi=owner?GetDpiForWindow(owner):GetDpiForSystem();
  auto px=[&](int v){return MulDiv(v,dpi,96);};
  pad=px(10);row=px(36);head=row+2*pad+(body.empty()?0:px(96));
  visible=std::max(1,std::min({int(rows.size()),13,(int(area.bottom-area.top)-head-pad)/row}));
  int width=std::min(px(menu?320:438),int(area.right-area.left)),height=head+visible*row+pad;
  int x=menu?point.x:(area.left+area.right-width)/2,y=menu?point.y:(area.top+area.bottom-height)/2;
  x=std::clamp(x,int(area.left),int(area.right)-width);y=std::max(int(area.top),std::min(y,int(area.bottom)-height));
  WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);wc.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));wc.lpszClassName=L"DIslandChoice";RegisterClassW(&wc);
  HWND prior=active;if(prior)owner=prior;
  window=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW,wc.lpszClassName,title.c_str(),WS_POPUP,x,y,width,height,owner,nullptr,wc.hInstance,nullptr);
  if(!window)return 0;
  active=window;SetWindowLongPtrW(window,GWLP_USERDATA,(LONG_PTR)this);
  auto region=CreateRoundRectRgn(0,0,width+1,height+1,px(30),px(30));
  if(region&&!SetWindowRgn(window,region,FALSE))DeleteObject(region);
  font=CreateFontW(-px(15),0,0,0,FW_MEDIUM,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
  bool disable=owner&&IsWindowEnabled(owner)&&!menu;
  if(disable)EnableWindow(owner,FALSE);
  if(progress)SetTimer(window,1,175,nullptr);
  ShowWindow(window,SW_SHOW);SetForegroundWindow(window);SetFocus(window);
  MSG msg{};
  while(!done&&IsWindow(window)){
   auto got=GetMessageW(&msg,nullptr,0,0);
   if(got<=0){if(!got)PostQuitMessage(int(msg.wParam));break;}
   if(msg.hwnd!=window&&(msg.message==WM_HOTKEY||msg.message==WM_CLOSE))continue;
   if(menu&&msg.hwnd!=window&&(msg.message==WM_LBUTTONDOWN||msg.message==WM_RBUTTONDOWN)){done=true;break;}
   TranslateMessage(&msg);DispatchMessageW(&msg);
  }
  if(disable)EnableWindow(owner,TRUE);
  if(GetForegroundWindow()==window&&owner&&IsWindowVisible(owner))SetForegroundWindow(owner);
  DestroyWindow(window);DeleteObject(font);active=prior;return result;
 }
};
inline int notice(HWND owner,const wchar_t* body,const wchar_t* title,UINT flags){
 Popup box{title,body,{{IDOK,L"OK"}}};
 if((flags&MB_TYPEMASK)==MB_YESNO)box.rows={{IDNO,L"No"},{IDYES,L"Yes"}};
 return box.show(owner);
}
inline int menuChoice(HWND owner,HMENU menu){
 Popup box{L"DIsland",L""};
 for(int i=0;i<GetMenuItemCount(menu);++i){
  UINT state=GetMenuState(menu,i,MF_BYPOSITION);
  if(state&MF_SEPARATOR)continue;
  wchar_t label[1024]{};GetMenuStringW(menu,i,label,1024,MF_BYPOSITION);
  box.rows.push_back({state&(MF_DISABLED|MF_GRAYED)?0:int(GetMenuItemID(menu,i)),label,bool(state&MF_CHECKED)});
 }
 return box.show(owner,true);
}
inline LRESULT CALLBACK editMenuProc(HWND h,UINT message,WPARAM key,LPARAM param,UINT_PTR,DWORD_PTR){
 if(message==WM_CONTEXTMENU){
  Popup box{L"Edit",L"",{{WM_UNDO,L"Undo"},{WM_CUT,L"Cut"},{WM_COPY,L"Copy"},{WM_PASTE,L"Paste"},{WM_CLEAR,L"Delete"},{EM_SETSEL,L"Select all"}}};
  int action=box.show(GetAncestor(h,GA_ROOT),true);
  if(action&&IsWindow(h)){SetFocus(h);SendMessageW(h,action,0,action==EM_SETSEL?-1:0);}
  return 0;
 }
 return DefSubclassProc(h,message,key,param);
}
inline std::wstring browse(HWND owner,bool folder=false,bool apps=false){
 namespace fs=std::filesystem;
 PWSTR home=nullptr;
 if(FAILED(SHGetKnownFolderPath(FOLDERID_Profile,0,nullptr,&home)))return {};
 fs::path dir=home;CoTaskMemFree(home);
 for(;;){
  Popup box{folder?L"Choose folder":apps?L"Choose application":L"Choose file",dir.empty()?L"This PC":dir.wstring(),{{1,L"Cancel"}}};
  std::vector<fs::path> entries;
  if(dir.empty()){
   auto mask=GetLogicalDrives();
   for(int i=0;i<26;i++)if(mask&(1u<<i))entries.emplace_back(std::wstring(1,wchar_t('A'+i))+L":\\");
  }else{
   box.rows.push_back({2,L"Up one level"});box.rows.push_back({3,L"This PC"});
   if(folder)box.rows.push_back({4,L"Use this folder"});
   std::error_code ec;
   std::vector<fs::path> files;
   for(fs::directory_iterator it(dir,ec),end;!ec&&it!=end;it.increment(ec)){
    const auto& path=it->path();std::error_code error;
    if(it->is_directory(error))entries.push_back(path);
    else if(!folder&&it->is_regular_file(error)){
     auto ext=lower(path.extension().wstring());
     if(!apps||ext==L".exe"||ext==L".lnk"||ext==L".appref-ms")files.push_back(path);
    }
   }
   if(ec){box.body=L"Cannot read "+dir.wstring();if(folder)box.rows.pop_back();}
   std::sort(entries.begin(),entries.end());std::sort(files.begin(),files.end());
   entries.insert(entries.end(),files.begin(),files.end());
  }
  int id=10;
  for(auto& p:entries){
   std::error_code ec;auto label=dir.empty()?p.wstring():p.filename().wstring();
   if(!dir.empty()&&fs::is_directory(p,ec))label+=L"  \u203a";
   box.rows.push_back({id++,label});
  }
  int choice=box.show(owner);
  if(choice<=1)return {};
  if(choice==2)dir=dir==dir.root_path()?fs::path{}:dir.parent_path();
  else if(choice==3)dir.clear();
  else if(choice==4)return dir.wstring();
  else{
   auto path=entries[choice-10];std::error_code ec;
   if(fs::is_directory(path,ec))dir=path;
   else if(!folder&&fs::is_regular_file(path,ec))return path.wstring();
  }
 }
}
}
