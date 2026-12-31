 using Component=di::components::Kind;
 int playerChoice=0; // 0 asks on first use, 1 Frame Rust, 2 Lively.
 bool setupBusy=false,frameMuted=true,framePaused=false;
 std::wstring frameExe,framePath;
 struct FrameProcess{
  HANDLE child{},job{},ready{};
  void stop(){
   if(job){CloseHandle(job);job=nullptr;}
   if(child){CloseHandle(child);child=nullptr;}
   if(ready){CloseHandle(ready);ready=nullptr;}
  }
  ~FrameProcess(){stop();}
 } frame;
 HWND setupOwner()const{return settingsWindow&&GetForegroundWindow()==settingsWindow?settingsWindow:hwnd;}
 void redrawComponents(){
  dirty=true;
  if(settingsWindow)InvalidateRect(settingsWindow,nullptr,FALSE);
 }
 void detectPlayers(){
  using namespace di::components;
  frameExe=detect(Kind::Frame,frameExe);
  lively=detect(Kind::Lively,lively);
 }
 bool provision(Component kind,std::wstring& exe,bool recording=false){
  using namespace di::components;
  if(setupBusy)return false;
  exe=detect(kind,exe);if(!exe.empty())return true;
  setupBusy=dialogOpen=true;
  const auto owner=setupOwner();
  bool installed=Setup{}.install(owner,kind,recording);
  if(installed){
   exe=detect(kind,L"");
   if(exe.empty()){
    di::notice(owner,L"Select the installed executable to finish connecting it.",L"DIsland",MB_OK);
    auto path=pick(owner);
    if(kind==Kind::Frame)exe=workerPath(path).wstring();
    else if(present(path)&&di::lower(std::filesystem::path(path).extension().wstring())==L".exe")exe=path;
   }
  }
  setupBusy=dialogOpen=false;redrawComponents();
  if(exe.empty())return false;
  cfg.put(kind==Kind::Frame?L"frameExe":kind==Kind::Lively?L"lively":L"recordingExe",exe);
  return true;
 }
 bool closeLivelyWallpaper(){
  if(!cfg.num(L"livelyActive",0,0,1))return true;
  if(!lively.empty()&&!launch(lively,L"closewp --monitor -1"))return false;
  cfg.put(L"livelyActive",0);cfg.put(L"videoPaused",0);return true;
 }
 void clearFrame(){
  frame.stop();framePaused=false;framePath.clear();cfg.put(L"frameActive",0);
 }
 bool choosePlayer(int player=0){
  if(setupBusy)return false;
  detectPlayers();
  if(!player){
   setupBusy=dialogOpen=true;
   di::Popup players{L"Video wallpaper",L"Choose a player. You can change it in Wallpaper settings.",
    {{IDCANCEL,L"Cancel"},{222,frameExe.empty()?L"Install Frame Rust":L"Use Frame Rust"},{223,lively.empty()?L"Install Lively":L"Use Lively"}}};
   int pickId=players.show(setupOwner());
   setupBusy=dialogOpen=false;
   if(pickId!=222&&pickId!=223)return false;
   player=int(pickId)-221;
  }
  if(!(player==1?provision(Component::Frame,frameExe):provision(Component::Lively,lively)))return false;
  if(player!=playerChoice){
   if(player==1&&cfg.num(L"livelyActive",0,0,1)){
    dialogOpen=true;
    const int result=di::notice(setupOwner(),L"Switching players will stop Lively wallpapers on all monitors. Continue?",L"DIsland",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION);
    dialogOpen=false;
    if(result!=IDYES)return false;
    if(!closeLivelyWallpaper()){videoStatus=L"Could not stop Lively";return false;}
   }
   liveCanceled=true;
   if(player==2)clearFrame();
   playerChoice=player;cfg.put(L"videoPlayer",player);unresolvedSource.clear();
   videoStatus=player==1?L"Frame Rust ready · Apply a video":L"Lively ready · Apply a video";
  }
  redrawComponents();return true;
 }
 void startFrame(std::wstring path){
  namespace fs=std::filesystem;
  redrawComponents();
  if(path.find(L'"')!=path.npos||!di::video(path)||!di::components::present(path)){videoStatus=L"Video no longer available";return;}
  if(cfg.num(L"livelyActive",0,0,1)){videoStatus=L"Stop Lively before starting Frame Rust";return;}
  const auto dir=fs::path(frameExe).parent_path();
  const auto signal=L"Local\\DIsland-Frame-"+release_update::ticket();
  const wchar_t* fit[]={L"center",L"fill",L"stretch",L"fit",L"fill",L"fill"};
  auto command=quote(frameExe)+L" run-video "+quote(path)+L" --no-tray --scale "+
    fit[std::clamp(wallMode,0,5)]+(wallMode==5?L" --span":L"")+L" --mpv-dll "+quote((dir/L"libmpv-2.dll").wstring())+
    L" --ready-event "+quote(signal)+(frameMuted?L" --mute":L" --unmute")+L" --volume "+std::to_wstring(cfg.num(L"frameVolume",50,1,100));
  FrameProcess next;
  next.ready=CreateEventW(nullptr,TRUE,FALSE,signal.c_str());
  next.job=CreateJobObjectW(nullptr,nullptr);
  JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
  limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
  STARTUPINFOW si{sizeof si};PROCESS_INFORMATION pi{};
  if(!next.ready||!next.job||!SetInformationJobObject(next.job,JobObjectExtendedLimitInformation,&limits,sizeof limits)||
     !CreateProcessW(frameExe.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW|CREATE_SUSPENDED,nullptr,dir.c_str(),&si,&pi)){
   videoStatus=L"Cannot start Frame Rust. Check Wallpaper settings.";return;
  }
  next.child=pi.hProcess;
  const bool started=AssignProcessToJobObject(next.job,pi.hProcess)&&ResumeThread(pi.hThread)!=DWORD(-1);
  CloseHandle(pi.hThread);
  if(!started){TerminateProcess(pi.hProcess,1);videoStatus=L"Frame Rust worker unavailable";return;}
  frame.stop();std::swap(frame.child,next.child);std::swap(frame.job,next.job);std::swap(frame.ready,next.ready);
  framePath=std::move(path);framePaused=false;videoStatus=L"Starting Frame Rust…";
  cfg.put(L"framePath",framePath);cfg.put(L"frameActive",1);
 }
 void pollFrame(){
  if(!frame.child)return;
  if(WaitForSingleObject(frame.child,0)==WAIT_OBJECT_0){
   clearFrame();videoStatus=L"Frame Rust stopped. Check the video or switch players.";redrawComponents();
  }else if(frame.ready&&WaitForSingleObject(frame.ready,0)==WAIT_OBJECT_0){
   CloseHandle(frame.ready);frame.ready=nullptr;videoStatus=L"Playing · Frame Rust";redrawComponents();
  }
 }
 void frameControls(Canvas& c,float x,float& y,float w){
  if(framePath.empty())return;
  const auto cell=(w-12)/3;
  button(c,x,y,cell,32,framePaused?L"Restart":L"Pause",[this]{
   if(framePaused)startFrame(framePath);
   else{frame.stop();framePaused=true;cfg.put(L"frameActive",0);videoStatus=L"Paused · Restart plays from the beginning";}
  });
  button(c,x+cell+6,y,cell,32,frameMuted?L"Unmute":L"Mute",[this]{
   const auto previous=frame.child;
   frameMuted=!frameMuted;
   if(!framePaused)startFrame(framePath);
   if(!framePaused&&previous==frame.child)frameMuted=!frameMuted;
   else cfg.put(L"frameMuted",int(frameMuted));
  },frameMuted);
  button(c,x+2*(cell+6),y,cell,32,L"Stop video",[this]{clearFrame();videoStatus=L"Stopped";});
  y+=38;
 }
 void playerPicker(Canvas& c,float x,float& y,float w){
  const float cell=(w-6)/2;
  button(c,x,y,cell,32,L"Frame Rust",[this]{choosePlayer(1);},playerChoice==1);
  button(c,x+cell+6,y,cell,32,L"Lively",[this]{choosePlayer(2);},playerChoice==2);
  y+=38;
 }
 void loadPlayers(){
  frameExe=cfg.get(L"frameExe");
  playerChoice=cfg.num(L"videoPlayer",lively.empty()?0:2,0,2);
  frameMuted=cfg.num(L"frameMuted",1,0,1)!=0;
  detectPlayers();
  if(playerChoice==1&&!frameExe.empty()&&cfg.num(L"frameActive",0,0,1))startFrame(cfg.get(L"framePath"));
 }
