 std::array<std::wstring,di::launcher::slotCount> launcherPins{};
 bool launcherLoaded=false;
 std::wstring launcherStatus;
 std::map<std::wstring,ComPtr<ID2D1Bitmap>> shellIcons;
 std::map<std::wstring,std::wstring> shellLabels;
 void loadLauncherPins(){
  if(launcherLoaded)return;
  for(int i=0;i<di::launcher::slotCount;++i){
   auto suffix=std::to_wstring(i);
   launcherPins[i]=di::launcher::resolve(i,cfg.get((L"launcherPin"+suffix).c_str()),
      i<3?cfg.get((L"appPin"+suffix).c_str()):L"");
  }
  launcherLoaded=true;
 }
 std::wstring launcherKey(int slot){return L"launcherPin"+std::to_wstring(slot);}
 int launcherSlot(const std::wstring& id){
  loadLauncherPins();
  for(int i=0;i<di::launcher::slotCount;++i)if(launcherPins[i]==id)return i;
  return -1;
 }
 bool saveLauncherPin(int slot,std::wstring id){
  if(slot<0||slot>=di::launcher::slotCount)return false;
  if(!cfg.put(launcherKey(slot).c_str(),id)){
   launcherStatus=L"Could not save this pin.";
   return false;
  }
  launcherPins[slot]=std::move(id);launcherStatus.clear();dirty=true;
  return true;
 }
 bool pinLauncher(const std::wstring& id){
  loadLauncherPins();
  if(!di::launcher::known(id))return false;
  if(launcherSlot(id)>=0){launcherStatus=L"This action is already pinned.";return true;}
  const int slot=di::launcher::firstEmpty(launcherPins);
  if(slot<0){launcherStatus=L"All six launcher slots are full. Unpin one first.";return false;}
  return saveLauncherPin(slot,id);
 }
 bool unpinLauncher(const std::wstring& id){
  const int slot=launcherSlot(id);
  return slot>=0&&saveLauncherPin(slot,L"none");
 }
 void toggleLauncherPin(const std::wstring& id){
  loadLauncherPins();
  if(launcherSlot(id)>=0){
   if(unpinLauncher(id))launcherStatus=L"Unpinned "+launcherLabel(id)+L".";
  }else if(pinLauncher(id))launcherStatus=L"Pinned "+launcherLabel(id)+L".";
 }
 std::wstring launcherLabel(const std::wstring& id){
  if(auto a=di::launcher::lookup(id))return a->label;
  const auto target=di::launcher::appPath(id);
  const auto path=std::filesystem::path(target);
  if(target.starts_with(L"::")||target.starts_with(L"shell:")){
   if(auto found=shellLabels.find(target);found!=shellLabels.end())return found->second;
   ComPtr<IShellItem> item;PWSTR name=nullptr;
   if(SUCCEEDED(SHCreateItemFromParsingName(target.c_str(),nullptr,IID_PPV_ARGS(&item)))&&
     SUCCEEDED(item->GetDisplayName(SIGDN_NORMALDISPLAY,&name))){
    std::wstring label(name);CoTaskMemFree(name);
    shellLabels.emplace(target,label);return label;
   }
   return L"Application";
  }
  auto name=path.stem().wstring();
  if(name.empty())name=path.filename().wstring();
  return name.empty()?L"Add pin":name;
 }
 const wchar_t* launcherGlyph(const std::wstring& id){
  if(auto action=di::launcher::lookup(id))return action->glyph;
  return id==L"none"?L"\uE710":L"\uECAA";
 }
 std::wstring launcherIconPath(const std::wstring& id){
  if(id==L"calculator"){
   wchar_t directory[MAX_PATH]{};
   const auto n=GetSystemDirectoryW(directory,static_cast<UINT>(std::size(directory)));
   if(n&&n<std::size(directory))return std::wstring(directory)+L"\\calc.exe";
  }
  if(id==L"explorer"){
   wchar_t directory[MAX_PATH]{};
   const auto size=GetWindowsDirectoryW(directory,static_cast<UINT>(std::size(directory)));
   if(size&&size<std::size(directory))return std::wstring(directory)+L"\\explorer.exe";
  }
  return di::launcher::appPath(id);
 }
 void runLauncherPin(const std::wstring& id){
  launcherStatus.clear();
  if(id==L"sleep"){navigate(14);}
  else if(id==L"lock"){if(!controls::powerAction(0)){navigate(14);powerStatus=L"Windows could not lock the session.";}}
  else if(id==L"focus"){timerMode=0;navigate(7);toggleFocus();}
  else{
   const auto target=id==L"screenshot"?std::wstring(L"ms-screenclip:"):launcherIconPath(id);
   if(target.empty())return;
   if(id==L"screenshot")collapse();
   if(!launchShellApp(target)){
    navigate(13);launcherStatus=L"Windows could not open "+launcherLabel(id)+L".";
   }
  }
  dirty=true;
 }
 std::wstring pickLauncherApp(){
  ComPtr<IFileOpenDialog> dialog;
  if(FAILED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&dialog))))return {};
  DWORD options{};dialog->GetOptions(&options);
  dialog->SetOptions(options|FOS_FORCEFILESYSTEM|FOS_FILEMUSTEXIST|FOS_NODEREFERENCELINKS);
  COMDLG_FILTERSPEC filter{L"Applications and shortcuts",L"*.exe;*.lnk;*.appref-ms"};
  dialog->SetFileTypes(1,&filter);dialog->SetTitle(L"Pin an application or shortcut");
  dialogOpen=true;auto result=dialog->Show(hwnd);dialogOpen=false;SetForegroundWindow(hwnd);
  ComPtr<IShellItem> item;PWSTR name=nullptr;
  if(FAILED(result)||FAILED(dialog->GetResult(&item))||FAILED(item->GetDisplayName(SIGDN_FILESYSPATH,&name)))return {};
  std::wstring path(name);CoTaskMemFree(name);return path;
 }
 void pinLauncherApp(){
  auto path=pickLauncherApp();
  if(path.empty())return;
  auto id=di::launcher::appValue(path);
  if(pinLauncher(id))launcherStatus=L"Pinned "+launcherLabel(id)+L".";
 }
 void editLauncherPin(int slot){
  loadLauncherPins();
  HMENU menu=CreatePopupMenu();if(!menu)return;
  int n=0;
  for(auto& a:di::launcher::actions)AppendMenuW(menu,MF_STRING|(launcherPins[slot]==a.id?MF_CHECKED:0),++n,a.label);
  AppendMenuW(menu,MF_SEPARATOR,0,nullptr);AppendMenuW(menu,MF_STRING,n+1,L"Choose application…");
  if(launcherPins[slot]!=L"none")AppendMenuW(menu,MF_STRING,n+2,L"Remove pin");
  int pick=capturePopup(menu);if(pick<=0)return;
  std::wstring next=L"none";
  if(pick<=n)next=di::launcher::actions[pick-1].id;
  else if(pick==n+1){auto path=pickLauncherApp();if(path.empty())return;next=di::launcher::appValue(path);}
  if(next==launcherPins[slot])return;
  if(next!=L"none"){
   const int other=launcherSlot(next);
   if(other>=0&&other!=slot&&!saveLauncherPin(other,launcherPins[slot]))return;
  }
  if(saveLauncherPin(slot,std::move(next)))launcherStatus.clear();
 }
 bool launchShellApp(const std::wstring& path){
  if(path.empty())return false;
  SHELLEXECUTEINFOW execute{sizeof execute};execute.hwnd=hwnd;execute.nShow=SW_SHOWNORMAL;
  execute.fMask=SEE_MASK_FLAG_NO_UI;
  PIDLIST_ABSOLUTE id=nullptr;
  if((path.starts_with(L"::")||path.starts_with(L"shell:"))&&
     SUCCEEDED(SHParseDisplayName(path.c_str(),nullptr,&id,0,nullptr))){
   execute.fMask|=SEE_MASK_IDLIST;execute.lpIDList=id;
  }else execute.lpFile=path.c_str();
  const bool opened=ShellExecuteExW(&execute)!=FALSE;
  CoTaskMemFree(id);return opened;
 }
 ComPtr<ID2D1Bitmap> bitmapFromIcon(Canvas& c,HICON icon){
  ComPtr<ID2D1Bitmap> bitmap;
  ComPtr<IWICBitmap> source;ComPtr<IWICFormatConverter> converted;
  if(SUCCEEDED(gfx.wic->CreateBitmapFromHICON(icon,&source))&&SUCCEEDED(gfx.wic->CreateFormatConverter(&converted))&&
     SUCCEEDED(converted->Initialize(source.Get(),GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)))
   static_cast<ID2D1RenderTarget*>(c.d.Get())->CreateBitmapFromWicBitmap(converted.Get(),nullptr,&bitmap);
  return bitmap;
 }
 ComPtr<ID2D1Bitmap> bitmapFromShellItem(Canvas& c,const std::wstring& path){
  ComPtr<ID2D1Bitmap> bitmap;
  ComPtr<IShellItemImageFactory> factory;
  if(FAILED(SHCreateItemFromParsingName(path.c_str(),nullptr,IID_PPV_ARGS(&factory))))return bitmap;
  HBITMAP logo=nullptr;
  if(SUCCEEDED(factory->GetImage(SIZE{48,48},SIIGBF_ICONONLY,&logo))&&logo){
   ComPtr<IWICBitmap> source;
   ComPtr<IWICFormatConverter> converted;
   if(SUCCEEDED(gfx.wic->CreateBitmapFromHBITMAP(logo,nullptr,WICBitmapUsePremultipliedAlpha,&source))&&
      SUCCEEDED(gfx.wic->CreateFormatConverter(&converted))&&
      SUCCEEDED(converted->Initialize(source.Get(),GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)))
    static_cast<ID2D1RenderTarget*>(c.d.Get())->CreateBitmapFromWicBitmap(converted.Get(),nullptr,&bitmap);
   DeleteObject(logo);
  }
  return bitmap;
 }
 ID2D1Bitmap* shellAppIcon(Canvas& c,const std::wstring& path){
  if(path.empty())return nullptr;
  if(auto cached=shellIcons.find(path);cached!=shellIcons.end())return cached->second.Get();
  if(shellIcons.size()>=192)shellIcons.clear();
  const auto entry=shellIcons.try_emplace(path).first;
  SHFILEINFOW info{};
  constexpr UINT flags=SHGFI_ICON|SHGFI_LARGEICON;
  if(path.starts_with(L"::")||path.starts_with(L"shell:")){
   entry->second=bitmapFromShellItem(c,path);
   if(entry->second)return entry->second.Get();
   PIDLIST_ABSOLUTE id=nullptr;
   if(SUCCEEDED(SHParseDisplayName(path.c_str(),nullptr,&id,0,nullptr))&&id)
    SHGetFileInfoW(reinterpret_cast<LPCWSTR>(id),0,&info,sizeof info,flags|SHGFI_PIDL);
   CoTaskMemFree(id);
  }else SHGetFileInfoW(path.c_str(),0,&info,sizeof info,flags);
  if(info.hIcon){entry->second=bitmapFromIcon(c,info.hIcon);DestroyIcon(info.hIcon);}
  return entry->second.Get();
 }
 void pinnedApps(Canvas& c,float x,float& y,float w){
  loadLauncherPins();section(c,x,y,w,L"Pinned actions & apps");
  const int cols=w>=300?3:2;
  const float gap=6,tw=(w-gap*(cols-1))/cols;
  for(int i=0;i<di::launcher::slotCount;++i){
   auto id=launcherPins[i];
   auto tile=rect(x+(i%cols)*(tw+gap),y+(i/cols)*72,tw,66);
   bool empty=id==L"none";auto edit=rect(tile.right-25,tile.top+2,23,22);
   styledSurface(c,tile,hover(tile)?hoverCard():card(),12);
   auto symbol=rect(tile.left+(tw-28)/2,tile.top+8,28,28);
   if(!c.drawPicture(shellAppIcon(c,launcherIconPath(id)),symbol,0))
    c.text(launcherGlyph(id),symbol,22,empty?muted():ac(),false,true,L"Segoe MDL2 Assets");
   c.text(launcherLabel(id),rect(tile.left+4,tile.top+39,tw-8,22),12,empty?muted():text(),true,true);
   hits.push_back({tile,[this,i,id,empty]{if(empty)editLauncherPin(i);else runLauncherPin(id);}});
   if(!empty){
    if(hover(edit))c.fill(edit,bg(),7);
    c.text(L"\uE712",edit,14,muted(),false,true,L"Segoe MDL2 Assets");
    hits.push_back({edit,[this,i]{editLauncherPin(i);}});
   }
  }
  y+=((di::launcher::slotCount+cols-1)/cols)*72;
  if(!launcherStatus.empty()){c.text(launcherStatus,rect(x,y,w,24),11,ac());y+=26;}
 }
