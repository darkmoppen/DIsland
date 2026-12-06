 bool quickOpen=false,quickFromIdle=false,paletteFullscreenOverride=false;
 HWND palettePreviousWindow=nullptr;
 int paletteChoice=0,registeredPalette=-1;
 std::wstring paletteShortcutStatus;
 int focusIndex=-1,quickIndex=0;
 size_t navHitCount=0;
 std::vector<Hit> oldNavHits;
 std::function<void()> pendingNav;
 std::optional<int> pendingKeyboardPage;
 std::wstring quickQuery;
 struct ShellAction{std::wstring title;std::function<void()> run;std::wstring pin;bool pinned=false;};
 const wchar_t* paletteShortcutLabel(int which)const{
  static constexpr const wchar_t* labels[]={L"Ctrl+Alt+K",L"Ctrl+Shift+Space",L"Alt+Shift+K",L"Off"};
  return labels[std::clamp(which,0,3)];
 }
 void registerPaletteShortcut(int which,bool save){
  if(which==registeredPalette){paletteShortcutStatus.clear();return;}
  auto key=di::paletteShortcut(which);
  const UINT mods=MOD_NOREPEAT|(key.ctrl?MOD_CONTROL:0u)|(key.alt?MOD_ALT:0u)|(key.shift?MOD_SHIFT:0u);
  if(key.key&&!RegisterHotKey(hwnd,10+which,mods,key.key)){
   paletteShortcutStatus=L"Shortcut already in use or unavailable. Ctrl+K still works inside DIsland.";return;
  }
  if(save&&!cfg.put(L"paletteShortcut",which)){
   if(key.key)UnregisterHotKey(hwnd,10+which);
   paletteShortcutStatus=L"Could not save the shortcut. Your previous shortcut was kept.";return;
  }
  if(registeredPalette>=0)UnregisterHotKey(hwnd,10+registeredPalette);
  registeredPalette=key.key?which:-1;paletteChoice=which;paletteShortcutStatus.clear();
 }
 void choosePaletteShortcut(){
  HMENU menu=CreatePopupMenu();if(!menu)return;
  for(int i=0;i<4;++i)AppendMenuW(menu,MF_STRING|(i==paletteChoice?MF_CHECKED:0),i+1,paletteShortcutLabel(i));
  int choice=capturePopup(menu)-1;if(choice>=0)registerPaletteShortcut(choice,true);
 }

 std::vector<ShellAction> matchingActions(){
  std::vector<ShellAction> result;
  auto add=[&](std::wstring title,std::function<void()> run,bool suggested=false,std::wstring pin={},bool isPinned=false){
   if((quickQuery.empty()&&suggested)||di::actionMatches(title,quickQuery))result.push_back({std::move(title),std::move(run),std::move(pin),isPinned});
  };
   loadLauncherPins();
   for(auto& a:di::launcher::actions){
    std::wstring id=a.id;
    auto isPinned=di::launcher::pinned(launcherPins,id);
    add(id==L"focus"?L"Start or pause focus timer":a.label,[this,id]{runLauncherPin(id);},isPinned,id,isPinned);
   }
  add(L"Open countdown timer",[this]{timerMode=1;navigate(7);},true);
  add(L"Open stopwatch",[this]{timerMode=2;navigate(7);});
  add(L"Open File Explorer",[this]{ShellExecuteW(hwnd,L"open",L"explorer.exe",nullptr,nullptr,SW_SHOWNORMAL);},true);
  add(L"Open Calculator",[this]{ShellExecuteW(hwnd,L"open",L"calc.exe",nullptr,nullptr,SW_SHOWNORMAL);},true);
  add(L"Choose audio output",[this]{ShellExecuteW(hwnd,L"open",L"ms-settings:sound",nullptr,nullptr,SW_SHOWNORMAL);});
  add(L"Pin an application to the launcher…",[this]{pinLauncherApp();},true);
   for(auto& id:launcherPins)if(!di::launcher::appPath(id).empty())
    add(L"Launch "+launcherLabel(id),[this,id]{runLauncherPin(id);},true,id,true);
  for(int id:navOrder)add(L"Open panel: "+std::wstring(tabs[id]),[this,id]{navigate(id);});
  for(const auto& snippet:snippets)add(L"Copy snippet: "+snippet.name,[this,snippet]{copySnippet(snippet);});
  add(L"Manage saved snippets",[this]{navigate(13);});
  if(!quickQuery.empty()){
   int found=0;
   for(auto& path:shelfFiles.paths)if(di::searchTermsMatch(L"Shelf "+path,quickQuery)){
    auto file=std::filesystem::path(path).filename().wstring();if(file.empty())file=path;
    result.push_back({L"Shelf: "+file,[this,file]{
     navigate(12);
     if(shelfFiles.filter>=0){shelfFiles.filter=-1;fileFilterChanged(false);}
     setFileSearch(false,file);
    }});
    if(++found>=12)break;
   }
  }
  return result;
 }
 void startQuickActions(bool global=false){
  if(draggingTransfer||(hidden&&!global))return;
  const auto prior=global?GetForegroundWindow():nullptr;
  paletteFullscreenOverride=global&&(hidden||(autoHide&&fullscreen()));
  if(global)hidden=false;
  cancelPendingTransfer();cancelFileMarquee();
  const bool fromIdle=!expanded;
  if(fromIdle)navigate(9);
  else if(hwnd){ShowWindow(hwnd,SW_SHOWNOACTIVATE);SetForegroundWindow(hwnd);}
  editingTransferSearch.reset();quickFromIdle=fromIdle;palettePreviousWindow=prior;
   endEdit(true);quickOpen=true;if(page==0&&(dashboardPower||dashboardFace==2))geometry();quickQuery.clear();quickIndex=0;focusIndex=-1;pendingKeyboardPage.reset();launcherStatus.clear();sceneReady=false;dirty=true;
 }
 void finishQuickActions(std::function<void()> run={}){
  const bool fromIdle=quickFromIdle;quickFromIdle=false;
  const auto previous=palettePreviousWindow;palettePreviousWindow=nullptr;paletteFullscreenOverride=false;
   quickOpen=false;if(!fromIdle&&page==0&&(dashboardPower||dashboardFace==2))geometry();quickQuery.clear();quickIndex=0;sceneReady=false;dirty=true;
  if(fromIdle)collapse();
  if(run)run();
  else if(fromIdle&&previous&&previous!=hwnd&&IsWindow(previous)&&GetForegroundWindow()==hwnd)SetForegroundWindow(previous);
 }
 void actionKey(WPARAM key){
  if(key==VK_ESCAPE){finishQuickActions();return;}
  auto items=matchingActions();if(items.empty())return;
  int last=static_cast<int>(items.size())-1;
  if(key==VK_RETURN){finishQuickActions(items[std::clamp(quickIndex,0,last)].run);return;}
  if(key==VK_UP||key==VK_DOWN||key==VK_TAB)quickIndex=std::clamp(quickIndex+(key==VK_UP||(key==VK_TAB&&GetKeyState(VK_SHIFT)<0)?-1:1),0,last);
 }
 void actionChar(WPARAM key){
  if(key==8&&!quickQuery.empty())quickQuery.pop_back();
  else if(key>=32&&key!=127&&quickQuery.size()<100)quickQuery+=static_cast<wchar_t>(key);
  else return;
  quickIndex=0;dirty=true;
 }
 void drawQuickActions(Canvas&c,float w,float h){
  hits.clear();sliders.clear();navHitCount=0;
  auto bgBox=rect(8,8,w-16,h-16);c.fill(bgBox,light()?rgb(0xF0F3F6):rgb(0x1B202B),20);
  c.text(L"Quick Actions",rect(24,14,w-100,26),17,text(),true);
  button(c,w-53,13,31,26,L"×",[this]{finishQuickActions();});
  auto field=rect(23,46,w-46,34);c.fill(field,card(),10);c.outline(field,ac(),10,1);
  c.text(quickQuery.empty()?L"Search panels, timers, apps, or Shelf files…":quickQuery+L" │",rect(34,46,w-68,34),13,quickQuery.empty()?muted():text());
  auto items=matchingActions();
  int rows=std::max(1,static_cast<int>((h-110)/35));
  int offset=std::max(0,quickIndex-rows+1);
  if(items.empty())c.text(L"No matching actions",rect(26,85,w-52,34),13,muted());
  for(int i=offset;i<offset+rows&&i<static_cast<int>(items.size());++i){
   auto r=rect(23,86+(i-offset)*35.f,w-46,31);bool focused=i==quickIndex;
   const bool pinnable=!items[i].pin.empty();
   c.fill(r,focused?ac():card(),9);c.text(items[i].title,rect(r.left+10,r.top,r.right-r.left-20-(pinnable?34.f:0.f),31),13,focused?buttonInk():text(),focused);
   hits.push_back({r,[this,f=items[i].run]{finishQuickActions(f);}});
   if(pinnable){
    auto pin=rect(r.right-36,r.top+4,30,23);
    if(hover(pin))c.fill(pin,focused?rgb(0xFFFFFF,.18f):hoverCard(),7);
    c.text(items[i].pinned?L"\uE77A":L"\uE718",pin,13,focused?buttonInk():ac(),false,true,L"Segoe MDL2 Assets");
    hits.push_back({pin,[this,id=items[i].pin]{toggleLauncherPin(id);}});
   }
  }
  c.text(launcherStatus.empty()?L"↑ ↓ Select   ·   Enter Run   ·   Esc Close":launcherStatus,rect(24,h-27,w-48,17),10,launcherStatus.empty()?muted():ac());
 }
 bool validFocusRect(const D2D1_RECT_F& r){return r.right>r.left&&r.bottom>r.top;}
 void focusRing(Canvas& c,D2D1_RECT_F r){
  if(r.right-r.left<6||r.bottom-r.top<6)return;
  const auto inset=D2D1_RECT_F{r.left+2,r.top+2,r.right-2,r.bottom-2};
  c.outline(inset,rgb(0x111111),8,3.5f);
  c.outline(inset,rgb(0xffffff),8,1.4f);
 }
 const D2D1_RECT_F* keyboardFocusBounds(){
  if(focusIndex>=0&&static_cast<size_t>(focusIndex)<hits.size())return &hits[focusIndex].r;
  if(focusIndex<-1&&static_cast<size_t>(-focusIndex-2)<sliders.size())return &sliders[-focusIndex-2].r;
  return nullptr;
 }
 bool adjustFocusedSlider(int direction){
  if(focusIndex>=-1)return false;
  const auto index=static_cast<size_t>(-focusIndex-2);
  if(index>=sliders.size()||!sliders[index].wheel||!validFocusRect(sliders[index].r))return false;
  auto action=sliders[index].wheel;action(direction);dirty=true;return true;
 }
 void focusStep(int step){
  const int buttons=static_cast<int>(hits.size()),n=buttons+static_cast<int>(sliders.size());
  if(!n)return;
  int index=focusIndex<-1?buttons-focusIndex-2:focusIndex;
  if(index<0||index>=n)index=step<0?0:-1;
  focusIndex=-1;
  for(int i=0;i<n;++i){
   index=(index+step+n)%n;
   if(index<buttons){
    if(validFocusRect(hits[index].r)){focusIndex=index;break;}
   }else if(sliders[index-buttons].wheel&&validFocusRect(sliders[index-buttons].r)){
    focusIndex=-(index-buttons)-2;break;
   }
  }
  dirty=true;
 }
 void drawKeyboardFocus(Canvas& c){
   if(auto r=keyboardFocusBounds())focusRing(c,*r);
 }
  #include "launcher_tiles.inl"
 void savedSnippets(Canvas& c,float x,float& y,float w){
  if(!snippetsLoaded)loadSnippets();
  section(c,x,y,w,L"Saved snippets");
  const float newW=std::min(118.f,w*.42f);
  button(c,x,y,newW,30,L"+ New snippet",[this]{beginSnippet();});
  if(snippetUndoAvailable)button(c,x+newW+6,y,std::min(100.f,w-newW-6),30,L"Undo remove",[this]{undoSnippet();});
  y+=36;
  if(snippetEditing){
   field(c,x,y,w,L"snippetName",L"Name",snippetDraft.name,[this](std::wstring value){snippetDraft.name=std::move(value);});
   field(c,x,y,w,L"snippetText",L"Text",snippetDraft.text,[this](std::wstring value){snippetDraft.text=std::move(value);});
   const float half=(w-8)/2;
   button(c,x,y,half,30,L"Save snippet",[this]{saveSnippetDraft();},true);
   button(c,x+half+8,y,std::max(0.f,half),30,L"Cancel",[this]{endEdit(false);snippetEditing=false;snippetDraft={};snippetStatus.clear();dirty=true;});
   y+=38;
  }
  if(snippets.empty()&&!snippetEditing){
   c.text(L"No saved snippets yet. Add one here, then run it from Quick Actions.",rect(x+2,y,w-4,28),12,muted(),false,true);y+=32;
  }
  for(size_t i=0;i<snippets.size();++i){
   auto row=rect(x,y,w,44);c.fill(row,card(),10);
   const float copyW=std::min(58.f,w*.23f),removeW=std::min(68.f,w*.26f);
   const float textW=std::max(20.f,w-copyW-removeW-24.f);
   c.text(snippets[i].name,rect(x+10,y+4,textW,20),13,text(),true);
   auto preview=snippets[i].text;
   for(auto& ch:preview)if(ch==L'\n'||ch==L'\r'||ch==L'\t')ch=L' ';
   if(preview.size()>48)preview=preview.substr(0,47)+L"…";
   c.text(preview,rect(x+10,y+23,textW,17),11,muted());
   hits.push_back({rect(x,y,std::max(0.f,w-copyW-removeW-16),44),[this,snippet=snippets[i]]{copySnippet(snippet);}});
   button(c,x+w-copyW-removeW-12,y+7,copyW,30,L"Copy",[this,snippet=snippets[i]]{copySnippet(snippet);});
   button(c,x+w-removeW,y+7,removeW,30,L"Remove",[this,i]{removeSnippet(i);});
   y+=48;
  }
  if(!snippetStatus.empty()){c.text(snippetStatus,rect(x+2,y,w-4,22),11,ac(),false,true);y+=26;}
  c.text(L"Saved privately in %LOCALAPPDATA%\\DIsland\\snippets.txt.",rect(x+2,y,w-4,20),10,muted(),false,true);y+=24;
 }
 std::vector<int> configuredFavorites(){
  std::vector<int> list;
  for(int i=0;i<5;++i){auto key=L"favorite"+std::to_wstring(i);list.push_back(cfg.num(key.c_str(),di::visiblePanelOrder[i],0,14));}
  return di::panelFavorites(list);
 }
 void favoriteSettings(Canvas&c,float x,float&y,float w){
  section(c,x,y,w,L"Navigation");
  toggle(c,x,y,w,L"Open Today when music is idle",cfg.num(L"startToday",0,0,1)!=0,[this]{cfg.put(L"startToday",1-cfg.num(L"startToday",0,0,1));});
  for(int slot=0;slot<5;++slot)setting(c,x,y,w,L"Favorite "+std::to_wstring(slot+1),tabs[navOrder[slot]],[this,slot]{chooseFavorite(slot);});
 }
 void chooseFavorite(int slot){
  HMENU menu=CreatePopupMenu();if(!menu)return;
  for(int id:di::visiblePanelOrder)AppendMenuW(menu,MF_STRING|(id==navOrder[slot]?MF_CHECKED:0),id+1,tabs[id]);
  int choice=capturePopup(menu)-1;if(choice<0)return;
  auto it=std::find(navOrder.begin(),navOrder.end(),choice);
  if(it==navOrder.end())return;
  std::iter_swap(navOrder.begin()+slot,it);
  for(int i=0;i<5;++i){auto key=L"favorite"+std::to_wstring(i);cfg.put(key.c_str(),navOrder[i]);}
  navOrder=configuredFavorites();
  navBank=static_cast<int>(std::find(navOrder.begin(),navOrder.end(),page)-navOrder.begin())/5;
 }
 void appearancePreview(Canvas& c,float x,float& y,float w){
  section(c,x,y,w,L"Appearance preview");
  auto sample=rect(x,y,w,47);c.fill(sample,bg(),static_cast<float>(radius));c.outline(sample,rgb(accent,.32f),static_cast<float>(radius),1);
  c.text(L"Now playing",rect(x+13,y,w-160,47),14,text(),true);
   c.fill(rect(x+w-117,y+9,106,29),card(),10);
   c.dot(x+w-101,y+23.5f,5,ac());
   c.text(L"Card sample",rect(x+w-92,y+9,73,29),11,text(),true,true);y+=53;
   section(c,x,y,w,L"Panel material");
   const float side=w/static_cast<float>(std::size(di::materialChoices));
   const auto seed=colorSource==1?wallpaperSeed:colorSource==2?artworkSeed:std::optional<unsigned>{};
   for(int i=0;i<static_cast<int>(std::size(di::materialChoices));++i){
    const auto [id,label]=di::materialChoices[i];
    auto sw=rect(x+i*side,y,side-4,44);
    const auto p=di::appearancePalette(id,seed?di::mixColor(*seed,0xffffff,.35):manualAccent,wallpaperSeed,colorSource==3);
    if(id==di::LightMaterial){
    c.fill(sw,rgb(0x8794AE),9);
    c.fill(rect(sw.left+(side-4)/2,sw.top,(side-4)/2,44),rgb(0x252943),9);
    }else if(id==di::GlassMaterial)c.glass(glassPath,sw,9,8.f);
    c.fill(sw,rgb(p.panel,static_cast<float>(di::appearanceSurfaceAlpha(id,opacity,true))),9);
   c.dot((sw.left+sw.right)/2,y+11,3.5f,rgb(p.accent));
    c.text(label,rect(sw.left+1,y+16,side-6,22),10,rgb(p.text),true,true);
    if(material==id||hover(sw))c.outline(sw,rgb(p.accent),9,1.6f);
    hits.push_back({sw,[this,id]{selectMaterial(id);}});
  }
   y+=51;
  }
 void appearancePresets(Canvas&c,float x,float&y,float w){
  section(c,x,y,w,L"Style presets");
  struct Preset {const wchar_t* name;int surface,shade,corner,alpha;};
  constexpr Preset styles[]={{L"Studio",di::DarkMaterial,0xB9E5CC,22,98},{L"Soft",di::DarkMaterial,0xCBBFFC,30,94},{L"High contrast",di::DarkMaterial,0xF0D983,12,100}};
  for(int i=0;i<3;++i){auto p=styles[i];button(c,x+i*w/3,y,w/3-4,28,p.name,[this,p]{
   selectMaterial(p.surface);manualAccent=static_cast<unsigned>(p.shade);radius=p.corner;opacity=p.alpha;
   cfg.put(L"accent",p.shade);setColorSource(0);cfg.put(L"radius",radius);cfg.put(L"opacity",opacity);
  });}
  y+=35;
 }
