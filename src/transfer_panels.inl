 void transferNotice(Canvas& c,float x,float& y,float w){
  if(!transferStatus.empty()){c.text(transferStatus,rect(x,y,w,26),12,muted());y+=30;}
 }
 void transferRow(Canvas& c,float x,float& y,float w,const std::wstring& title,const wchar_t* label,
                  std::function<void()> action,std::function<std::optional<di::ClipItem>()> payload){
  const auto r=rect(x,y,w-77,34);
  c.fill(r,hover(r)?rgb(di::mixColor(colors().card,colors().accent,.12)):card(),10);
  c.text(title,rect(x+9,y,w-104,34),12,text());
  c.text(L"⠿",rect(x+w-98,y,18,34),14,muted(),false,true);
  hits.push_back({r,action,payload});
  button(c,x+w-72,y,72,34,label,std::move(action));hits.back().transfer=std::move(payload);
  y+=39;
 }
 FilePanelState& filePanel(bool clipboard){return clipboard?clipboardFiles:shelfFiles;}
 void fileFilterChanged(bool clipboard){
  if(fileMarquee&&fileMarquee->clipboard==clipboard)cancelFileMarquee();
  if(pendingClipboard==clipboard)cancelPendingTransfer();
  auto& view=filePanel(clipboard);view.selection.clear();++view.revision;
  scroll=wantedScroll=0;focusIndex=-1;dirty=true;
 }
 void setFileSearch(bool clipboard,std::wstring value){
  auto& view=filePanel(clipboard);
  if(view.search!=value){view.search=std::move(value);fileFilterChanged(clipboard);}
 }
 void transferSearchChar(WPARAM key){
  const auto clipboard=*editingTransferSearch;auto value=filePanel(clipboard).search;
  if(key==8){if(selectTransferSearch)value.clear();else if(!value.empty())value.pop_back();else return;}
  else if(key>=32&&key!=127&&key<65536){
   if(selectTransferSearch)value.clear();
   if(value.size()<150)value+=static_cast<wchar_t>(key);
  }else return;
  selectTransferSearch=false;setFileSearch(clipboard,std::move(value));
 }
 const wchar_t* transferFilterName(bool clipboard,int k)const{
  static constexpr const wchar_t* shelfLabels[]={L"Folders",L"Images",L"Video",L"Audio",L"Docs",L"Other"};
  static constexpr const wchar_t* clipLabels[]={L"Text",L"Links",L"Images",L"Files"};
  if(k<0)return L"All types";
  return clipboard?clipLabels[k]:shelfLabels[k];
 }
 void chooseTransferFilter(bool clipboard){
  HMENU menu=CreatePopupMenu();if(!menu)return;
  auto& view=filePanel(clipboard);
  for(int k=-1;k<(clipboard?4:6);++k)AppendMenuW(menu,MF_STRING|(k==view.filter?MF_CHECKED:0),k+2,transferFilterName(clipboard,k));
  const int pick=capturePopup(menu);
  if(pick&&pick-2!=view.filter){view.filter=pick-2;fileFilterChanged(clipboard);}
 }
 bool transferFileShown(bool clipboard,size_t i){
  auto& view=filePanel(clipboard);
  return di::transferMatches(clipboard?static_cast<int>(di::ClipKind::Files):static_cast<int>(shelfEntries[i].kind),
    view.filter,view.paths[i],view.search);
 }
 std::vector<std::wstring> checkedFilePaths(bool clipboard){
  auto& view=filePanel(clipboard);std::vector<std::wstring> chosen;
  for(size_t i=0;i<view.paths.size();++i)
   if(view.selection.contains(view.paths[i])&&transferFileShown(clipboard,i))chosen.push_back(view.paths[i]);
  return chosen;
 }
 void undoRemovedFiles(bool clipboard){
  if(clipboard){
   if(clipboardUndo.empty())return;
   if(!clipHistory.restoreFiles(clipboardUndo)){transferStatus=L"Clipboard history is full, or file history is off.";return;}
   clipboardUndo.clear();refreshClipboardFiles();++clipEpoch;
  }else{
   if(shelfUndo.empty())return;
   auto missing=[&](const auto& p){return std::none_of(shelfEntries.begin(),shelfEntries.end(),[&](const auto& e){return e.path==p.path;});};
   const size_t add=static_cast<size_t>(std::count_if(shelfUndo.begin(),shelfUndo.end(),missing));
   if(shelfEntries.size()+add>64){transferStatus=L"Shelf is full. Remove an item before undoing.";return;}
   for(auto& p:shelfUndo)if(missing(p))shelfEntries.push_back(std::move(p));
   shelfUndo.clear();refreshShelfFiles();
  }
  transferStatus=L"Restored removed files.";focusIndex=-1;dirty=true;
 }
 void revealTransferFile(const std::wstring& path){
  PIDLIST_ABSOLUTE id=nullptr;
  if(FAILED(SHParseDisplayName(path.c_str(),nullptr,&id,0,nullptr))||!id){
   transferStatus=L"Explorer could not find this file.";return;
  }
  auto parent=ILCloneFull(id);HRESULT hr=E_FAIL;
  if(parent&&ILRemoveLastID(parent)){
   PCUITEMID_CHILD child=reinterpret_cast<PCUITEMID_CHILD>(ILFindLastID(id));
   hr=SHOpenFolderAndSelectItems(parent,1,&child,0);
  }
  CoTaskMemFree(parent);CoTaskMemFree(id);
  transferStatus=SUCCEEDED(hr)?L"":L"Explorer could not reveal this file.";
 }
 void transferToolbar(Canvas& c,float x,float& y,float w,bool clipboard){
  auto& view=filePanel(clipboard);
  const bool editing=editingTransferSearch&&*editingTransferSearch==clipboard;
  const auto input=rect(x,y,w-96,31);
  c.fill(input,card(),9);if(editing)c.outline(input,ac(),9,1.5f);
  auto label=view.search.empty()?(clipboard?L"Find in Clipboard…":L"Find on Shelf…"):view.search+(editing?L" │":L"");
  c.text(label,rect(x+8,y,w-146,31),12,view.search.empty()?muted():text());
  hits.push_back({input,[this,clipboard]{editingTransferSearch=clipboard;selectTransferSearch=true;SetFocus(hwnd);}});
  button(c,x+w-94,y,94,31,transferFilterName(clipboard,view.filter),[this,clipboard]{editingTransferSearch.reset();chooseTransferFilter(clipboard);});
  if(!view.search.empty())button(c,x+w-131,y+2,31,27,L"×",[this,clipboard]{setFileSearch(clipboard,L"");});
  else hits.push_back({{0,0,-1,-1},[]{}});
  y+=35;
  const bool any=!view.selection.empty();
  const bool undo=clipboard?!clipboardUndo.empty():!shelfUndo.empty();
  c.text(std::to_wstring(view.selection.size())+L" selected",rect(x+3,y,w-198,30),12,any?text():muted());
  auto action=[&](float left,float width,const wchar_t* text,bool enabled,std::function<void()> run){
   if(enabled)button(c,left,y,width,30,text,std::move(run));
   else{c.text(text,rect(left,y,width,30),12,muted(),false,true);hits.push_back({{0,0,-1,-1},[]{}});}
  };
  action(x+w-190,53,L"Copy",any,[this,clipboard]{
   auto paths=checkedFilePaths(clipboard);
   if(!paths.empty())transferStatus=copyClip(hwnd,di::ClipItem::fromFiles(std::move(paths)))?L"Copied selected files.":L"Could not copy selected files.";
  });
  action(x+w-132,68,L"Remove",any,[this,clipboard]{removeSelectedFiles(clipboard);});
  action(x+w-59,59,L"Undo",undo,[this,clipboard]{undoRemovedFiles(clipboard);});
  y+=37;
 }
 void refreshFilePanel(bool clipboard,std::vector<std::wstring> paths){
  auto& view=filePanel(clipboard);if(view.paths==paths)return;
  if(fileMarquee&&fileMarquee->clipboard==clipboard)cancelFileMarquee();
  view.paths=std::move(paths);view.selection.retain(view.paths);++view.revision;
  if(page==(clipboard?11:12))focusIndex=-1;
 }
 void refreshShelfFiles(){
  std::stable_sort(shelfEntries.begin(),shelfEntries.end(),[](auto& a,auto& b){return a.kind<b.kind;});
  std::vector<std::wstring> paths;paths.reserve(shelfEntries.size());
  for(const auto& e:shelfEntries)paths.push_back(e.path);
  refreshFilePanel(false,std::move(paths));
 }
 void refreshClipboardFiles(){refreshFilePanel(true,clipHistory.filePaths());}
 static bool insideFileRect(D2D1_RECT_F r,float x,float y){
  return x>=r.left&&x<r.right&&y>=r.top&&y<r.bottom;
 }
 di::SelectionRect marqueeBox() {
  auto& m=*fileMarquee;
  float px=(m.clientEnd.x-originX())/scale(),py=(m.clientEnd.y-originY())/scale();
  px=std::clamp(px,fileViewport.left,fileViewport.right);
  py=std::clamp(py,fileViewport.top,fileViewport.bottom);
  auto box=di::selectionRect(m.x,m.y,px,py+scroll);
  // A straight vertical drag along the check column still selects intersecting rows.
  if(box.right-box.left<1.f)box.right=box.left+1.f;
  return box;
 }
 bool marqueeIncludes(D2D1_RECT_F row){
  return di::selectionIntersects(marqueeBox(),{row.left,row.top+scroll,row.right,row.bottom+scroll});
 }
 bool beginFileMarquee(POINT client,float x,float y){
  if(!expanded||quickOpen||(page!=11&&page!=12)||fileRows.empty()||
     fileRowsRevision!=filePanel(page==11).revision||
     !insideFileRect(fileViewport,x,y)||y<fileListTop)return false;
  std::optional<size_t> check;
  for(const auto& row:fileRows)if(insideFileRect(row.check,x,y)){check=row.index;break;}
  if(!check){
   for(const auto& hit:hits)if(insideFileRect(hit.r,x,y))return false;
  }
  const bool clipboard=page==11;
  fileMarquee=FileMarquee{client,client,x,y+scroll,check,clipboard,false,filePanel(clipboard).revision};
  wantedScroll=scroll;SetCapture(hwnd);return true;
 }
 void moveFileMarquee(POINT client){
  auto& m=*fileMarquee;m.clientEnd=client;
  auto dpi=GetDpiForWindow(hwnd);
  m.moved=m.moved||std::abs(client.x-m.clientStart.x)>=std::max(1,GetSystemMetricsForDpi(SM_CXDRAG,dpi))||
                    std::abs(client.y-m.clientStart.y)>=std::max(1,GetSystemMetricsForDpi(SM_CYDRAG,dpi));
  if(m.moved)dirty=true;
 }
 void scrollFileMarquee(double dt){
  if(fileViewport.bottom<=fileViewport.top)return;
  const auto py=(fileMarquee->clientEnd.y-originY())/scale();
  const float distance=std::min(24.f,(fileViewport.bottom-fileViewport.top)/3.f);
  const float speed=py<fileViewport.top+distance?-380.f:py>fileViewport.bottom-distance?380.f:0.f;
  const auto next=std::clamp(scroll+speed*static_cast<float>(dt),0.f,maxScroll);
  if(next!=scroll){scroll=wantedScroll=next;dirty=true;}
 }
 void drawFileMarquee(Canvas& c){
  if(fileViewport.bottom<=fileViewport.top)return;
  auto r=marqueeBox();r.top=std::max(fileViewport.top,r.top-scroll);r.bottom=std::min(fileViewport.bottom,r.bottom-scroll);
  if(r.bottom<=r.top)return;
  const D2D1_RECT_F bounds{r.left,r.top,r.right,r.bottom};
  c.fill(bounds,rgb(colors().accent,.17f),3.f);c.outline(bounds,rgb(colors().accent,.75f),3.f,1.f);
 }
 void cancelFileMarquee(){
  if(!fileMarquee)return;
  fileMarquee.reset();suppressTransferClick=true;
  if(GetCapture()==hwnd)ReleaseCapture();
  dirty=true;
 }
 void finishFileMarquee(POINT client){
  moveFileMarquee(client);
  const auto m=*fileMarquee;
  auto& view=filePanel(m.clipboard);
  if(view.revision==m.revision&&expanded&&page==(m.clipboard?11:12)){
   if(m.moved){
    std::vector<std::wstring> pick;
    for(const auto& row:fileRows)if(marqueeIncludes(row.body))pick.push_back(view.paths[row.index]);
    view.selection.replace(pick);
   }else if(m.check){
    const float x=(client.x-originX())/scale(),y=(client.y-originY())/scale();
    for(const auto& row:fileRows)if(row.index==*m.check&&insideFileRect(row.check,x,y)){
     view.selection.toggle(view.paths[row.index]);break;
    }
   }
  }
  fileMarquee.reset();focusIndex=-1;if(GetCapture()==hwnd)ReleaseCapture();dirty=true;
 }
 void removeSelectedFiles(bool clipboard){
  auto& view=filePanel(clipboard);
  if(view.selection.empty())return;
  if(pendingTransfer&&pendingTransfer->kind==di::ClipKind::Files&&pendingClipboard==clipboard)cancelPendingTransfer();
  if(clipboard){
   auto paths=checkedFilePaths(true);
   if(clipHistory.removeFiles(paths)){clipboardUndo=std::move(paths);++clipEpoch;}
   refreshClipboardFiles();
  }else{
   auto paths=checkedFilePaths(false);
   const std::set<std::wstring> keys(paths.begin(),paths.end());
   shelfUndo.clear();
   std::erase_if(shelfEntries,[&](const auto& e){if(!keys.contains(e.path))return false;shelfUndo.push_back(e);return true;});
   refreshShelfFiles();
  }
  view.selection.clear();transferStatus.clear();focusIndex=-1;
 }
 void transferFileRow(Canvas& c,float x,float& y,float w,size_t index,bool clipboard){
  auto& view=filePanel(clipboard);
  auto row=rect(x,y,w,34),check=rect(x,y,33,34),body=rect(x+34,y,w-172,34);
  fileRows.push_back({index,row,check});
  if(row.bottom>fileViewport.top&&row.top<fileViewport.bottom){
   const bool selected=fileMarquee&&fileMarquee->moved?marqueeIncludes(row):view.selection.contains(view.paths[index]);
   c.fill(body,selected?rgb(di::mixColor(colors().card,colors().accent,.22)):hover(body)?rgb(di::mixColor(colors().card,colors().accent,.12)):card(),10);
   auto path=std::filesystem::path(view.paths[index]);auto name=path.filename().wstring();
   if(name.empty())name=path.wstring();
   c.text(name,rect(x+42,y,w-200,34),12,text());
   c.text(L"⠿",rect(x+w-158,y,18,34),14,muted(),false,true);
   if(selected)c.dot(x+16,y+17,9,ac());
   else c.outline(rect(x+7,y+8,18,18),hover(check)?ac():muted(),9,1.5f);
   if(selected){
    c.line(x+12,y+17,x+15,y+20,buttonInk(),1.8f);c.line(x+15,y+20,x+21,y+14,buttonInk(),1.8f);
   }
   auto current=[this,clipboard,index,revision=view.revision]{
    auto& state=filePanel(clipboard);return state.revision==revision&&index<state.paths.size();
   };
   auto click=[this,clipboard,index,current]{
    if(!current())return;
    const auto& p=filePanel(clipboard).paths[index];
    if(clipboard){transferStatus=copyClip(hwnd,di::ClipItem::fromFiles({p}))?L"":L"Could not copy this file.";return;}
    const auto result=ShellExecuteW(hwnd,L"open",p.c_str(),nullptr,nullptr,SW_SHOWNORMAL);
    transferStatus=reinterpret_cast<INT_PTR>(result)>32?L"":L"Windows could not open this item.";
   };
   hits.push_back({check,[this,clipboard,index,current]{if(current()){auto& state=filePanel(clipboard);state.selection.toggle(state.paths[index]);}}});
   hits.push_back({body,click,[this,clipboard,index,current]() -> std::optional<di::ClipItem>{
    if(!current())return {};
    auto& state=filePanel(clipboard);
    return di::ClipItem::fromFiles(state.selection.contains(state.paths[index])?checkedFilePaths(clipboard):std::vector<std::wstring>{state.paths[index]});
   }});
   button(c,x+w-133,y,56,34,L"Reveal",[this,clipboard,index,current]{if(current())revealTransferFile(filePanel(clipboard).paths[index]);});
   hits.back().pressBound=true;
   button(c,x+w-72,y,72,34,clipboard?L"Copy":L"Open",click);
   hits.back().pressBound=true;
  }
  y+=39;
 }
 void shelfPanel(Canvas& c,float x,float& y,float w){
  button(c,x,y,w,32,L"Clear shelf",[this]{if(pendingTransfer&&!pendingClipboard)cancelPendingTransfer();shelfEntries.clear();shelfUndo.clear();refreshShelfFiles();transferStatus.clear();});y+=37;
  transferNotice(c,x,y,w);
  if(shelfEntries.empty()){c.text(L"Drop files or folders to keep them here for this session.",rect(x,y,w,30),12,muted());y+=34;return;}
  fileListTop=y;
  static constexpr const wchar_t* labels[]={L"Folders",L"Images",L"Video",L"Audio",L"Documents",L"Other"};
  std::optional<di::ShelfKind> last;
  for(size_t i=0;i<shelfEntries.size();++i)if(transferFileShown(false,i)){
   const auto kind=shelfEntries[i].kind;
   if(!last||kind!=*last)section(c,x,y,w,labels[static_cast<size_t>(kind)]);
   last=kind;
   transferFileRow(c,x,y,w,i,false);
  }
  if(!last){c.text(L"No matching files",rect(x,y,w,34),13,muted());y+=38;}
 }
 void clipboardPanel(Canvas& c,float x,float& y,float w){
  toggle(c,x,y,w,L"Clipboard history",clipHistory.enabled(),[this]{
   const bool on=!clipHistory.enabled();
   if(cfg.put(L"clipboard",on)){clipHistory.setEnabled(on);if(!on){cancelClipboardDrag();clipboardUndo.clear();editingTransferSearch.reset();}refreshClipboardFiles();++clipEpoch;transferStatus.clear();}
   else transferStatus=L"Could not save the Clipboard history setting.";
  });
  if(clipHistory.enabled())toggle(c,x,y,w,L"Include images and files",clipHistory.richEnabled(),[this]{
   const bool on=!clipHistory.richEnabled();
   if(cfg.put(L"clipboardRich",on)){clipHistory.setRichEnabled(on);if(!on){clipboardUndo.clear();if(!pendingTransfer||pendingTransfer->rich())cancelClipboardDrag();}refreshClipboardFiles();++clipEpoch;transferStatus.clear();}
   else transferStatus=L"Could not save the images and files setting.";
  });
  else {
   c.text(L"Include images and files",rect(x+2,y,w-55,36),13,muted());
   auto track=card(),thumb=muted();track.a*=.5f;thumb.a*=.5f;
   c.fill(rect(x+w-44,y+8,40,21),track,11);c.dot(x+w-33,y+18.5f,8,thumb);y+=40;
  }
  transferNotice(c,x,y,w);
  if(!clipHistory.enabled())return;
  button(c,x,y,w,32,L"Clear history",[this]{clipHistory.clear();clipboardUndo.clear();cancelClipboardDrag();refreshClipboardFiles();++clipEpoch;transferStatus.clear();});y+=37;
  const auto& items=clipHistory.items();
  if(items.empty()){c.text(L"Items you copy will appear here for this session.",rect(x,y,w,30),12,muted());y+=34;return;}
  static constexpr const wchar_t* labels[]={L"Text",L"Links",L"Images"};
  bool found=false;
  for(size_t k=0;k<3;++k){
   bool titled=false;
   for(size_t i=0;i<items.size();++i){
    const auto& item=items[i];if(static_cast<size_t>(item.kind)!=k)continue;
    auto findLabel=item.kind==di::ClipKind::Image?L"Clipboard image":item.text;
    if(!di::transferMatches(static_cast<int>(k),clipboardFiles.filter,findLabel,clipboardFiles.search))continue;
    found=true;
    if(!titled){section(c,x,y,w,labels[k]);titled=true;}
     auto name=item.kind==di::ClipKind::Image?L"Clipboard image":item.text.substr(0,180);
    for(auto& ch:name)if(ch==L'\r'||ch==L'\n'||ch==L'\t')ch=L' ';
    auto payload=[this,i,epoch=clipEpoch,revision=clipboardFiles.revision]() -> std::optional<di::ClipItem>{
     if(epoch!=clipEpoch||revision!=clipboardFiles.revision||i>=clipHistory.items().size())return {};
     return clipHistory.items()[i];
    };
    transferRow(c,x,y,w,name,L"Copy",[this,payload]{
     if(auto item=payload())transferStatus=copyClip(hwnd,*item)?L"":L"Could not copy this item.";
    },payload);
   }
  }
  bool files=false;fileListTop=y;
  for(size_t i=0;i<clipboardFiles.paths.size();++i)if(transferFileShown(true,i)){
   if(!files){section(c,x,y,w,L"Files");found=files=true;}
   transferFileRow(c,x,y,w,i,true);
  }
  if(!found){c.text(L"No matching Clipboard items",rect(x,y,w,34),13,muted());y+=38;}
 }
 void startupToggle(Canvas& c,float x,float& y,float w){
  toggle(c,x,y,w,L"Start with Windows",signIn==di::StartupState::On,[this]{
   const bool requested=signIn!=di::StartupState::On;
   const auto hr=di::setStartup(signInFolder,signInExecutable,requested);
   signIn=di::startupState(signInFolder,signInExecutable);
   startupStatus=SUCCEEDED(hr)?L"":L"Could not change the Windows startup shortcut.";
  });
  const wchar_t* note=signIn==di::StartupState::Conflict?L"A different DIsland startup shortcut was left unchanged.":
    signIn==di::StartupState::Unavailable?L"The Windows Startup folder is unavailable.":startupStatus.c_str();
  if(*note){c.text(note,rect(x,y,w,27),12,muted());y+=30;}
 }
 void clipboard(){
  if(!clipHistory.enabled())return;
  ComPtr<IDataObject> data;if(FAILED(OleGetClipboard(&data))||!data)return;
  auto item=readClip(*data.Get(),clipHistory.richEnabled(),*gfx.wic.Get());
  if(item&&clipHistory.remember(std::move(*item))){
   if(expanded&&page==11&&!quickOpen)focusIndex=-1;
   refreshClipboardFiles();++clipEpoch;dirty=true;
  }
 }
 void dropFiles(HDROP drop){
  struct Finish{HDROP h;~Finish(){DragFinish(h);}} finish{drop};
  const UINT count=DragQueryFileW(drop,0xffffffff,nullptr,0);
  for(UINT i=0;i<count&&shelfEntries.size()<64;++i){
   const UINT n=DragQueryFileW(drop,i,nullptr,0);if(!n||n>32767)continue;
   std::wstring p(static_cast<size_t>(n)+1,L'\0');
   if(DragQueryFileW(drop,i,p.data(),n+1)!=n)continue;
   p.resize(n);
   if(std::none_of(shelfEntries.begin(),shelfEntries.end(),[&](const auto& e){return e.path==p;})){
    std::error_code ec;const auto kind=di::shelfKind(p,std::filesystem::is_directory(p,ec));
    shelfEntries.push_back({std::move(p),kind});
   }
  }
  refreshShelfFiles();transferStatus.clear();navigate(12);
 }
 void cancelPendingTransfer(){
  if(!pendingTransfer&&!pendingTransferClick)return;
  pendingTransfer.reset();pendingTransferClick={};suppressTransferClick=true;
  if(GetCapture()==hwnd)ReleaseCapture();
 }
 void cancelClipboardDrag(){if(pendingClipboard)cancelPendingTransfer();}
 void startOutboundDrag(){
  if(pendingClipboard&&(!clipHistory.enabled()||(pendingTransfer->rich()&&!clipHistory.richEnabled()))){
   cancelClipboardDrag();return;
  }
  auto item=std::move(*pendingTransfer);pendingTransfer.reset();pendingTransferClick={};
  suppressTransferClick=true;draggingTransfer=true;
  struct Reset{bool& f;~Reset(){f=false;}} reset{draggingTransfer};
  ReleaseCapture();
  const bool fileDrag=item.kind==di::ClipKind::Files;
  if(fileDrag){
   std::erase_if(item.files,[](const auto& path){std::error_code ec;return !std::filesystem::exists(path,ec);});
   if(item.files.empty()){transferStatus=L"These files are no longer available.";dirty=true;return;}
  }
  if(fileDrag){hideForFileTransfer=true;ShowWindow(hwnd,SW_HIDE);}
  DWORD effect=0;auto hr=dragClip(item,&effect);
  transferStatus=FAILED(hr)?L"Could not start this drag.":L"";dirty=true;
  if(fileDrag){
   hideForFileTransfer=false;
   if(!IsWindow(hwnd))return;
   if(di::keepTransferCollapsed(hr==DRAGDROP_S_DROP,(effect&DROPEFFECT_COPY)!=0)){
    collapse(true);draw();
   }
   updateVisibility();
  }
 }
