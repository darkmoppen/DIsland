 std::map<size_t,ComPtr<ID2D1Bitmap>> clipThumbs;size_t thumbEpoch=~size_t{};
 enum ShelfFilter { ShelfAll,ShelfText,ShelfLinks,ShelfImages,ShelfFiles,ShelfColors,ShelfCode };
 int shelfFilter=ShelfAll;
 ShelfFilter clipItemType(const di::ClipItem& item)const{
  if(item.kind==di::ClipKind::Link)return ShelfLinks;
  if(item.kind==di::ClipKind::Image)return ShelfImages;
  if(item.kind==di::ClipKind::Files)return ShelfFiles;
  const auto& value=item.text;
  const bool color=value.starts_with(L"#")&&(value.size()==4||value.size()==7||value.size()==9)&&
   std::all_of(value.begin()+1,value.end(),[](wchar_t ch){return std::iswxdigit(ch)!=0;});
  const bool code=value.starts_with(L"```")||value.starts_with(L"#include ")||
   value.starts_with(L"def ")||value.starts_with(L"function ")||
   (value.find(L'\n')!=value.npos&&value.find(L'{')!=value.npos&&value.find(L'}')!=value.npos);
  return color?ShelfColors:code?ShelfCode:ShelfText;
 }
 void clipCard(Canvas& c,float x,float y,float w,size_t id,const di::ClipItem& item,std::function<std::optional<di::ClipItem>()> payload){
  const bool image=item.kind==di::ClipKind::Image;
  const float height=100.f;
  auto r=rect(x,y,w,height);auto copy=[this,payload]{if(auto data=payload())transferStatus=copyClip(hwnd,*data)?L"":L"Could not copy this item.";};
  if(r.bottom>=fileViewport.top&&r.top<=fileViewport.bottom){
   c.fill(r,hover(r)?hoverCard():card(),12);
   if(image&&item.dib.size()>=sizeof(BITMAPINFOHEADER)){
    BITMAPINFOHEADER h{};memcpy(&h,item.dib.data(),sizeof h);
    if(h.biWidth>0&&h.biWidth<=8192&&h.biHeight<0&&h.biHeight>=-8192&&h.biBitCount==32&&item.dib.size()>=sizeof h+size_t(h.biWidth)*(-h.biHeight)*4){
     auto& thumb=clipThumbs[id];int sw=h.biWidth,sh=-h.biHeight;float ratio=std::min({1.f,128.f/sw,74.f/sh});int tw=std::max(1,int(sw*ratio)),th=std::max(1,int(sh*ratio));
     if(!thumb){std::vector<BYTE> pixels(tw*th*4);auto src=item.dib.data()+sizeof h;
      for(int j=0;j<th;++j)for(int i=0;i<tw;++i)memcpy(pixels.data()+4*(j*tw+i),src+4*((j*sh/th)*sw+i*sw/tw),4);
      static_cast<ID2D1RenderTarget*>(c.d.Get())->CreateBitmap(D2D1::SizeU(tw,th),pixels.data(),tw*4,D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE)),&thumb);}
     c.drawPicture(thumb.Get(),rect(x+8,y+7,w-16,49),8);
     c.text(std::to_wstring(sw)+L" × "+std::to_wstring(sh),rect(x+9,y+56,w-18,14),10,muted(),false,true);
    }
   }else{
    const wchar_t* labels[]={L"",L"Text",L"Link",L"Image",L"File",L"Color",L"Code"};
    c.text(labels[clipItemType(item)],rect(x+9,y+5,w-18,19),11,ac(),true);
    ComPtr<IDWriteTextFormat> format;
    if(SUCCEEDED(gfx.dw->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_NORMAL,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,13,L"",&format))){
     format->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);auto str=item.text.substr(0,400);
     auto box=rect(x+9,y+26,w-18,39);c.d->DrawText(str.c_str(),static_cast<UINT32>(str.size()),format.Get(),box,c.brush(text()),D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
   }
   hits.push_back({r,copy,payload,true,true});
   button(c,x+8,y+72,w-16,22,L"Copy",copy);hits.back().pressBound=true;hits.back().clipboard=true;
  }
 }
 FilePanelState& filePanel(bool clipboard){return clipboard?clipboardFiles:shelfFiles;}
 void fileFilterChanged(bool clipboard){
  if(fileMarquee&&fileMarquee->clipboard==clipboard)cancelFileMarquee();
  if(pendingClipboard==clipboard)cancelPendingTransfer();
  auto& view=filePanel(clipboard);view.selection.clear();view.anchor.clear();++view.revision;
  dirty=true;focusIndex=-1;
 }
 void setFileSearch(bool clipboard,std::wstring value){
  auto& view=filePanel(clipboard);
  if(view.search!=value){view.search=std::move(value);fileFilterChanged(clipboard);}
 }
 void setShelfSearch(const std::wstring& value){
  setFileSearch(false,value);setFileSearch(true,value);
  scroll=wantedScroll=0;
 }
 void transferSearchChar(WPARAM key){
  const auto clipboard=*editingTransferSearch;auto value=filePanel(clipboard).search;
  if(key==8){if(selectTransferSearch)value.clear();else if(!value.empty())value.pop_back();else return;}
  else if(key>=32&&key!=127&&key<65536){
   if(selectTransferSearch)value.clear();
   if(value.size()<150)value+=static_cast<wchar_t>(key);
  }else return;
  selectTransferSearch=false;setShelfSearch(value);
 }
 bool transferFileShown(bool clipboard,size_t i){
  auto& view=filePanel(clipboard);
  if(shelfFilter!=ShelfAll&&shelfFilter!=ShelfFiles&&shelfFilter!=ShelfImages)return false;
  if(shelfFilter==ShelfImages&&(clipboard?di::shelfKind(view.paths[i],false):shelfEntries[i].kind)!=di::ShelfKind::Images)return false;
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
 std::vector<std::wstring> visibleFilePaths(bool clipboard){
  auto& view=filePanel(clipboard);std::vector<std::wstring> paths;
  for(size_t i=0;i<view.paths.size();++i)if(transferFileShown(clipboard,i))paths.push_back(view.paths[i]);return paths;
 }
 void selectTransferRow(bool clipboard,size_t index,bool toggle=false){
  auto& state=filePanel(clipboard);if(index>=state.paths.size())return;
  activeFileClipboard=clipboard;const auto& path=state.paths[index];
  if(GetKeyState(VK_SHIFT)<0){
   std::vector<std::wstring> ordered;
   for(const auto& row:fileRows)if(row.clipboard==clipboard&&row.revision==state.revision)ordered.push_back(state.paths[row.index]);
   state.selection.selectRange(state.anchor,path,ordered,GetKeyState(VK_CONTROL)<0);
  }
  else{if(toggle||GetKeyState(VK_CONTROL)<0)state.selection.toggle(path);else state.selection.replace({path});state.anchor=path;}
  dirty=true;
 }
 void openTransferRow(bool clipboard,size_t index){
  auto& state=filePanel(clipboard);if(index>=state.paths.size())return;const auto path=state.paths[index];
  if(clipboard){transferStatus=copyClip(hwnd,di::ClipItem::fromFiles({path}))?L"":L"Could not copy this file.";}
  else{const auto result=ShellExecuteW(hwnd,L"open",path.c_str(),nullptr,nullptr,SW_SHOWNORMAL);transferStatus=reinterpret_cast<INT_PTR>(result)>32?L"":L"Windows could not open this item.";}
  dirty=true;
 }
 void transferToolbar(Canvas& c,float x,float& y,float w,bool clipboard){
  auto& view=filePanel(clipboard);
  const bool any=!view.selection.empty();
  const bool undo=clipboard?!clipboardUndo.empty():!shelfUndo.empty();
  auto visible=visibleFilePaths(clipboard);const bool all=view.selection.all(visible);
  const float cell=w/6.f;
  const auto source=std::wstring(clipboard?L"Clipboard files":L"Shelf files")+
    (any?L" ("+std::to_wstring(view.selection.size())+L")":L"")+L"  ⌄";
  button(c,x,y,2*cell-5,30,source,[this]{shelfOptions();});
  auto action=[&](int column,const wchar_t* label,bool enabled,std::function<void()> run,bool active=false){
   const float left=x+column*cell;
   if(enabled)button(c,left,y,cell-4,30,label,std::move(run),active);
   else c.text(label,rect(left,y,cell-4,30),12,muted(),false,true);
  };
  action(2,all?L"Deselect":L"Select all",!visible.empty(),[this,clipboard]{
   filePanel(clipboard).selection.toggleGroup(visibleFilePaths(clipboard));
  },all);
  transferCopyButton[clipboard]=any?rect(x+3*cell,y,cell-4,30):D2D1_RECT_F{};
  action(3,L"Copy",any,[this,clipboard]{
   auto paths=checkedFilePaths(clipboard);
   if(!paths.empty())transferStatus=copyClip(hwnd,di::ClipItem::fromFiles(std::move(paths)))?L"Copied selected files.":L"Could not copy selected files.";
  });
  action(4,L"Remove",any,[this,clipboard]{removeSelectedFiles(clipboard);});
  action(5,L"Undo",undo,[this,clipboard]{undoRemovedFiles(clipboard);});
 }
 void refreshFilePanel(bool clipboard,std::vector<std::wstring> paths){
  auto& view=filePanel(clipboard);if(view.paths==paths)return;
  if(fileMarquee&&fileMarquee->clipboard==clipboard)cancelFileMarquee();
  view.paths=std::move(paths);view.selection.retain(view.paths);++view.revision;
  if(page==12)focusIndex=-1;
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
 D2D1_RECT_F fileListViewport(bool clipboard)const{
  const auto& section=fileSections[clipboard];
  return {fileViewport.left,std::clamp(section.listTop,fileViewport.top,fileViewport.bottom),
          fileViewport.right,std::clamp(section.bottom,fileViewport.top,fileViewport.bottom)};
 }
 di::SelectionRect marqueeBox() {
  auto& m=*fileMarquee;
  float px=(m.clientEnd.x-originX())/scale(),py=(m.clientEnd.y-originY())/scale();
  px=std::clamp(px,fileViewport.left,fileViewport.right);
  const auto bounds=fileListViewport(m.clipboard);
  py=std::clamp(py,bounds.top,bounds.bottom);
  auto box=di::selectionRect(m.x,m.y,px,py+scroll);
  // A straight vertical drag along the check column still selects intersecting rows.
  if(box.right-box.left<1.f)box.right=box.left+1.f;
  return box;
 }
 bool marqueeIncludes(D2D1_RECT_F row){
  return di::selectionIntersects(marqueeBox(),{row.left,row.top+scroll,row.right,row.bottom+scroll});
 }
 bool beginFileMarquee(POINT client,float x,float y){
  if(!expanded||quickOpen||page!=12||fileRows.empty()||fileViewport.bottom<=fileViewport.top)return false;
  bool clipboard=activeFileClipboard;
  for(const auto& row:fileRows)if(insideFileRect(row.body,x,y)){clipboard=row.clipboard;break;}
  if(fileSections[clipboard].revision!=filePanel(clipboard).revision||
     !insideFileRect(fileListViewport(clipboard),x,y))return false;
  std::optional<size_t> check;
  for(const auto& row:fileRows)if(row.clipboard==clipboard&&insideFileRect(row.check,x,y)){check=row.index;break;}
  if(!check){
   for(const auto& hit:hits)if(insideFileRect(hit.r,x,y))return false;
  }
  fileMarquee=FileMarquee{client,client,x,y+scroll,check,clipboard,false,filePanel(clipboard).revision,GetKeyState(VK_CONTROL)<0};activeFileClipboard=clipboard;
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
  const auto& section=fileSections[fileMarquee->clipboard];
  const auto lo=std::clamp(scroll+section.listTop-fileViewport.top,0.f,scroll);
  const auto hi=std::max(scroll,std::min(maxScroll,scroll+section.bottom-fileViewport.bottom));
  const auto next=std::clamp(scroll+speed*static_cast<float>(dt),lo,hi);
  if(next!=scroll){scroll=wantedScroll=next;dirty=true;}
 }
 void drawFileMarquee(Canvas& c){
  if(fileViewport.bottom<=fileViewport.top)return;
  const auto clip=fileListViewport(fileMarquee->clipboard);
  auto r=marqueeBox();r.top=std::max(clip.top,r.top-scroll);r.bottom=std::min(clip.bottom,r.bottom-scroll);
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
  if(view.revision==m.revision&&expanded&&page==12){
   if(m.moved){
    std::vector<std::wstring> pick;
    for(const auto& row:fileRows)if(row.clipboard==m.clipboard&&marqueeIncludes(row.body))pick.push_back(view.paths[row.index]);
    if(m.additive)view.selection.add(pick);else view.selection.replace(pick);
   }else if(m.check){
    const float x=(client.x-originX())/scale(),y=(client.y-originY())/scale();
    for(const auto& row:fileRows)if(row.clipboard==m.clipboard&&row.index==*m.check&&insideFileRect(row.check,x,y)&&insideFileRect(fileListViewport(m.clipboard),x,y)){
     selectTransferRow(m.clipboard,row.index,true);break;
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
 void transferFileRow(Canvas& c,float x,float y,float w,size_t index,bool clipboard){
  auto& view=filePanel(clipboard);
  auto row=rect(x,y,w,100),check=rect(x+4,y+4,24,24),body=rect(x+30,y+4,w-36,62);
  fileRows.push_back({index,view.revision,row,check,clipboard});
  if(row.bottom>fileViewport.top&&row.top<fileViewport.bottom){
   const bool selected=fileMarquee&&fileMarquee->clipboard==clipboard&&fileMarquee->moved?(marqueeIncludes(row)||(fileMarquee->additive&&view.selection.contains(view.paths[index]))):view.selection.contains(view.paths[index]);
   c.fill(row,selected?rgb(di::mixColor(colors().card,colors().accent,.24)):hover(body)?hoverCard():card(),12);
   auto path=std::filesystem::path(view.paths[index]);auto name=path.filename().wstring();
   if(name.empty())name=path.wstring();
   const auto kind=clipboard?di::shelfKind(path,false):shelfEntries[index].kind;
   const bool preview=kind==di::ShelfKind::Images&&c.picture(path.wstring(),rect(x+33,y+6,w-42,36),7);
   if(!preview)icon(c,kind==di::ShelfKind::Folders?22:kind==di::ShelfKind::Images?3:kind==di::ShelfKind::Audio?1:2,
    rect(x+(w-28)/2,y+6,28,29),ac());
   const float labelTop=preview?43.f:36.f;
   c.text(name,rect(x+8,y+labelTop,w-16,16),12,text(),selected,true);
   c.text(clipboard?L"Clipboard file":path.parent_path().filename().wstring(),
    rect(x+8,y+labelTop+17,w-16,12),10,muted(),false,true);
   if(selected)c.dot(x+16,y+16,8,ac());
   else c.outline(rect(x+8,y+8,16,16),hover(check)?ac():muted(),7,1.5f);
   if(selected){
    c.line(x+12,y+17,x+15,y+20,buttonInk(),1.8f);c.line(x+15,y+20,x+21,y+14,buttonInk(),1.8f);
   }
   auto current=[this,clipboard,index,revision=view.revision]{
    auto& state=filePanel(clipboard);return state.revision==revision&&index<state.paths.size();
   };
   auto open=[this,clipboard,index,current]{if(current())openTransferRow(clipboard,index);};
   auto click=[this,clipboard,index,current]{if(current())selectTransferRow(clipboard,index);};
   hits.push_back({check,[this,clipboard,index,current]{if(current())selectTransferRow(clipboard,index,true);},{},true,clipboard});
   hits.push_back({body,click,[this,clipboard,index,current]() -> std::optional<di::ClipItem>{
    if(!current())return {};
    auto& state=filePanel(clipboard);
    return di::ClipItem::fromFiles(state.selection.contains(state.paths[index])?checkedFilePaths(clipboard):std::vector<std::wstring>{state.paths[index]});
   },true,clipboard});
   button(c,x+7,y+72,(w-19)/2,22,L"Reveal",[this,clipboard,index,current]{if(current())revealTransferFile(filePanel(clipboard).paths[index]);});
   hits.back().pressBound=true;hits.back().clipboard=clipboard;
   button(c,x+w/2+2,y+72,(w-19)/2,22,clipboard?L"Copy":L"Open",open);
   hits.back().pressBound=true;hits.back().clipboard=clipboard;
  }
 }
 void shelfOptions(){
  HMENU menu=CreatePopupMenu();if(!menu)return;
  AppendMenuW(menu,MF_STRING|(!activeFileClipboard?MF_CHECKED:0),1,L"Manage Shelf files");
  AppendMenuW(menu,MF_STRING|(activeFileClipboard?MF_CHECKED:0),2,L"Manage Clipboard files");
  AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
  AppendMenuW(menu,MF_STRING|(clipHistory.enabled()?MF_CHECKED:0),3,L"Clipboard history");
  AppendMenuW(menu,MF_STRING|(clipHistory.richEnabled()?MF_CHECKED:0)|(clipHistory.enabled()?0:MF_GRAYED),4,L"Include Clipboard images and files");
  AppendMenuW(menu,MF_STRING|(shelfEntries.empty()?MF_GRAYED:0),5,L"Clear Shelf files");
  AppendMenuW(menu,MF_STRING|(clipHistory.items().empty()?MF_GRAYED:0),6,L"Clear Clipboard history");
  switch(capturePopup(menu)){
   case 1:activeFileClipboard=false;break;
   case 2:activeFileClipboard=true;break;
   case 3:{
    const bool on=!clipHistory.enabled();
    if(!cfg.put(L"clipboard",on)){transferStatus=L"Could not save the Clipboard history setting.";break;}
    clipHistory.setEnabled(on);
    if(!on){cancelClipboardDrag();clipboardUndo.clear();editingTransferSearch.reset();}
    refreshClipboardFiles();++clipEpoch;transferStatus.clear();break;
   }
   case 4:{
    const bool on=!clipHistory.richEnabled();
    if(!cfg.put(L"clipboardRich",on)){transferStatus=L"Could not save the Clipboard history setting.";break;}
    clipHistory.setRichEnabled(on);
    if(!on){clipboardUndo.clear();if(!pendingTransfer||pendingTransfer->rich())cancelClipboardDrag();}
    refreshClipboardFiles();++clipEpoch;transferStatus.clear();break;
   }
   case 5:
    if(pendingTransfer&&!pendingClipboard)cancelPendingTransfer();
    shelfUndo=std::move(shelfEntries);shelfEntries.clear();refreshShelfFiles();activeFileClipboard=false;transferStatus.clear();break;
   case 6:
    clipHistory.clear();clipboardUndo.clear();cancelClipboardDrag();refreshClipboardFiles();++clipEpoch;transferStatus.clear();break;
  }
  focusIndex=-1;dirty=true;
 }
 void shelfSearchBar(Canvas& c,float x,float y,float w){
  const auto search=rect(x,y,w-88,30);
  c.fill(search,card(),13);if(editingTransferSearch)c.outline(search,ac(),13,1.f);
  c.text(L"\uE721",rect(x+4,y,25,30),13,ac(),false,true,L"Segoe MDL2 Assets");
  c.text(shelfFiles.search.empty()?L"Search Shelf and Clipboard":shelfFiles.search+(editingTransferSearch?L" │":L""),
    rect(x+31,y,w-(shelfFiles.search.empty()?126.f:154.f),30),12,shelfFiles.search.empty()?muted():text());
  hits.push_back({search,[this]{editingTransferSearch=false;selectTransferSearch=true;SetFocus(hwnd);}});
  if(!shelfFiles.search.empty())button(c,x+w-123,y+2,31,26,L"×",[this]{setShelfSearch(L"");});
  button(c,x+w-82,y,82,30,L"Clear",[this]{
   if(shelfEntries.empty()&&clipHistory.items().empty())return;
   dialogOpen=true;
   const int answer=MessageBoxW(hwnd,L"Clear the Shelf and DIsland clipboard history?",L"Clear Shelf",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2);
   dialogOpen=false;if(answer!=IDYES)return;
   cancelPendingTransfer();shelfUndo=std::move(shelfEntries);shelfEntries.clear();
   clipHistory.clear();clipboardUndo.clear();++clipEpoch;refreshShelfFiles();refreshClipboardFiles();transferStatus.clear();dirty=true;
  });
  y+=36;
  const wchar_t* filters[]={L"All",L"Text",L"Links",L"Images",L"Files",L"Colors",L"Code"};
  const float cell=w/7;
  for(int i=0;i<7;++i)button(c,x+i*cell,y,cell-4,27,filters[i],[this,i]{
   shelfFilter=i;shelfFiles.filter=clipboardFiles.filter=-1;
   fileFilterChanged(true);fileFilterChanged(false);
   scroll=wantedScroll=0;dirty=true;
  },shelfFilter==i);
 }
 void combinedShelf(Canvas& c,float x,float& y,float w){
  enum class Source{Dropped,ClipboardFile,ClipboardItem};
  struct Card{Source source;size_t index;};
  const auto& items=clipHistory.items();
  if(thumbEpoch!=clipEpoch||!clipHistory.richEnabled()){clipThumbs.clear();thumbEpoch=clipEpoch;}
  // Alternate types, keeping the original order within each type. Copied text,
  // images and documents can share the first row without section headers.
  std::array<std::vector<Card>,6> kinds;
  for(size_t i=0;i<items.size();++i){
   const auto& item=items[i];const auto type=clipItemType(item);
   if(type==ShelfFiles||(shelfFilter!=ShelfAll&&shelfFilter!=type))continue;
   const auto name=type==ShelfImages?std::wstring(L"Clipboard image"):item.text;
   if(di::transferMatches(static_cast<int>(item.kind),clipboardFiles.filter,name,clipboardFiles.search)){
    const size_t group=type==ShelfText?0:type==ShelfImages?1:type==ShelfLinks?3:type==ShelfColors?4:5;
    kinds[group].push_back({Source::ClipboardItem,i});
   }
  }
  for(bool clipboard:{false,true}){
   auto& view=filePanel(clipboard);
   for(size_t i=0;i<view.paths.size();++i)if(transferFileShown(clipboard,i)){
    const auto kind=clipboard?di::shelfKind(view.paths[i],false):shelfEntries[i].kind;
    kinds[kind==di::ShelfKind::Images?1:2].push_back({clipboard?Source::ClipboardFile:Source::Dropped,i});
   }
   fileSections[clipboard]={y,y,y,view.revision};
  }
  const int columns=std::clamp(static_cast<int>((w+8)/170),1,6);
  const float width=(w-(columns-1)*8)/columns;
  size_t n=0,maxDepth=0;
  for(const auto& group:kinds)maxDepth=std::max(maxDepth,group.size());
  c.d->PushAxisAlignedClip(fileViewport,D2D1_ANTIALIAS_MODE_ALIASED);
  for(size_t depth=0;depth<maxDepth;++depth)for(const auto& group:kinds)if(depth<group.size()){
   const auto [source,index]=group[depth];
   const float left=x+(n%columns)*(width+8),top=y+108.f*static_cast<float>(n/columns);
   if(source==Source::ClipboardItem){
    auto payload=[this,index,epoch=clipEpoch,revision=clipboardFiles.revision]() -> std::optional<di::ClipItem>{
     if(epoch!=clipEpoch||revision!=clipboardFiles.revision||index>=clipHistory.items().size())return {};
     return clipHistory.items()[index];
    };
    clipCard(c,left,top,width,index,items[index],payload);
   }else transferFileRow(c,left,top,width,index,source==Source::ClipboardFile);
   ++n;
  }
  y+=108.f*static_cast<float>((n+columns-1)/columns);
  for(auto& section:fileSections)section.bottom=y;
  if(!n){
   const bool empty=shelfEntries.empty()&&items.empty();
   c.text(empty?L"Shelf is empty":L"No matching items",rect(x,y+8,w,28),15,text(),true,true);y+=38;
  }
  c.text(L"Drop files or folders anywhere on Shelf",rect(x+3,y,w-6,24),11,muted(),false,true);
  y+=27;c.d->PopAxisAlignedClip();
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
   if(expanded&&page==12&&!quickOpen)focusIndex=-1;
   refreshClipboardFiles();++clipEpoch;dirty=true;
  }
 }
 void dropFiles(HDROP drop){
  struct Finish{HDROP h;~Finish(){DragFinish(h);}} finish{drop};
  const UINT count=DragQueryFileW(drop,0xffffffff,nullptr,0);
  std::vector<std::wstring> dropped;bool full=false;
  for(UINT i=0;i<count;++i){
   const UINT n=DragQueryFileW(drop,i,nullptr,0);if(!n||n>32767)continue;
   std::wstring p(static_cast<size_t>(n)+1,L'\0');
   if(DragQueryFileW(drop,i,p.data(),n+1)!=n)continue;
   p.resize(n);
   if(std::none_of(shelfEntries.begin(),shelfEntries.end(),[&](const auto& e){return e.path==p;})){
    if(shelfEntries.size()>=64){full=true;continue;}
    std::error_code ec;const auto kind=di::shelfKind(p,std::filesystem::is_directory(p,ec));
    shelfEntries.push_back({p,kind});
   }
   dropped.push_back(std::move(p));
  }
  refreshShelfFiles();shelfFilter=ShelfAll;shelfFiles.filter=clipboardFiles.filter=-1;
  setShelfSearch(L"");shelfFiles.anchor.clear();
  shelfFiles.selection.replace(dropped);++shelfFiles.revision;activeFileClipboard=false;
  transferStatus=full?L"Shelf is full (64 items). Some items were not added.":L"";navigate(12);scroll=wantedScroll=0;dirty=true;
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
