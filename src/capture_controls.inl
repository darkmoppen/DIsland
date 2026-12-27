 void beginRecording(di::CaptureBounds area,int mode){
  recorder.start(recordingExe,recordingDir,recordingFps,area,di::recordAudio(mode));
  if(recorder.running()){activeRecordingMode=mode;manualHidden=false;if(!hidden)ShowWindow(hwnd,SW_SHOWNOACTIVATE);collapse();}
  dirty=true;
 }
 void toggleRecording(){
  closeRecorderMenu();
  if(selection.window){selection.finish(false);return;}
  if(recorder.running()){recorder.stop();dirty=true;return;}
  if(!provision(Component::FFmpeg,recordingExe,true)){
   recorder.message=L"Recording cancelled · press Record to retry";dirty=true;return;
  }
  MONITORINFO mi{sizeof mi};
  if(!GetMonitorInfoW(MonitorFromWindow(hwnd,MONITOR_DEFAULTTOPRIMARY),&mi)){recorder.message=L"Display unavailable";dirty=true;return;}
  auto r=mi.rcMonitor;int mode=cfg.num(L"recordingMode",0,0,3);
  if(!di::recordRegion(mode)){
   di::CaptureBounds bounds{r.left,r.top,r.right,r.bottom};beginRecording(di::captureBounds(bounds,bounds),mode);return;
  }
  dialogOpen=true;
  if(!selection.show(r,[this,mode](di::CaptureBounds area){
   dialogOpen=false;
   if(area.valid())beginRecording(area,mode);
   else{recorder.message=L"Region selection cancelled";dirty=true;if(expanded&&!hidden)SetForegroundWindow(hwnd);}
  })){dialogOpen=false;recorder.message=L"Could not open region selector";dirty=true;}
 }
 int capturePopup(HMENU menu){
  POINT p{};GetCursorPos(&p);dialogOpen=true;
  const auto alarm=(focusClock.running||timerClock.running)?SetTimer(hwnd,modalAlarmTimer,100,nullptr):0;
  int id=static_cast<int>(TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,p.x,p.y,0,hwnd,nullptr));
  if(alarm)KillTimer(hwnd,modalAlarmTimer);
  dialogOpen=false;DestroyMenu(menu);return id;
 }
 enum class CaptureMenu{None,Mode,Fps};
 CaptureMenu recorderMenu=CaptureMenu::None;
 D2D1_RECT_F recorderTrigger{},recorderMenuBox{},recorderMenuShown{};
 float recorderRowHeight=34;
 int recorderMenuIndex=0;
 double recorderMenuSince=0;
 static constexpr int captureRates[]={15,24,30,48,60};
 bool recorderMenuOpen()const{return recorderMenu!=CaptureMenu::None;}
 int recorderRateIndex()const{
  return static_cast<int>(std::find(std::begin(captureRates),std::end(captureRates),recordingFps)-std::begin(captureRates));
 }
 int recorderRateAt(int index)const{return index<static_cast<int>(std::size(captureRates))?captureRates[index]:recordingFps;}
 int recorderMenuItemCount()const{
  constexpr int presets=static_cast<int>(std::size(captureRates));
  return recorderMenu==CaptureMenu::Mode?4:presets+(recorderRateIndex()==presets?1:0);
 }
 void setRecorderRate(int rate){if(cfg.put(L"recordingFps",rate))recordingFps=rate;dirty=true;}
 void closeRecorderMenu(){if(recorderMenuOpen()){recorderMenu=CaptureMenu::None;dirty=true;}}
 void openRecorderMenu(CaptureMenu type,D2D1_RECT_F anchor){
  recorderMenu=type;recorderTrigger=anchor;recorderMenuBox={};recorderMenuShown={};recorderMenuSince=clockNow();focusIndex=-1;
   recorderMenuIndex=type==CaptureMenu::Mode?cfg.num(L"recordingMode",0,0,3):recorderRateIndex();
  dirty=true;
 }
 void chooseRecorderItem(int index){
  if(!recorderMenuOpen()||index<0||index>=recorderMenuItemCount())return;
  auto type=recorderMenu;closeRecorderMenu();
  if(type==CaptureMenu::Mode){cfg.put(L"recordingMode",index);toggleRecording();}
   else setRecorderRate(recorderRateAt(index));
 }
 void recorderMenuKey(WPARAM key,bool repeated){
  int n=recorderMenuItemCount();
  if(key==VK_ESCAPE){closeRecorderMenu();return;}
  if(key==VK_RETURN||key==VK_SPACE){if(di::intentionalMenuActivation(repeated))chooseRecorderItem(recorderMenuIndex);return;}
  if(key==VK_UP||key==VK_DOWN||key==VK_TAB){
   int dir=key==VK_UP||(key==VK_TAB&&GetKeyState(VK_SHIFT)<0)?-1:1;
   recorderMenuIndex=(recorderMenuIndex+dir+n)%n;dirty=true;
  }
 }
 void recorderMenuClick(float x,float y){
  auto r=recorderMenuBox;
  int index=di::recorderMenuRowAt(y,r.top,recorderRowHeight,recorderMenuItemCount(),recorderMenuShown.top,recorderMenuShown.bottom);
  if(index>=0&&x>=r.left+4&&x<r.right-4)chooseRecorderItem(index);
  else closeRecorderMenu();
 }
 void captureModeGlyph(Canvas& c,D2D1_RECT_F r,bool region,Color color){
  float x=(r.left+r.right)/2,y=(r.top+r.bottom)/2;
  if(region){
   c.outline(rect(x-7,y-6,14,12),color,2,1.5f);
   c.dot(x-7,y-6,1.75f,color);c.dot(x+7,y+6,1.75f,color);
  }else{
   for(int i:{-1,1})for(int j:{-1,1}){
    float a=static_cast<float>(i),b=static_cast<float>(j);
    c.line(x+a*7,y+b*6,x+a*3,y+b*6,color,1.6f);
    c.line(x+a*7,y+b*6,x+a*7,y+b*2,color,1.6f);
   }
  }
 }
 void drawRecorderMenu(Canvas&c,float w,float h,float top){
  if(!recorderMenuOpen())return;
  int n=recorderMenuItemCount();
  float bottom=h-10;
  recorderRowHeight=std::min(34.f,(bottom-top-8)/n);
  if(recorderRowHeight<14){closeRecorderMenu();return;}
  float mw=std::min(w-16,recorderMenu==CaptureMenu::Mode?298.f:148.f);
  float mh=recorderRowHeight*n+8;
  float x=std::clamp(recorderTrigger.right-mw,8.f,std::max(8.f,w-mw-8));
  float y=di::anchoredMenuTop(recorderTrigger.top,recorderTrigger.bottom,mh,top,bottom);
  auto r=rect(x,y,mw,mh);recorderMenuBox=r;
  float reveal=animations?static_cast<float>(di::caelestiaEffect((clockNow()-recorderMenuSince)/.2)):1.f;
  bool above=y<recorderTrigger.top;
  auto clip=rect(r.left,above?r.bottom-mh*reveal:r.top,mw,std::max(1.f,mh*reveal));
  recorderMenuShown=clip;
  c.d->PushAxisAlignedClip(clip,D2D1_ANTIALIAS_MODE_ALIASED);
   c.fill(r,card(),14);c.outline(r,ac(),14,1);
  for(int i=0;i<n;++i){
   auto row=rect(x+4,y+4+recorderRowHeight*i,mw-8,recorderRowHeight);
    bool selected=recorderMenu==CaptureMenu::Mode?i==cfg.num(L"recordingMode",0,0,3):recorderRateAt(i)==recordingFps;
    if(i==recorderMenuIndex||hover(row))c.fill(row,hoverCard(),9);
    auto name=recorderMenu==CaptureMenu::Mode?std::wstring(captureModes[i]):std::to_wstring(recorderRateAt(i))+L" FPS";
   auto glyph=rect(x+7,row.top,31,recorderRowHeight);
   if(recorderMenu==CaptureMenu::Fps)icon(c,16,glyph,ac());else captureModeGlyph(c,glyph,di::recordRegion(i),ac());
   c.text(name,rect(x+40,row.top,mw-62,recorderRowHeight),12,text(),selected);
   if(selected)c.text(L"✓",rect(r.right-25,row.top,18,recorderRowHeight),13,ac(),true,true);
  }
  c.d->PopAxisAlignedClip();
 }
 bool recorderSetupOpen=false;
 void quickCapture(Canvas&c,float x,float&y,float w){
  bool active=recorder.running();
  float width=active?w:w-125;
  auto r=rect(x,y,width,34);
  int last=cfg.num(L"recordingMode",0,0,3);
  const wchar_t* shortModes[]={L"Fullscreen",L"Fullscreen + audio",L"Record region",L"Region + audio"};
  auto label=recorder.stopping?L"Saving recording…":active?L"Stop recording · "+mm(activityRemaining(di::Recording,clockNow())):shortModes[last];
  styledSurface(c,r,active?rgb(0x632830):card(),12);
  if(active)icon(c,14,rect(x+3,y,29,34),rgb(0xFF8690));else captureModeGlyph(c,rect(x+3,y,29,34),di::recordRegion(last),ac());
  c.text(label,rect(x+34,y,width-39,34),12,active?rgb(0xFFF0F1):text(),true);
  if(!recorder.stopping){hits.push_back({r,[this]{toggleRecording();}});if(hover(r))c.outline(r,active?rgb(0xFF8690):ac(),12,1);}
  if(!active){
   auto mode=rect(x+w-123,y,36,34),rate=rect(x+w-81,y,81,34);
   button(c,mode.left,y,36,34,recorderMenu==CaptureMenu::Mode?L"⌃":L"⌄",[this,mode]{openRecorderMenu(CaptureMenu::Mode,mode);});
   button(c,rate.left,y,81,34,std::to_wstring(recordingFps)+L" FPS",[this,rate]{openRecorderMenu(CaptureMenu::Fps,rate);});
  }
  y+=39;
  const std::wstring mode=captureModes[active?activeRecordingMode:last];
  const std::wstring note=recorder.stopping?recorder.message:mode;
  c.text(note,rect(x,y,w,23),11,muted());y+=27;
  if(!active&&recorder.message!=L"Ready"){c.text(recorder.message,rect(x,y,w,22),11,muted());y+=24;}
  if(active)return;
  if(recorderSetupOpen){
   setting(c,x,y,w,L"FFmpeg executable",recordingExe.empty()?L"Auto-detect":std::filesystem::path(recordingExe).filename().wstring(),
    [this]{file(L"recordingExe",recordingExe);});
   setting(c,x,y,w,L"Recording folder",recordingDir.empty()?L"Videos / DIsland":recordingDir,[this]{
    auto p=choose(true);if(!p.empty()&&cfg.put(L"recordingDir",p))recordingDir=std::move(p);
   });
   slider(c,x,y,w,L"Custom frame rate",recordingFps,15,60,[this](int v){setRecorderRate(v);});
   sliders.back().wheel=[this](int step){setRecorderRate(std::clamp(recordingFps+step,15,60));};
   c.text(L"Audio modes use the default playback device.",rect(x,y,w,25),12,muted());y+=30;
  }
 }
