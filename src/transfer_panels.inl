 std::map<size_t,ComPtr<ID2D1Bitmap>> clipThumbs;size_t thumbEpoch=~size_t{};
 void clipCard(Canvas& c,float x,float& y,float w,size_t id,const di::ClipItem& item,std::function<std::optional<di::ClipItem>()> payload){
  const bool image=item.kind==di::ClipKind::Image;float height=image?86.f:item.kind==di::ClipKind::Link?44.f:68.f;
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
     float px=std::min(w*.40f,128.f),s=std::min(px/tw,74.f/th);
     c.drawPicture(thumb.Get(),rect(x+8+(px-tw*s)/2,y+(height-th*s)/2,tw*s,th*s),7);
     c.text(std::to_wstring(sw)+L" × "+std::to_wstring(sh),rect(x+px+20,y+8,w-px-86,height-16),12,muted());
    }
   }else{
    ComPtr<IDWriteTextFormat> format;
    if(SUCCEEDED(gfx.dw->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_NORMAL,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,13,L"",&format))){
     format->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);auto str=item.text.substr(0,400);
     auto box=rect(x+12,y+8,w-86,height-16);c.d->DrawText(str.c_str(),static_cast<UINT32>(str.size()),format.Get(),box,c.brush(text()),D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
   }
   hits.push_back({r,copy,payload,true});button(c,x+w-62,y+(height-28)/2,55,28,L"Copy",copy);hits.back().transfer=payload;
  }y+=height+6;
 }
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
 void enterTransferSection(bool clipboard){transferJump=clipboard;dirty=true;}
 void fileFilterChanged(bool clipboard){
  if(fileMarquee&&fileMarquee->clipboard==clipboard)cancelFileMarquee();
  if(pendingClipboard==clipboard)cancelPendingTransfer();
  auto& view=filePanel(clipboard);view.selection.clear();view.anchor.clear();++view.revision;
  enterTransferSection(clipboard);focusIndex=-1;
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
 std::vector<std::wstring> visibleFilePaths(bool clipboard){
  auto& view=filePanel(clipboard);std::vector<std::wstring> paths;
  for(size_t i=0;i<view.paths.size();++i)if(transferFileShown(clipboard,i))paths.push_back(view.paths[i]);return paths;
 }
 void selectTransferRow(bool clipboard,size_t index,bool toggle=false){
  auto& state=filePanel(clipboard);if(index>=state.paths.size())return;
  activeFileClipboard=clipboard;const auto& path=state.paths[index];
  if(GetKeyState(VK_SHIFT)<0)state.selection.selectRange(state.anchor,path,visibleFilePaths(clipboard),GetKeyState(VK_CONTROL)<0);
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
  transferCopyButton[clipboard]=any?rect(x+w-190,y,53,30):D2D1_RECT_F{};
  auto visible=visibleFilePaths(clipboard);const bool all=view.selection.all(visible);
  c.text(std::to_wstring(view.selection.size())+L" selected",rect(x+3,y,std::max(1.f,w-258),30),11,any?text():muted());
  if(!visible.empty())button(c,x+w-245,y,50,30,all?L"None":L"All",[this,clipboard]{auto paths=visibleFilePaths(clipboard);filePanel(clipboard).selection.toggleGroup(paths);activeFileClipboard=clipboard;},all);
  else hits.push_back({{0,0,-1,-1},[]{}});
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
  const bool clipboard=y>=fileSections[1].top;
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
 void transferFileRow(Canvas& c,float x,float& y,float w,size_t index,bool clipboard){
  auto& view=filePanel(clipboard);
  auto row=rect(x,y,w,34),check=rect(x,y,33,34),body=rect(x+34,y,w-172,34);
  fileRows.push_back({index,view.revision,row,check,clipboard});
  if(row.bottom>fileViewport.top&&row.top<fileViewport.bottom){
   const bool selected=fileMarquee&&fileMarquee->clipboard==clipboard&&fileMarquee->moved?(marqueeIncludes(row)||(fileMarquee->additive&&view.selection.contains(view.paths[index]))):view.selection.contains(view.paths[index]);
   c.fill(row,selected?rgb(di::mixColor(colors().card,colors().accent,.24)):hover(body)?hoverCard():card(),12);
   auto path=std::filesystem::path(view.paths[index]);auto name=path.filename().wstring();
   if(name.empty())name=path.wstring();
   const auto kind=clipboard?di::shelfKind(path,false):shelfEntries[index].kind;
   icon(c,kind==di::ShelfKind::Folders?22:kind==di::ShelfKind::Images?3:kind==di::ShelfKind::Audio?1:2,rect(x+32,y,25,34),ac());
   c.text(name,rect(x+61,y+1,std::max(1.f,w-224),19),12,text(),selected);
   auto parent=path.parent_path().wstring();c.text(parent,rect(x+61,y+18,std::max(1.f,w-224),14),9,muted());
   c.text(L"⠿",rect(x+w-158,y,18,34),14,muted(),false,true);
   if(selected)c.dot(x+16,y+17,9,ac());
   else c.outline(rect(x+7,y+8,18,18),hover(check)?ac():muted(),9,1.5f);
   if(selected){
    c.line(x+12,y+17,x+15,y+20,buttonInk(),1.8f);c.line(x+15,y+20,x+21,y+14,buttonInk(),1.8f);
   }
   auto current=[this,clipboard,index,revision=view.revision]{
    auto& state=filePanel(clipboard);return state.revision==revision&&index<state.paths.size();
   };
   auto open=[this,clipboard,index,current]{if(current())openTransferRow(clipboard,index);};
   auto click=[this,clipboard,index,current]{if(current())selectTransferRow(clipboard,index);};
   hits.push_back({check,[this,clipboard,index,current]{if(current())selectTransferRow(clipboard,index,true);}});
   hits.push_back({body,click,[this,clipboard,index,current]() -> std::optional<di::ClipItem>{
    if(!current())return {};
    auto& state=filePanel(clipboard);
    return di::ClipItem::fromFiles(state.selection.contains(state.paths[index])?checkedFilePaths(clipboard):std::vector<std::wstring>{state.paths[index]});
   }});
   button(c,x+w-133,y,56,34,L"Reveal",[this,clipboard,index,current]{if(current())revealTransferFile(filePanel(clipboard).paths[index]);});
   hits.back().pressBound=true;
   button(c,x+w-72,y,72,34,clipboard?L"Copy":L"Open",open);
   hits.back().pressBound=true;
  }
  y+=39;
 }
 void shelfPanel(Canvas& c,float x,float& y,float w){
  c.text(std::to_wstring(shelfEntries.size())+L" / 64 items",rect(x+3,y,w-105,28),11,muted());
  button(c,x+w-102,y,102,28,L"Clear shelf",[this]{if(pendingTransfer&&!pendingClipboard)cancelPendingTransfer();if(!shelfEntries.empty()){shelfUndo=std::move(shelfEntries);shelfEntries.clear();refreshShelfFiles();}transferStatus.clear();});y+=32;
  transferNotice(c,x,y,w);
  if(shelfEntries.empty()){c.text(L"Drop files or folders to keep them here for this session.",rect(x,y,w,30),12,muted());y+=34;return;}
  fileSections[0].listTop=y;
  static constexpr const wchar_t* labels[]={L"Folders",L"Images",L"Video",L"Audio",L"Documents",L"Other"};
  bool found=false;
  for(int k=0;k<6;++k){std::vector<size_t> indices;std::vector<std::wstring> paths;
   for(size_t i=0;i<shelfEntries.size();++i)if(static_cast<int>(shelfEntries[i].kind)==k&&transferFileShown(false,i)){indices.push_back(i);paths.push_back(shelfEntries[i].path);}
   if(indices.empty())continue;found=true;
   const bool folded=shelfCollapsed[k]&&shelfFiles.search.empty(),all=shelfFiles.selection.all(paths);
   const auto header=rect(x,y,w-86,30);buttonSurface(c,header);
   c.text(std::wstring(folded?L"›  ":L"⌄  ")+labels[k]+L"  ·  "+std::to_wstring(indices.size()),rect(x+9,y,w-102,30),12,ac(),true);
   hits.push_back({header,[this,k]{shelfCollapsed[k]=!shelfCollapsed[k];dirty=true;}});
   button(c,x+w-80,y,80,30,all?L"Deselect":L"Select",[this,paths]{shelfFiles.selection.toggleGroup(paths);activeFileClipboard=false;},all);y+=34;
   if(!folded)for(size_t i:indices)transferFileRow(c,x,y,w,i,false);
  }
  if(!found){c.text(L"No matching files",rect(x,y,w,34),13,muted());y+=38;}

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
  if(thumbEpoch!=clipEpoch||!clipHistory.richEnabled()){clipThumbs.clear();thumbEpoch=clipEpoch;}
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
    auto payload=[this,i,epoch=clipEpoch,revision=clipboardFiles.revision]() -> std::optional<di::ClipItem>{
     if(epoch!=clipEpoch||revision!=clipboardFiles.revision||i>=clipHistory.items().size())return {};
     return clipHistory.items()[i];
    };
     clipCard(c,x,y,w,i,item,payload);
   }
  }
  bool files=false;fileSections[1].listTop=y;
  for(size_t i=0;i<clipboardFiles.paths.size();++i)if(transferFileShown(true,i)){
   if(!files){section(c,x,y,w,L"Files");found=files=true;}
   transferFileRow(c,x,y,w,i,true);
  }
  if(!found){c.text(L"No matching Clipboard items",rect(x,y,w,34),13,muted());y+=38;}
 }
 void combinedShelf(Canvas& c,float x,float& y,float w){
  for(bool clipboard:{false,true}){
   auto& bounds=fileSections[clipboard];
   bounds={y,y,y,filePanel(clipboard).revision};
   const auto first=hits.size();
   section(c,x,y,w,clipboard?L"Clipboard":L"Shelf");
   if(!clipboard||clipHistory.enabled())transferToolbar(c,x,y,w,clipboard);
   if(clipboard)clipboardPanel(c,x,y,w);
   else{
    auto box=rect(x,y,w,43);c.fill(box,card(),16);c.outline(box,rgb(accent,.35f),16,1);
    icon(c,22,rect(x+8,y,38,43),ac());c.text(L"Drop files or folders here",rect(x+50,y+2,w-58,21),12,text(),true);
    c.text(L"Select items or drag a group out together",rect(x+50,y+22,w-58,18),10,muted());y+=49;
    shelfPanel(c,x,y,w);
   }
   bounds.bottom=y;
   if(bounds.listTop==bounds.top)bounds.listTop=y;
   for(size_t i=first;i<hits.size();++i){hits[i].clipboard=clipboard;hits[i].pressBound=true;}
   if(!clipboard){y+=5;c.line(x,y,x+w,y,rgb(accent,.30f));y+=8;}
  }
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
    shelfEntries.push_back({p,kind});shelfCollapsed[static_cast<size_t>(kind)]=false;
   }
   dropped.push_back(std::move(p));
  }
  refreshShelfFiles();shelfFiles.filter=-1;shelfFiles.search.clear();shelfFiles.anchor.clear();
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
