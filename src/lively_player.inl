 struct LiveResult{std::wstring folder,argument;};
 std::future<LiveResult> liveSearch;
 std::wstring liveSource,liveKey,liveExecutable,unresolvedSource;
 bool liveKnown=false,liveRetry=false,liveCanceled=false;
 static std::wstring liveField(const std::filesystem::path& path,const wchar_t* key){
  try{
   std::error_code ec;const auto bytes=std::filesystem::file_size(path,ec);
   if(ec||!bytes||bytes>1024*1024)return {};
   std::ifstream f(path,std::ios::binary);std::string data(size_t(bytes),'\0');
   if(!f.read(data.data(),std::streamsize(data.size())))return {};
   auto value=utf8(data);if(!value.empty()&&value.front()==0xfeff)value.erase(0,1);
   const auto object=winrt::Windows::Data::Json::JsonObject::Parse(value);
   if(std::wstring_view(key)==L"AudioVolumeGlobal"){
    const auto level=object.GetNamedNumber(key,-1.);
    if(level>=0&&level<=100)return std::to_wstring(int(level));
    return {};
   }
   return std::wstring(object.GetNamedString(key,L""));
  }catch(...){return {};}
 }
 di::lively::Volume wallpaperVolume;
 double volumeReadAfter=0;
 std::wstring volumeMessage;
 void syncWallpaperVolume(){
  if(playerChoice!=2||lively.empty()||clockNow()<volumeReadAfter)return;
  volumeReadAfter=clockNow()+2;
  const auto local=std::filesystem::path(cfg.path).parent_path().parent_path();
  const auto store=local/L"Packages"/L"12030rocksdanister.LivelyWallpaper_97hta09mmv6hy"/L"LocalCache"/L"Local";
  const bool packaged=di::lower(lively).find(L"windowsapps")!=std::wstring::npos;
  for(const auto& base:{packaged?store:local,packaged?local:store}){
   const auto file=base/L"Lively Wallpaper"/L"Settings.json";
   const auto raw=liveField(file,L"AudioVolumeGlobal");
   if(raw.empty())continue;
   int level=-1;
   try{level=std::stoi(raw);}catch(...){continue;}
   if(level<0||level>100)continue;
   if(wallpaperVolume.observe(level)){
    volumeMessage.clear();dirty=true;
    if(settingsWindow)InvalidateRect(settingsWindow,nullptr,FALSE);
   }
   break;
  }
 }
 void toggleWallpaperMute(){
  if(lively.empty()){volumeMessage=L"Connect Lively first.";videoStatus=volumeMessage;dirty=true;return;}
  const bool sent=wallpaperVolume.toggle([this](const std::wstring& command){return launch(lively,command);});
  if(sent){
   volumeReadAfter=clockNow()+3;
   cfg.put(L"livelyMuted",wallpaperVolume.muted);
   cfg.put(L"livelyRestoreVolume",wallpaperVolume.audible);
   volumeMessage=wallpaperVolume.muted?L"Mute requested for all wallpapers":
    L"Wallpaper volume requested at "+std::to_wstring(wallpaperVolume.audible)+L"%";
  }else volumeMessage=L"Lively could not start. Check Wallpaper settings.";
  videoStatus=volumeMessage;dirty=true;
  if(settingsWindow)InvalidateRect(settingsWindow,nullptr,FALSE);
 }
 void wallpaperPlaybackControls(Canvas& c,float x,float& y,float w){
  const float cell=(w-12)/3;
  button(c,x,y,cell,32,cfg.num(L"videoPaused",0,0,1)?L"Resume":L"Pause",[this]{
   bool pause=cfg.num(L"videoPaused",0,0,1)==0;
   if(launch(lively,pause?L"app --play false":L"app --play true")){
    videoStatus=L"Playback request sent";cfg.put(L"videoPaused",pause);
   }else videoStatus=L"Lively unavailable";
  });
  button(c,x+cell+6,y,cell,32,wallpaperVolume.muted?L"Unmute":L"Mute",
   [this]{toggleWallpaperMute();},wallpaperVolume.muted);
  button(c,x+2*(cell+6),y,cell,32,L"Stop video",[this]{
   liveCanceled=true;
   if(launch(lively,L"closewp --monitor -1")){videoStatus=L"Stop requested";cfg.put(L"livelyActive",0);}
   else videoStatus=L"Lively unavailable";
  });
  y+=38;
 }
 static LiveResult findLiveProject(std::wstring source,std::wstring cached,std::wstring custom,std::filesystem::path local,bool storeBuild){
  namespace fs=std::filesystem;
  winrt::init_apartment(winrt::apartment_type::multi_threaded);
  struct Apartment{~Apartment(){winrt::uninit_apartment();}} apartment;
  const auto store=local/L"Packages"/L"12030rocksdanister.LivelyWallpaper_97hta09mmv6hy"/L"LocalCache"/L"Local";
  std::vector<fs::path> roots;
  if(!custom.empty())roots.emplace_back(custom);
  for(const auto& base:{storeBuild?store:local,storeBuild?local:store}){
   const auto app=base/L"Lively Wallpaper";
   auto saved=liveField(app/L"Settings.json",L"WallpaperDir");
   if(!saved.empty())roots.emplace_back(saved);
   roots.push_back(app/L"Library");
  }
  const auto project=di::lively::locate(source,cached,roots,liveField);
  if(project.empty())return {};
  return {project.wstring(),di::lively::commandPath(project,store,local)};
 }
 void requestVideo(const std::wstring& p,bool retry=false){
  wallEngine.cancel();dirty=true;
  if(liveSearch.valid()){videoStatus=L"Checking the Lively library…";return;}
  if(!choosePlayer(playerChoice)){videoStatus=L"Choose a player to apply this video";return;}
  if(playerChoice==1){startFrame(p);return;}
  liveSource=p;liveExecutable=lively;liveRetry=retry;liveCanceled=false;
  liveKey=di::lively::key(p);
  liveKnown=cfg.get(liveKey.c_str())==di::lively::identity(p);
  const auto cached=liveKnown?cfg.get((liveKey+L"_folder").c_str()):std::wstring{};
  const auto local=std::filesystem::path(cfg.path).parent_path().parent_path();
  const auto custom=cfg.get(L"livelyLibrary");
  videoStatus=L"Looking for "+std::filesystem::path(p).filename().wstring()+L" in Lively…";
  try{
   liveSearch=std::async(std::launch::async,findLiveProject,p,cached,custom,local,
    di::lower(lively).find(L"windowsapps")!=std::wstring::npos);
  }catch(...){videoStatus=L"Could not start the library check.";}
 }
 void pollVideo(){
  if(!liveSearch.valid()||liveSearch.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
  LiveResult result;dirty=true;
  try{result=liveSearch.get();}catch(...){videoStatus=L"Lively library check failed. Check the folder in Settings.";return;}
  if(playerChoice!=2||liveCanceled||liveExecutable!=lively)return;
  const auto action=di::lively::decide(!result.folder.empty(),liveKnown,liveRetry);
  if(action==di::lively::Action::Unresolved){
   unresolvedSource=liveSource;
   videoStatus=L"Already sent. Finish importing or choose the Lively library in Settings.";return;
  }
  const bool reuse=action==di::lively::Action::Reuse;
  const auto& arg=reuse?result.argument:liveSource;
  if(!launch(lively,L"setwp --file "+quote(arg))){videoStatus=L"Lively could not start. Check the executable in Settings.";return;}
  const bool saved=cfg.put(liveKey.c_str(),di::lively::identity(liveSource))&&cfg.put((liveKey+L"_folder").c_str(),result.folder);
  unresolvedSource.clear();cfg.put(L"livelyActive",1);
  if(cfg.num(L"videoPaused",0,0,1)&&launch(lively,L"app --play true"))cfg.put(L"videoPaused",0);
  videoStatus=!saved?L"Request sent. Could not save the project link.":reuse?
   L"Requested saved Lively project · "+std::filesystem::path(result.folder).filename().wstring():
   L"Sent once. Complete the import in Lively if prompted.";
 }
 std::mt19937 wallRandom{std::random_device{}()};
 int transition()const{return cfg.num(L"wallTransition",1,0,di::transitionCount-1);}
 bool transitionMenu=false;
 D2D1_RECT_F transitionAnchor{},transitionPopup{};
 void selectTransition(int id){
  transitionMenu=false;
  if(!cfg.put(L"wallTransition",id))status=L"Could not save transition";
  dirty=true;
 }
 void drawTransitions(Canvas& c,float w,float bottom,float head){
  float width=std::min(210.f,w-16),height=std::min(32.f*di::transitionCount,bottom-head-4);
  float left=std::clamp(transitionAnchor.left,8.f,w-width-8);
  float top=std::clamp(transitionAnchor.bottom+3,head,bottom-height);
  transitionPopup=rect(left,top,width,height);
  c.fill(transitionPopup,rgb(colors().panel),12);
  for(int i=0;i<di::transitionCount;++i){
   auto row=rect(left+3,top+i*height/di::transitionCount,width-6,height/di::transitionCount);
   if(i==transition())c.fill(row,ac(),10);
   c.text(di::transitionNames[i],row,13,i==transition()?buttonInk():text(),true,true);
  }
 }
 void apply(bool previewOnly=false){
  auto p=selected();
  if(previewOnly&&(p.empty()||di::video(p))){
   status=L"Select a still wallpaper to preview";dirty=true;return;
  }
  if(p.empty())return;
  if(di::video(p)){requestVideo(p);return;}
  bool live=!framePath.empty()||cfg.num(L"livelyActive",0,0,1);
  BOOL motion=TRUE;SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&motion,0);
  int effect=animations&&!musicPrefs.reducedMotion&&motion&&!live?transition():0;
  if(previewOnly&&!effect){status=L"Preview needs motion and a static desktop";dirty=true;return;}
  if(!previewOnly){
   liveCanceled=true;
   if(!framePath.empty())clearFrame();
   if(!lively.empty()&&cfg.num(L"livelyActive",0,0,1)){
    if(!launch(lively,L"closewp --monitor -1")){status=L"Could not stop Lively.";dirty=true;return;}
    cfg.put(L"livelyActive",0);
   }
  }
  wallpaper::Request q;
  q.owner=hwnd;q.path=p;q.mode=wallMode;q.preview=previewOnly;
  if(effect==5){effect=std::uniform_int_distribution<int>(1,di::transitionCount-2)(wallRandom);if(effect>=5)++effect;}
  q.effect=effect;
  q.ms=cfg.num(L"transitionMs",1200,100,5000);
  q.fps=wallpaper::rates[cfg.num(L"wallFPS",0,0,5)];
  q.origin=cfg.num(L"wallOrigin",0,0,4);
  q.x=cfg.num(L"wallX",50,0,100);q.y=cfg.num(L"wallY",50,0,100);
  if(q.origin==1)GetCursorPos(&q.point);
  if(q.origin==2){RECT r{};GetWindowRect(hwnd,&r);q.point={(r.left+r.right)/2,r.top};}
  if(q.origin==4){std::uniform_int_distribution<int> pos(0,100);q.x=pos(wallRandom);q.y=pos(wallRandom);}
  q.angle=cfg.num(L"wallAngle",30,0,360);q.soft=cfg.num(L"wallSoft",5,0,100);
  q.easing=cfg.num(L"wallEase",2,0,4);
  q.x1=cfg.num(L"wallX1",25,0,100);q.y1=cfg.num(L"wallY1",10,0,100);
  q.x2=cfg.num(L"wallX2",25,0,100);q.y2=cfg.num(L"wallY2",100,0,100);
  q.amplitude=cfg.num(L"wallAmplitude",8,0,50);q.frequency=cfg.num(L"wallFrequency",3,1,16);
  q.count=cfg.num(L"wallSliders",12,2,64);q.sync=cfg.num(L"wallSync",0,0,1)!=0;
  wallEngine.submit(std::move(q));dirty=true;
 }
