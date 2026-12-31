 struct Note {std::filesystem::path path;std::wstring body;};
 HWND noteWindow{},noteEdit{},noteSearch{},notePrevious{};
 HFONT noteFont{};
 bool noteRegistered=false,notePinned=false,noteDirty=false,noteLoading=false,noteDialog=false;
 std::vector<Note> notes;
 std::vector<size_t> noteMatches;
 size_t noteIndex=0;
 int noteCursor=0;
 std::wstring noteStatus;
 void registerNotes(){
  if(noteRegistered)UnregisterHotKey(hwnd,5);
  noteRegistered=cfg.num(L"notesHotkey",1,0,1)&&RegisterHotKey(hwnd,5,MOD_ALT|MOD_NOREPEAT,'N');
 }
 static std::wstring noteText(HWND h){
  std::wstring value(size_t(GetWindowTextLengthW(h))+1,L'\0');
  value.resize(GetWindowTextW(h,value.data(),int(value.size())));return value;
 }
 void noteMessage(std::wstring textValue){
  noteStatus=std::move(textValue);if(noteWindow)InvalidateRect(noteWindow,nullptr,FALSE);
 }
 std::filesystem::path notesRoot(){return std::filesystem::path(cfg.path).parent_path()/L"Notes";}
 static bool writeNote(const std::filesystem::path& path,const std::wstring& body,bool replace=true){
  const auto tmp=path.wstring()+L"."+release_update::ticket()+L".tmp";
  const auto bytes=utf8(body);
  std::ofstream out(std::filesystem::path(tmp),std::ios::binary|std::ios::trunc);
  if(!out)return false;
  out.write(bytes.data(),std::streamsize(bytes.size()));out.close();
  if(out&&MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_WRITE_THROUGH|(replace?MOVEFILE_REPLACE_EXISTING:0)))return true;
  DeleteFileW(tmp.c_str());return false;
 }
 bool saveNote(){
  if(!noteWindow||!noteDirty||notes.empty())return true;
  auto& n=notes[noteIndex];auto body=noteText(noteEdit);
  std::error_code ec;std::filesystem::create_directories(notesRoot(),ec);
  if(ec||!writeNote(n.path,body)){noteMessage(L"Save failed · Ctrl+S to export a copy");return false;}
  n.body=std::move(body);noteDirty=false;KillTimer(noteWindow,1);
  cfg.put(L"lastNote",n.path.filename().wstring());noteMessage(L"Saved locally");return true;
 }
 void showNote(size_t index){
  if(!saveNote())return;
  noteIndex=index;noteLoading=true;
  SetWindowTextW(noteEdit,notes[index].body.c_str());
  const WPARAM end=WPARAM(GetWindowTextLengthW(noteEdit));
  SendMessageW(noteEdit,EM_SETSEL,end,LPARAM(end));SendMessageW(noteEdit,EM_SCROLLCARET,0,0);
  noteLoading=false;ShowWindow(noteSearch,SW_HIDE);ShowWindow(noteEdit,SW_SHOW);
  if(di::components::present(notes[index].path))cfg.put(L"lastNote",notes[index].path.filename().wstring());
  noteMessage(L"");SetFocus(noteEdit);
 }
 void newNote(){
  if(!saveNote())return;
  if(!notes.empty()&&notes[noteIndex].body.empty()){showNote(noteIndex);return;}
  notes.push_back({notesRoot()/(release_update::ticket()+L".md"),L""});showNote(notes.size()-1);
 }
 void loadNotes(){
  if(!notes.empty())return;
  namespace fs=std::filesystem;
  std::error_code ec;std::vector<std::pair<fs::file_time_type,fs::path>> files;
  for(fs::directory_iterator it(notesRoot(),ec),last;!ec&&it!=last;it.increment(ec)){
   auto path=it->path();
   if(path.extension()!=L".md"||!it->is_regular_file(ec)||it->is_symlink(ec)||it->file_size(ec)>1048576)continue;
   auto time=it->last_write_time(ec);if(!ec)files.emplace_back(time,path);
  }
  std::sort(files.rbegin(),files.rend());
  const auto last=cfg.get(L"lastNote");
  for(const auto& item:files){
   std::ifstream in(item.second,std::ios::binary);if(!in)continue;
   auto body=utf8(std::string(std::istreambuf_iterator<char>(in),{}));
   if(in.bad()||body.size()>262144||body.find(L'\0')!=body.npos)continue;
   if(item.second.filename().wstring()==last)noteIndex=notes.size();
   notes.push_back({item.second,std::move(body)});
  }
  if(notes.empty())newNote();else showNote(noteIndex);
 }
 void filterNotes(){
  auto query=noteText(noteSearch);noteMatches.clear();noteCursor=0;
  for(size_t i=0;i<notes.size();++i)if(di::noteMatch(notes[i].body,query))noteMatches.push_back(i);
  noteMessage(L"");
 }
 void findNotes(){
  if(!saveNote())return;
  ShowWindow(noteEdit,SW_HIDE);ShowWindow(noteSearch,SW_SHOW);SetWindowTextW(noteSearch,L"");filterNotes();SetFocus(noteSearch);
 }
 void hideNotes(bool restore){
  if(!saveNote())return;
  if(IsWindowVisible(noteSearch)){
   ShowWindow(noteSearch,SW_HIDE);ShowWindow(noteEdit,SW_SHOW);noteMessage(L"");
  }
  ShowWindow(noteWindow,SW_HIDE);
  if(restore&&IsWindow(notePrevious))SetForegroundWindow(notePrevious);
 }
 void noteAction(int id){
  if(id==0){findNotes();return;}
  if(id==1){newNote();return;}
  if(id==2){
   notePinned=!notePinned;
   SetWindowPos(noteWindow,notePinned?HWND_TOPMOST:HWND_NOTOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE);
   noteMessage(notePinned?L"Pinned above other windows":L"Pin released");return;
  }
  if(id==3){hideNotes(true);return;}
  if(IsWindowVisible(noteSearch))return;
  auto body=noteText(noteEdit);
  if(id==4){
   noteDialog=true;
   auto folder=di::browse(noteWindow,true);
   if(!folder.empty()){
    di::Popup name{L"Export note",L"Filename",{{IDOK,L"Save"},{IDCANCEL,L"Cancel"}}};
    name.enteringName=true;name.filename=L"Note.md";
    if(name.show(noteWindow)==IDOK){
     const auto& file=name.filename;
     auto ext=di::lower(std::filesystem::path(file).extension().wstring());
     if(file.find_first_of(L"<>:\"/\\|?*")!=std::wstring::npos||(ext!=L".md"&&ext!=L".txt"))
      noteMessage(L"Enter a valid .md or .txt filename");
     else{
      auto path=std::filesystem::path(folder)/file;
      std::error_code ec;bool exists=std::filesystem::exists(path,ec);
      if(ec)noteMessage(L"Could not check the destination");
      else if(!exists||di::notice(noteWindow,L"Replace the existing file?",L"Export note",MB_YESNO)==IDYES)
       noteMessage(writeNote(path,body,exists)?L"Exported":L"Could not export");
     }
    }
   }
   noteDialog=false;
   return;
  }
  if(id==5){noteMessage(copyClip(noteWindow,di::ClipItem::fromText(body))?L"Copied note":L"Clipboard busy");return;}
  DWORD start=0,end=0;SendMessageW(noteEdit,EM_GETSEL,(WPARAM)&start,(LPARAM)&end);
  if(start==end||id==6){
   while(start&&body[start-1]!=L'\n')--start;
   while(end<body.size()&&body[end]!=L'\r'&&body[end]!=L'\n')++end;
  }
  auto value=body.substr(start,end-start);
  if(id==6){
   value=di::noteChecklist(value);SendMessageW(noteEdit,EM_SETSEL,start,end);
   SendMessageW(noteEdit,EM_REPLACESEL,TRUE,(LPARAM)value.c_str());return;
  }
  if(id==7){
   std::wistringstream input(value);int added=0;
   for(std::wstring line;std::getline(input,line);){
    if(line.starts_with(L"- [ ] "))line.erase(0,6);
    if(tasks.add(line))++added;
   }
   if(added){saveTasks();dirty=true;}
   noteMessage(std::to_wstring(added)+L" added to To-do");return;
  }
  if(id==8){
   const auto result=di::calc::evaluate(value,calcAnswer);
   if(!result.ok){noteMessage(L"Select a calculation first");return;}
   const auto insert=L" = "+result.display;SendMessageW(noteEdit,EM_SETSEL,end,end);
   SendMessageW(noteEdit,EM_REPLACESEL,TRUE,(LPARAM)insert.c_str());
  }
 }
 bool noteInput(const MSG& msg){
  if(!noteWindow||msg.message!=WM_KEYDOWN||(msg.hwnd!=noteEdit&&msg.hwnd!=noteSearch))return false;
  const auto k=msg.wParam;
  if(k==VK_ESCAPE){if(msg.hwnd==noteSearch)showNote(noteIndex);else hideNotes(true);return true;}
  if(GetKeyState(VK_CONTROL)&0x8000){
   int action=k=='F'?0:k=='N'?1:k=='P'?2:k=='S'?4:k=='C'&&(GetKeyState(VK_SHIFT)&0x8000)?5:k=='L'?6:k=='T'?7:k==VK_OEM_PLUS?8:-1;
   if(k=='A'){SendMessageW(msg.hwnd,EM_SETSEL,0,-1);return true;}
   if(action>=0){noteAction(action);return true;}
  }
  if(msg.hwnd==noteSearch){
   if(k==VK_RETURN){if(!noteMatches.empty())showNote(noteMatches[noteCursor]);return true;}
   if(k==VK_UP||k==VK_DOWN){
    noteCursor=std::clamp(noteCursor+(k==VK_UP?-1:1),0,std::max(0,int(noteMatches.size())-1));
    InvalidateRect(noteWindow,nullptr,FALSE);return true;
   }
  }
  return false;
 }
 void noteLayout(){
  RECT r{};GetClientRect(noteWindow,&r);auto dpi=GetDpiForWindow(noteWindow);
  auto d=[&](int v){return MulDiv(v,dpi,96);};
  auto font=CreateFontW(-d(17),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
  for(HWND h:{noteSearch,noteEdit}){
   SendMessageW(h,WM_SETFONT,(WPARAM)font,TRUE);
   MoveWindow(h,d(23),d(63),r.right-d(46),h==noteSearch?d(28):r.bottom-d(116),TRUE);
  }
  if(noteFont)DeleteObject(noteFont);noteFont=font;
  SetWindowRgn(noteWindow,CreateRoundRectRgn(0,0,r.right+1,r.bottom+1,d(28),d(28)),TRUE);
 }
 void paintNotes(){
  PAINTSTRUCT ps{};HDC dc=BeginPaint(noteWindow,&ps);const auto p=colors();
  RECT r{};GetClientRect(noteWindow,&r);const int dpi=GetDpiForWindow(noteWindow);
  const int w=MulDiv(r.right,96,dpi),h=MulDiv(r.bottom,96,dpi);
  auto d=[&](int v){return MulDiv(v,dpi,96);};
  auto fill=[&](int x,int y,int width,int height,unsigned color){
   RECT box{d(x),d(y),d(x+width),d(y+height)};
   SetDCBrushColor(dc,calcColor(color));FillRect(dc,&box,(HBRUSH)GetStockObject(DC_BRUSH));
  };
  auto label=[&](const std::wstring& txt,int x,int y,int width,int height,unsigned color,int size,bool symbol=false){
   auto font=CreateFontW(-d(size),0,0,0,FW_MEDIUM,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,symbol?L"Segoe MDL2 Assets":L"Segoe UI");
   auto old=SelectObject(dc,font);SetTextColor(dc,calcColor(color));SetBkMode(dc,TRANSPARENT);
   RECT box{d(x),d(y),d(x+width),d(y+height)};
   DrawTextW(dc,txt.c_str(),-1,&box,DT_NOPREFIX|DT_SINGLELINE|DT_END_ELLIPSIS|DT_VCENTER|(symbol?DT_CENTER:0));
   SelectObject(dc,old);DeleteObject(font);
  };
  bool search=noteSearch&&IsWindowVisible(noteSearch);
  fill(0,0,w,h,p.panel);fill(0,0,4,h,p.accent);
  label(search?L"Find a note":L"Scratchpad",22,5,130,39,p.accent,17);
  if(!search&&!notes.empty())label(di::noteTitle(notes[noteIndex].body),154,6,w-331,37,p.muted,13);
  const wchar_t* symbols[]={L"\uE721",L"\uE710",notePinned?L"\uE77A":L"\uE718",L"\uE711"};
  for(int i=0;i<4;++i)label(symbols[i],w-167+38*i,6,38,36,i==2&&notePinned?p.accent:p.text,15,true);
  fill(14,48,w-28,search?51:h-88,p.card);
  if(search){
   if(noteMatches.empty())label(L"No matches · Ctrl+N for a new note",22,108,w-44,35,p.muted,14);
   const int first=std::max(0,noteCursor-5);
   for(int i=first;i<int(noteMatches.size())&&i<first+6;++i){
    int y=106+37*(i-first);
    if(i==noteCursor)fill(14,y,w-28,35,p.accent);
    label(di::noteTitle(notes[noteMatches[i]].body),24,y,w-48,35,i==noteCursor?p.ink:p.text,15);
   }
  }
  auto hint=search?L"↑ ↓  Browse      Enter  Open      Esc  Back":L"Ctrl+F  Notes     Ctrl+L  Checklist     Ctrl+T  Task     Ctrl+=  Calculate     Ctrl+S  Export";
  label(noteStatus.empty()?hint:noteStatus,22,h-37,w-44,32,p.muted,12);
  EndPaint(noteWindow,&ps);
 }
 static LRESULT CALLBACK notesProc(HWND h,UINT m,WPARAM w,LPARAM l){
  if(m==WM_NCCREATE)SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);
  auto a=reinterpret_cast<App*>(GetWindowLongPtrW(h,GWLP_USERDATA));
  if(!a)return DefWindowProcW(h,m,w,l);
  switch(m){
   case WM_ERASEBKGND:return 1;
   case WM_PAINT:a->paintNotes();return 0;
   case WM_CTLCOLOREDIT:{
    auto dc=reinterpret_cast<HDC>(w);const auto p=a->colors();
    SetTextColor(dc,calcColor(p.text));SetBkColor(dc,calcColor(p.card));SetDCBrushColor(dc,calcColor(p.card));
    return (LRESULT)GetStockObject(DC_BRUSH);
   }
   case WM_COMMAND:
    if(HIWORD(w)==EN_CHANGE&&!a->noteLoading){
     if(HWND(l)==a->noteEdit){a->noteDirty=true;a->noteMessage(L"");SetTimer(h,1,450,nullptr);}
     if(HWND(l)==a->noteSearch)a->filterNotes();
    }
    break;
   case WM_TIMER:
    if(w==2){KillTimer(h,2);if(!a->noteDirty)a->noteMessage(L"");return 0;}
    KillTimer(h,1);
    if(a->saveNote())SetTimer(h,2,1200,nullptr);
    return 0;
   case WM_LBUTTONDOWN:{
    RECT r{};GetClientRect(h,&r);auto dpi=GetDpiForWindow(h);
    int x=MulDiv(GET_X_LPARAM(l),96,dpi),y=MulDiv(GET_Y_LPARAM(l),96,dpi),left=MulDiv(r.right,96,dpi)-167;
    if(y<47){
     if(x>=left&&x<left+152)a->noteAction((x-left)/38);
     else SendMessageW(h,WM_NCLBUTTONDOWN,HTCAPTION,0);
    }else if(y>=106&&y<328&&IsWindowVisible(a->noteSearch)){
     auto row=std::max(0,a->noteCursor-5)+(y-106)/37;
     if(row<int(a->noteMatches.size()))a->showNote(a->noteMatches[row]);
    }
    return 0;
   }
   case WM_DPICHANGED:if(a->noteEdit){auto r=(RECT*)l;SetWindowPos(h,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);a->noteLayout();}return 0;
   case WM_ACTIVATE:if(LOWORD(w)==WA_INACTIVE&&!a->notePinned&&!a->noteDialog&&!di::Popup::active&&IsWindowVisible(h))a->hideNotes(false);return 0;
   case WM_CLOSE:a->hideNotes(true);return 0;
  }
  return DefWindowProcW(h,m,w,l);
 }
 void destroyNotes(){
  if(noteRegistered)UnregisterHotKey(hwnd,5);
  if(noteWindow){saveNote();DestroyWindow(noteWindow);noteWindow=nullptr;noteEdit=noteSearch=nullptr;}
  if(noteFont){DeleteObject(noteFont);noteFont=nullptr;}
 }
 void toggleNotes(){
  if(noteDialog)return;
  if(noteWindow&&IsWindowVisible(noteWindow)){hideNotes(true);return;}
  notePrevious=GetForegroundWindow();MONITORINFO mi{sizeof mi};
  if(!GetMonitorInfoW(MonitorFromWindow(notePrevious,MONITOR_DEFAULTTONEAREST),&mi))return;
  auto r=mi.rcWork;
  int dpi=std::max(96,int(GetDpiForWindow(notePrevious)));
  int w=std::min(int(r.right-r.left),MulDiv(640,dpi,96)),h=std::min(int(r.bottom-r.top),MulDiv(380,dpi,96));
  const int x=(r.left+r.right-w)/2,y=(r.bottom+r.top-h)/2;
  if(!noteWindow){
   WNDCLASSW wc{};wc.lpfnWndProc=notesProc;wc.hInstance=GetModuleHandleW(nullptr);wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
   wc.lpszClassName=L"DIslandNotes";RegisterClassW(&wc);
   noteWindow=CreateWindowExW(WS_EX_TOOLWINDOW,wc.lpszClassName,L"DIsland Scratchpad",WS_POPUP|WS_CLIPCHILDREN,x,y,w,h,nullptr,nullptr,wc.hInstance,this);
   if(!noteWindow)return;
   noteEdit=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_VISIBLE|ES_MULTILINE|ES_AUTOVSCROLL|ES_WANTRETURN,0,0,1,1,noteWindow,nullptr,wc.hInstance,nullptr);
   noteSearch=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|ES_AUTOHSCROLL,0,0,1,1,noteWindow,nullptr,wc.hInstance,nullptr);
   if(!noteEdit||!noteSearch){destroyNotes();registerNotes();return;}
   for(HWND field:{noteEdit,noteSearch})SetWindowSubclass(field,di::editMenuProc,1,0);
   SendMessageW(noteEdit,EM_SETLIMITTEXT,262144,0);SendMessageW(noteSearch,EM_SETLIMITTEXT,256,0);
   loadNotes();
  }
  SetWindowPos(noteWindow,notePinned?HWND_TOPMOST:HWND_TOP,x,y,w,h,SWP_SHOWWINDOW);
  noteLayout();SetForegroundWindow(noteWindow);SetFocus(noteEdit);
 }
