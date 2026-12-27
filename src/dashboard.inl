  int flipFace=-1,flipMode=-1;double flipStart=-1;
  void beginDashboardFlip(int face,int mode){
   flipStart=animations&&!musicPrefs.reducedMotion?clockNow():-1;flipFace=face;flipMode=mode;
   if(flipStart<0){if(face>=0)dashboardFace=face;if(mode>=0)timerMode=mode;}dirty=true;
  }
  void tickDashboardFlip(){
   if(flipStart<0)return;double t=clockNow()-flipStart;
   if(t>=.12){if(flipFace>=0)dashboardFace=flipFace;if(flipMode>=0)timerMode=flipMode;}
   if(t>=.24){flipStart=-1;flipFace=flipMode=-1;}dirty=true;
  }
  void loadDashboard(){
   dashboardLayout=0;dashboardSystemStyle=cfg.num(L"dashboardSystemStyle",0,0,1);
   dashboardWidgets=di::loadDashboardWidgets(cfg.get(L"dashboardOrder"),cfg.get(L"dashboardHidden"));
   if(std::find(dashboardWidgets.order.begin(),dashboardWidgets.order.end(),6)==dashboardWidgets.order.end()&&
      std::find(dashboardWidgets.hidden.begin(),dashboardWidgets.hidden.end(),6)==dashboardWidgets.hidden.end())
    dashboardWidgets.order.push_back(6);
   if(dashboardWidgets.order==std::vector<int>{0,1,2,3,4,5,6}&&dashboardWidgets.hidden.empty())
    dashboardWidgets.order=di::dashboardDefaultOrder;
   for(int id:{7,8})if(std::find(dashboardWidgets.order.begin(),dashboardWidgets.order.end(),id)==dashboardWidgets.order.end())
    di::dashboardAppendUnique(dashboardWidgets.hidden,id);
  }
  void saveDashboardWidgets(){
   cfg.put(L"dashboardOrder",di::dashboardWidgetText(dashboardWidgets.order));
   cfg.put(L"dashboardHidden",di::dashboardWidgetText(dashboardWidgets.hidden));
   dirty=true;
  }
  // Legacy destinations keep their meaning: Profile is Dashboard itself, Today
  // opens the month card, Timers opens the timers-only face and Power opens the
  // existing confirmation controls. Clock state is never touched here.
  void dashboardRoute(int requested){
   flipStart=-1;flipFace=flipMode=-1;auto route=di::dashboardRouteFor(requested);
   dashboardReturnScroll=0;dashboardFace=route.face;
   dashboardPower=route.power;
   dashboardCalendar=false;
   dashboardPopover=false;
   dashboardWeatherEdit=false;
   dashboardEditing=false;
   dashboardMonth=0;
   if(route.face==di::DashboardTimers)dashboardCalendar=false;
  }
  void dashboardRestoreAll(){
   while(!dashboardWidgets.hidden.empty())di::dashboardRestoreWidget(dashboardWidgets,dashboardWidgets.hidden.front());
   saveDashboardWidgets();
  }
  void dashboardContextMenu(){
   HMENU m=CreatePopupMenu();
   AppendMenuW(m,MF_STRING,1,dashboardEditing?L"Finish dashboard editing":L"Edit dashboard");
   AppendMenuW(m,MF_STRING,2,L"Restore hidden widgets");
   AppendMenuW(m,MF_STRING,4,L"Edit profile");
   POINT p;GetCursorPos(&p);desktopVisible();SetForegroundWindow(hwnd);dialogOpen=true;
   int cmd=TrackPopupMenu(m,TPM_RETURNCMD|TPM_NONOTIFY,p.x,p.y,0,hwnd,nullptr);
   dialogOpen=false;DestroyMenu(m);
   if(cmd==1)dashboardEditing=!dashboardEditing;
   else if(cmd==2)dashboardRestoreAll();
   else if(cmd==4){endEdit(true);profileEditing=true;dashboardPopover=false;scroll=wantedScroll=0;}
   dirty=true;
  }
  int dashboardActiveTimer()const{
   return std::clamp(timerMode,0,2);
  }
  double dashboardTimerLeft(int mode,double now)const{
   if(mode==0)return std::max(0.,configuredDuration(0)-focusClock.elapsed(now));
   if(mode==1)return std::max(0.,configuredDuration(1)-timerClock.elapsed(now));
   return stopwatchClock.elapsed(now);
  }
  std::wstring dashboardTimerName(int mode)const{
   return mode==0?L"Focus":mode==1?L"Countdown":L"Stopwatch";
  }
  void dashboardWeatherArt(Canvas&c,D2D1_RECT_F r,di::WeatherCondition kind,Color ink){
   const float size=std::min(r.right-r.left,r.bottom-r.top);
   const float cx=(r.left+r.right)/2,cy=(r.top+r.bottom)/2,s=std::max(8.f,size*.32f);
   const float cloud=s*1.45f;
   auto cloudShape=[&]{
    c.dot(cx-s*.38f,cy-s*.06f,s*.42f,ink);
    c.dot(cx+s*.36f,cy-s*.10f,s*.36f,ink);
    c.dot(cx,cy-s*.38f,s*.46f,ink);
    c.fill(rect(cx-cloud*.46f,cy-s*.06f,cloud*.92f,s*.48f),ink,s*.24f);
   };
   switch(kind){
    case di::WeatherClear:
     c.dot(cx,cy,s*.34f,ink);
     for(int i=0;i<8;++i){const float a=i*3.14159265f/4.f;c.line(cx+std::cos(a)*s*.48f,cy+std::sin(a)*s*.48f,cx+std::cos(a)*s*.70f,cy+std::sin(a)*s*.70f,ink,1.7f);}
     break;
    case di::WeatherCloudy:cloudShape();break;
    case di::WeatherFog:
     cloudShape();
     for(int i=0;i<3;++i)c.line(cx-cloud*.52f,cy+s*.36f+i*s*.17f,cx+cloud*.52f,cy+s*.36f+i*s*.17f,ink,1.6f);
     break;
    case di::WeatherRain:
     cloudShape();
     for(int i=-1;i<=1;++i)c.line(cx+i*s*.32f,cy+s*.28f,cx+i*s*.32f-s*.10f,cy+s*.62f,ink,1.8f);
     break;
    case di::WeatherSnow:
     cloudShape();
     for(int i=-1;i<=1;++i)c.dot(cx+i*s*.32f,cy+s*.45f+(i==0?s*.08f:0.f),s*.08f,ink);
     break;
    case di::WeatherStorm:
     cloudShape();
     c.line(cx-s*.06f,cy+s*.22f,cx+s*.10f,cy+s*.48f,ink,2.f);
     c.line(cx+s*.10f,cy+s*.48f,cx-s*.04f,cy+s*.48f,ink,2.f);
     c.line(cx-s*.04f,cy+s*.48f,cx+s*.10f,cy+s*.86f,ink,2.f);
     break;
    default:
     c.outline(rect(cx-s*.36f,cy-s*.36f,s*.72f,s*.72f),ink,s*.36f,1.6f);
     c.text(L"?",rect(cx-s*.3f,cy-s*.3f,s*.6f,s*.6f),s*.46f,ink,true,true);
     break;
   }
  }
  void dashboardAvatar(Canvas&c,D2D1_RECT_F r){
   const std::wstring path=profile.empty()?photo:profile;
   
   bool shown=!path.empty()&&avatarGif.draw(c,path,r);
   if(!shown)shown=!path.empty()&&c.picture(path,r,std::min(r.right-r.left,r.bottom-r.top)/2);
   if(!shown){
    c.fill(r,rgb(accent,.18f),std::min(r.right-r.left,r.bottom-r.top)/2);
    c.text(username.empty()?L"?":upper(username.substr(0,1)),r,std::max(12.f,(r.bottom-r.top)*.42f),ac(),true,true,L"Cascadia Mono");
   }
  }
  // The avatar opens personalisation. More opens system information.
  void dashboardPersonalize(Canvas&c,float x,float y,float w){
   const float pw=std::min(286.f,std::max(190.f,w-8.f));
   auto r=rect(x,y+4,pw,168);
   hits.push_back({r,[]{}});
   c.fill(r,rgb(colors().panel,.98f),16);
   c.outline(r,rgb(accent,.42f),16,1);
   float yy=r.top+10;
   c.text(L"Personalize",rect(r.left+12,yy,pw-24,22),12,ac(),true);yy+=27;
   button(c,r.left+10,yy,pw-20,30,L"Edit profile",[this]{dashboardPopover=false;endEdit(true);profileEditing=true;scroll=wantedScroll=0;});yy+=37;
   c.text(L"Wallpaper palette",rect(r.left+12,yy,pw-24,18),11,muted());yy+=21;
   int chip=0;
   for(auto shade:{colors().panel,colors().card,colors().accent,colors().muted,colors().text}){
    const float slot=(pw-20)/5.f;
    c.fill(rect(r.left+10+chip++*slot,yy,slot-5,24),rgb(shade),8);
   }
   yy+=31;
   button(c,r.left+10,yy,pw-20,29,L"Choose avatar",[this]{file(L"profile",profile);});
  }
  void dashboardReturn(){dashboardFace=di::DashboardHome;dashboardPower=dashboardPopover=false;powerConfirm=-1;powerStatus.clear();scroll=wantedScroll=dashboardReturnScroll;maxScroll=0;focusIndex=-1;geometry();dirty=true;}
  void dashboardEnter(bool power){dashboardReturnScroll=scroll;dashboardPower=power;dashboardFace=power?di::DashboardHome:2;dashboardPopover=false;powerConfirm=-1;powerStatus.clear();scroll=wantedScroll=maxScroll=0;focusIndex=-1;geometry();dirty=true;}
  void dashboardHeader(Canvas&c,float x,float&y,float w,bool){
   const auto ar=rect(x,y,40,40);dashboardAvatar(c,ar);hits.push_back({ar,[this]{dashboardPopover=!dashboardPopover;dirty=true;}});
   const float tw=std::max(12.f,w-184.f);
   c.text(greeting+L" "+username,rect(x+49,y,tw,23),17,ac(),true);
   const auto date=datefmt(L"dddd, d MMMM");
   const float dateWidth=std::clamp(float(date.size())*5.5f,20.f,std::max(20.f,tw-54));
   c.text(date,rect(x+49,y+24,dateWidth,15),10,muted());
   button(c,x+53+dateWidth,y+21,50,19,L"More",[this]{dashboardEnter(false);});
   button(c,x+w-120,y+4,36,32,L"···",[this]{startQuickActions();});
   iconButton(c,x+w-78,y+4,36,32,6,[this]{settingsGroup=0;navigate(6);});
   hits.back().hint=L"Open Settings";
   iconButton(c,x+w-36,y+4,36,32,23,[this]{dashboardEnter(true);});y+=48;
  }
  void dashboardRing(Canvas& c,float cx,float cy,float r,float value){
   c.outline(rect(cx-r,cy-r,r*2,r*2),rgb(accent,.20f),r,4.f);
   const int n=static_cast<int>(std::clamp(value,0.f,1.f)*64.f);
   for(int i=0;i<n;++i){float a=-1.5707963f+i*6.2831853f/64.f,b=-1.5707963f+(i+1)*6.2831853f/64.f;c.line(cx+r*std::cos(a),cy+r*std::sin(a),cx+r*std::cos(b),cy+r*std::sin(b),ac(),4.f);}
  }
  void dashboardSpecial(Canvas&c,float x,float&y,float w){
   if(!dashboardPower){
    c.text(L"System information",rect(x,y,w-212,30),15,ac(),true);
    const auto style=[this](int value){
     if(cfg.put(L"dashboardSystemStyle",value)){dashboardSystemStyle=value;scroll=wantedScroll=0;focusIndex=-1;geometry();dirty=true;}
    };
    button(c,x+w-205,y,98,28,L"Neofetch",[style]{style(0);},dashboardSystemStyle==0);
    button(c,x+w-102,y,102,28,L"Graphical",[style]{style(1);},dashboardSystemStyle==1);
    y+=37;
   }
   if(dashboardPower){powerPanel(c,x,y,w);}
   else if(dashboardSystemStyle==0){
    refreshSysInfo();const float pic=std::min(112.f,w*.29f),tx=x+pic+14,tw=w-pic-14,top=y;
    dashboardAvatar(c,rect(x,top+6,pic,pic));
    c.text(username+L"@"+sysInfo.host,rect(tx,y,tw,26),17,ac(),true);y+=29;c.line(tx,y,tx+tw,y,rgb(accent,.26f));y+=5;
    auto info=[&](const std::wstring& k,const std::wstring& v){const float kw=std::min(57.f,tw*.28f);c.text(k,rect(tx,y,kw,24),11,ac(),true,false,L"Consolas");c.text(v,rect(tx+kw,y,tw-kw,24),11,text(),false,false,L"Consolas");y+=24;};
    info(L"Host",sysInfo.host);info(L"OS",sysInfo.os);info(L"CPU",sysInfo.cpu);info(L"RAM",sysInfo.ram);for(auto& d:sysInfo.disks)info(d.first,d.second);
    for(int i=0;i<6;++i)c.dot(x+8+i*(pic-16)/5.f,top+pic+23,4.5f,rgb(di::mixColor(accent,i<3?colors().card:0xFFFFFF,(i%3)*.23+.1)));
    y=std::max(y,top+pic+33);
   }else{
    refreshSysInfo();const float gap=8,cw=(w-gap)/2;
    auto tile=[&](float xx,float yy,float ww,float hh){styledSurface(c,rect(xx,yy,ww,hh),card(),16);};
    tile(x,y,cw,96);tile(x+cw+gap,y,cw,96);
    c.text(L"Processor",rect(x+10,y+5,cw-20,18),11,muted());c.text(sysInfo.cpu,rect(x+10,y+22,cw-20,22),12,text(),true);
    c.text(!dashboardCpuHistory.empty()?std::to_wstring(cpuLoad)+L"% CPU":L"Sampling CPU…",rect(x+10,y+44,cw-20,18),10,ac());
    if(dashboardCpuHistory.size()>1){for(size_t i=1;i<dashboardCpuHistory.size();++i){const float dx=(cw-20)/float(dashboardCpuHistory.size()-1);c.line(x+10+(i-1)*dx,y+87-dashboardCpuHistory[i-1]*.24f,x+10+i*dx,y+87-dashboardCpuHistory[i]*.24f,ac(),1.5f);}}
    MEMORYSTATUSEX mem{sizeof mem};const bool have=GlobalMemoryStatusEx(&mem)!=FALSE;const float rx=x+cw+gap;
    c.text(L"Memory",rect(rx+10,y+5,cw-20,18),11,muted());dashboardRing(c,rx+36,y+57,25,have?mem.dwMemoryLoad/100.f:0.f);
    c.text(have?std::to_wstring(mem.dwMemoryLoad)+L"%":L"—",rect(rx+11,y+43,50,27),12,ac(),true,true);
    c.text(sysInfo.ram,rect(rx+69,y+33,std::max(1.f,cw-77),44),12,text());y+=104;
    const float storageH=std::max(84.f,30.f+30.f*sysInfo.disks.size());tile(x,y,cw,storageH);tile(x+cw+gap,y,cw,storageH);
    c.text(L"Storage",rect(x+10,y+4,cw-20,20),12,ac(),true);float yy=y+27;
    for(auto& d:sysInfo.disks){auto it=sysInfo.diskUsage.find(d.first);const bool ok=it!=sysInfo.diskUsage.end();
     c.text(d.first+L"  "+d.second,rect(x+10,yy,cw-20,18),10,text());c.fill(rect(x+10,yy+19,cw-20,5),rgb(accent,.2f),2.5f);
     if(ok)c.fill(rect(x+10,yy+19,(cw-20)*it->second,5),ac(),2.5f);yy+=30;}
    c.text(L"Device",rect(rx+10,y+4,cw-20,20),12,ac(),true);c.text(sysInfo.host,rect(rx+10,y+28,cw-20,20),11,text());c.text(sysInfo.os,rect(rx+10,y+48,cw-20,26),11,muted());y+=storageH+8;
   }
   button(c,x+(w-110)/2,y,110,26,L"‹ Back",[this]{dashboardReturn();});y+=30;
  }
  float dashboardCardHeight(int id)const{
   switch(id){
    case 0:return 132.f;
    case 1:return dashboardCalendar?258.f:150.f;
    case 2:return dashboardWeatherEdit?160.f:124.f;
    case 3:return 122.f+(dashboardEditing?40.f:0.f);
    case 4:return 160.f;
    case 5:return 158.f;
    case 6:return 193.f+(dashboardEditing?40.f:0.f);
    case 7:return 142.f+(dashboardEditing?40.f:0.f);
    case 8:return 62.f+(dashboardEditing?40.f:0.f);
    default:return 150.f;
   }
  }
  std::vector<std::filesystem::path> recordingHistory;
  std::wstring recordingHistoryFolder,recordingHistoryOutput,recordingHistoryStatus;
  double recordingHistoryRefreshAt=-1.;
  size_t recordingPage=0;
  void refreshRecordingHistory(){
   const auto output=recorder.running()?std::wstring{}:recorder.output;
   if(recordingDir==recordingHistoryFolder&&output==recordingHistoryOutput&&clockNow()<recordingHistoryRefreshAt)return;
   recordingHistoryFolder=recordingDir;recordingHistoryOutput=output;recordingHistoryRefreshAt=clockNow()+4.;
   const auto defaults=Recorder::directory();
   std::vector<std::filesystem::path> folders{defaults};
   if(!recordingDir.empty()&&recordingDir!=defaults)folders.emplace_back(recordingDir);
   recordingHistory=di::recentRecordings(folders,96);
   // Include the most recent finalized recovery file if FFmpeg could not move it into the normal folder.
   const std::filesystem::path recovery(output);
   const auto name=recovery.filename().wstring();
   std::error_code error;
   if((name==L"video.mp4"||name==L"combined.mp4")&&recovery.parent_path().filename().wstring().starts_with(L".disland-")&&
      std::filesystem::is_regular_file(std::filesystem::symlink_status(recovery,error)))
    recordingHistory.insert(recordingHistory.begin(),recovery);
  }
  void recycleRecording(const std::filesystem::path& path){
   std::error_code error;
   if(!std::filesystem::is_regular_file(std::filesystem::symlink_status(path,error))){
    recordingHistoryRefreshAt=-1.;recordingHistoryStatus=L"Recording is no longer available.";return;
   }
   const auto prompt=L"Move "+path.filename().wstring()+L" to the Recycle Bin?";
   dialogOpen=true;
   const int reply=MessageBoxW(hwnd,prompt.c_str(),L"Delete recording",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2);
   dialogOpen=false;
   if(reply!=IDYES)return;
   ComPtr<IShellItem> file;
   ComPtr<IFileOperation> operation;
   BOOL aborted=TRUE;
   if(SUCCEEDED(SHCreateItemFromParsingName(path.c_str(),nullptr,IID_PPV_ARGS(&file)))&&
      SUCCEEDED(CoCreateInstance(CLSID_FileOperation,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&operation)))&&
      SUCCEEDED(operation->SetOwnerWindow(hwnd))&&
      SUCCEEDED(operation->SetOperationFlags(FOFX_RECYCLEONDELETE|FOF_ALLOWUNDO|FOF_NOCONFIRMATION|FOF_NOERRORUI|FOF_SILENT))&&
      SUCCEEDED(operation->DeleteItem(file.Get(),nullptr))&&
      SUCCEEDED(operation->PerformOperations())&&SUCCEEDED(operation->GetAnyOperationsAborted(&aborted))&&!aborted)
    recordingHistoryStatus=L"Moved to the Recycle Bin.";
   else recordingHistoryStatus=L"Windows could not recycle this recording.";
   recordingHistoryRefreshAt=-1.;dirty=true;
  }
  void dashboardRecorder(Canvas& c,D2D1_RECT_F r){
   refreshRecordingHistory();
   const float x=r.left+10,y=r.top+7,w=r.right-r.left-20;
   const bool active=recorder.running();
   const auto liveColor=rgb(light()?0x9A263E:0xF694A0);
   c.text(recorder.stopping?L"Saving recording…":active?L"Recording":L"Screen recorder",
    rect(x+14,y,w-51,18),12,text(),true);
   c.dot(x+5,y+9,3.5f,active?liveColor:muted());
   const int mode=active?activeRecordingMode:cfg.num(L"recordingMode",0,0,3);
   const wchar_t* modes[]={L"Fullscreen",L"Fullscreen + audio",L"Region",L"Region + audio"};
   const auto detail=active&&recordingLast?std::wstring(modes[mode])+L"  ·  "+mm(std::max(0.,clockNow()-recordingStart)):
    std::wstring(modes[mode]);
   c.text(detail,rect(x+14,y+19,w-51,17),11,active?liveColor:muted());
   if(!recorder.stopping)svgButton(c,rect(r.right-45,y+2,35,33),active?UiGlyph::Stop:UiGlyph::Record,
     active?L"Stop recording":L"Start recording",[this]{recordingHistoryStatus.clear();toggleRecording();},true);
   c.line(x,y+43,x+w,y+43,rgb(accent,.22f));
   const float historyY=y+47;
   c.text(L"Recent recordings",rect(x,historyY,w-55,19),11,muted(),true);
   const float rowHeight=29.f,rowGap=3.f;
   const int visible=std::clamp(static_cast<int>((r.bottom-historyY-39)/(rowHeight+rowGap)),1,3);
   const size_t pages=recordingHistory.empty()?1:(recordingHistory.size()+visible-1)/visible;
   recordingPage=std::min(recordingPage,pages-1);
   if(pages>1){
    button(c,x+w-53,historyY,24,19,L"‹",[this,pages]{recordingPage=(recordingPage+pages-1)%pages;});
    button(c,x+w-26,historyY,26,19,L"›",[this,pages]{recordingPage=(recordingPage+1)%pages;});
   }
   if(recordingHistory.empty())c.text(L"No saved recordings",rect(x,historyY+27,w,25),12,muted());
   for(int i=0;i<visible;++i){
    const auto index=recordingPage*visible+i;
    if(index>=recordingHistory.size())break;
    const auto path=recordingHistory[index];
    const float rowY=historyY+22+i*(rowHeight+rowGap),actionWidth=26.f;
    const auto row=rect(x,rowY,w,rowHeight);
    c.fill(row,hoverCard(),9);
    const auto filename=path.filename().wstring();
    c.text(filename,rect(x+7,rowY,w-3*(actionWidth+3)-10,rowHeight),11,text());
    const float actions=x+w-3*(actionWidth+3);
    svgButton(c,rect(actions,rowY+1,actionWidth,rowHeight-2),UiGlyph::Play,L"Play recording",[this,path]{
     std::error_code error;
     if(std::filesystem::is_regular_file(std::filesystem::symlink_status(path,error))&&launchShellApp(path.wstring()))recordingHistoryStatus.clear();
     else recordingHistoryStatus=L"Could not play this recording.";
    });
    svgButton(c,rect(actions+actionWidth+3,rowY+1,actionWidth,rowHeight-2),UiGlyph::Folder,L"Show recording in Explorer",[this,path]{
     revealTransferFile(path.wstring());recordingHistoryStatus=std::exchange(transferStatus,std::wstring{});
    });
    svgButton(c,rect(actions+2*(actionWidth+3),rowY+1,actionWidth,rowHeight-2),UiGlyph::Delete,L"Delete recording",[this,path]{recycleRecording(path);});
   }
   const auto status=!recordingHistoryStatus.empty()?recordingHistoryStatus:
    (!active&&recorder.message!=L"Ready"&&!recorder.message.starts_with(L"Saved:")?recorder.message:std::wstring{});
   if(!status.empty())c.text(status,rect(x,r.bottom-20,w,16),10,muted());
  }
  void dashboardTimerCard(Canvas& c,D2D1_RECT_F r){
   const int mode=dashboardActiveTimer();
   auto* clock=mode==0?&focusClock:mode==1?&timerClock:&stopwatchClock;
   const double duration=mode==2?0.:configuredDuration(mode);
   const double now=clockNow(),left=dashboardTimerLeft(mode,now);
   const float w=r.right-r.left,h=r.bottom-r.top;
   c.text(dashboardTimerName(mode),rect(r.left+12,r.top+5,w-78,24),12,ac(),true);
   button(c,r.right-62,r.top+6,50,23,L"⇄ Flip",[this]{beginDashboardFlip(-1,(dashboardActiveTimer()+1)%3);});
   const float radius=std::min(30.f,(h-40.f)*.42f);
   const float cx=r.right-radius-15.f,cy=(r.top+31.f+r.bottom-6.f)/2;
   const float digitsW=std::min(176.f,cx-radius-r.left-26.f);
   const float digitsLeft=r.left+12.f+(cx-radius-r.left-18.f-digitsW)/2;
   timerDigits(c,rect(digitsLeft,cy-23.f,digitsW,36),mode,left,true,ac());
   const auto state=clock->running?L"Running":clock->elapsed(now)>0.?L"Paused":L"Ready";
   c.text(state,rect(digitsLeft,cy+16.f,digitsW,16),10,muted(),false,true);
   dashboardRing(c,cx,cy,radius,static_cast<float>(duration>0.?left/duration:std::fmod(left,60.)/60.));
   iconButton(c,cx-17,cy-16,34,32,clock->running?10:9,[this,clock,duration]{clock->toggle(clockNow(),duration);dirty=true;},true);
  }
  void dashboardSystemCard(Canvas& c,D2D1_RECT_F r){
   refreshSysInfo();
   const float x=r.left+10,w=r.right-r.left-20;
   c.text(L"System activity",rect(x,r.top+5,w,19),11,muted(),true);
   const auto root=std::filesystem::path(cfg.path).root_name().wstring();
   const auto drive=sysInfo.diskUsage.find(root);
   MEMORYSTATUSEX memory{sizeof memory};
   const float ram=GlobalMemoryStatusEx(&memory)?memory.dwMemoryLoad/100.f:-1.f;
   const float values[]={cpuLoad/100.f,ram,drive!=sysInfo.diskUsage.end()?drive->second:-1.f};
   const wchar_t* labels[]={L"CPU",L"Memory",L"Storage"};
   const float track=std::max(1.f,std::min(31.f,(r.bottom-r.top-29.f)/3));
   for(int i=0;i<3;++i){
    const float y=r.top+25.f+i*track;
    c.text(labels[i],rect(x,y,w-42,16),11,text());
    c.text(values[i]<0.f?L"—":std::to_wstring(std::lround(values[i]*100))+L"%",rect(x+w-42,y,42,16),10,ac(),true,true);
    c.fill(rect(x,y+18,w,3),rgb(accent,.20f),1.5f);
    if(values[i]>0.f)c.fill(rect(x,y+18,w*std::clamp(values[i],0.f,1.f),3),ac(),1.5f);
   }
   hits.push_back({r,[this]{dashboardEnter(false);},{},false,false,L"Open system information"});
  }
  void dashboardShortcutCard(Canvas& c,D2D1_RECT_F r){
   const float x=r.left+6,y=r.top+6,width=r.right-r.left-12,height=r.bottom-r.top-12;
   const float cell=width/3.f;
   const int panels[]={12,3,4};
   for(int i=0;i<3;++i){
    const int id=panels[i];
    iconButton(c,x+i*cell,y,cell-3,height,navIcons[id],[this,id]{navigate(id);},false,cell>=83?tabs[id]:L"");
    hits.back().hint=tabs[id];
   }
  }
  void dashboardCard(Canvas&c,D2D1_RECT_F r,int id,int index){
   styledSurface(c,r,card(),16);
   const float inner=r.right-r.left-24.f;
   auto title=[&](const wchar_t* s){c.text(s,rect(r.left+12,r.top+6,inner,20),11,muted(),true);};
   const float editH=dashboardEditing?32.f:0.f;
   const float bottom=r.bottom-8.f-editH;
   auto content=rect(r.left+10,r.top+25,r.right-r.left-20,std::max(8.f,bottom-r.top-25));
   if(id==0){
    c.text(timefmt(L"HH:mm"),rect(r.left+12,r.top+4,inner,58),34,text(),true);
    c.text(datefmt(L"dddd"),rect(r.left+12,r.top+62,inner,22),14,ac(),true);
    c.text(datefmt(L"d MMMM yyyy"),rect(r.left+12,r.top+84,inner,20),11,muted());
    hits.push_back({content,[this]{if(widgetOn(1))navigate(9);else navigate(4);}});
   }else if(id==1){
    SYSTEMTIME st{};GetLocalTime(&st);
    int year=st.wYear,month=st.wMonth;
    di::dashboardAddMonths(st.wYear,st.wMonth,dashboardMonth,year,month);
    dashboardCalendarBounds=r;
    if(!dashboardCalendar){
     title(L"This week");
     c.text(datefmt(L"MMMM yyyy"),rect(r.left+12,r.top+25,inner,14),10,muted());
     std::tm tm{};tm.tm_year=st.wYear-1900;tm.tm_mon=st.wMonth-1;tm.tm_mday=st.wDay-(st.wDayOfWeek+6)%7;tm.tm_isdst=-1;
     const wchar_t* ds[]={L"M",L"T",L"W",L"T",L"F",L"S",L"S"};
     const float dw=inner/7.f;
     for(int i=0;i<7;++i){
      auto d=tm;d.tm_mday+=i;mktime(&d);
      auto rr=rect(r.left+12+i*dw,r.top+60,dw-2,42);
      const bool today=d.tm_mday==st.wDay&&d.tm_mon==st.wMonth-1;
      if(today)c.fill(rr,ac(),10);
      c.text(ds[i],rect(rr.left,rr.top-18,dw-2,16),9,muted(),false,true);
      c.text(std::to_wstring(d.tm_mday),rr,14,today?buttonInk():text(),true,true);
     }
     c.text(L"Click or scroll for month view",rect(r.left+12,r.bottom-24-editH,inner,16),9,muted(),false,true);
    }else{
     button(c,r.left+8,r.top+4,26,22,L"‹",[this]{--dashboardMonth;dirty=true;});
     c.text(di::dashboardMonthLabel(year,month),rect(r.left+38,r.top+4,inner-52,22),12,ac(),true,true);
     button(c,r.right-34,r.top+4,26,22,L"›",[this]{++dashboardMonth;dirty=true;});
     const int start=di::dashboardMonthStartWeekday(year,month),count=di::dashboardDaysInMonth(year,month);
     const wchar_t* ds[]={L"S",L"M",L"T",L"W",L"T",L"F",L"S"};
     const float dw=inner/7.f,dh=27.f;
     for(int i=0;i<7;++i)c.text(ds[i],rect(r.left+12+i*dw,r.top+31,dw-2,18),9,muted(),false,true);
     for(int cell=0;cell<42;++cell){
      const int day=cell-start+1;
      if(day<1||day>count)continue;
      auto rr=rect(r.left+12+(cell%7)*dw,r.top+49+(cell/7)*dh,dw-3,dh-3);
      const bool today=year==st.wYear&&month==st.wMonth&&day==st.wDay;
      if(today)c.fill(rr,ac(),8);
      c.text(std::to_wstring(day),rr,11,today?buttonInk():text(),false,true);
     }
    }
    hits.push_back({content,[this]{dashboardCalendar=!dashboardCalendar;dirty=true;}});
   }else if(id==2){
    title(L"Weather");
    auto ws=weather.get();
    iconButton(c,r.right-36,r.top+3,28,23,7,[this]{dashboardWeatherEdit=!dashboardWeatherEdit;dirty=true;},dashboardWeatherEdit);
    if(dashboardWeatherEdit){
     float fy=r.top+31;
     field(c,r.left+12,fy,r.right-r.left-24,L"weatherCity",L"City",weatherCity,[this](std::wstring v){
      weatherCity=std::move(v);cfg.put(L"weatherCity",weatherCity);weather.set(weatherCity);dashboardWeatherEdit=false;dirty=true;
     });
    }else{
     auto ar=rect(r.left+12,r.top+30,68,68);dashboardWeatherArt(c,ar,di::dashboardWeatherCondition(ws.description),ac());
     c.text(ws.temperature,rect(r.left+90,r.top+32,inner-90,34),25,ac(),true);
     c.text(ws.description,rect(r.left+90,r.top+66,inner-90,20),11,text());
     c.text(ws.city.empty()?L"Set a city with the pencil":ws.city,rect(r.left+90,r.top+88,inner-90,20),10,muted());
    }
    if(weatherCity.empty()&&!dashboardWeatherEdit)hits.push_back({content,[this]{dashboardWeatherEdit=true;dirty=true;}});
   }else if(id==3){
    dashboardTimerCard(c,{r.left,r.top,r.right,bottom});
   }else if(id==4){
    taskContents(c,{r.left+10,r.top+7,r.right-10,bottom},false,text(),ac());
   }else if(id==6){
    dashboardRecorder(c,{r.left,r.top,r.right,bottom});
   }else if(id==7){
    dashboardSystemCard(c,{r.left,r.top,r.right,bottom});
   }else if(id==8){
    dashboardShortcutCard(c,{r.left,r.top,r.right,bottom});
   }else{
    title(L"Music");
    auto m=media.get();
    c.text(m.title.empty()?L"Nothing playing":m.title,rect(r.left+12,r.top+26,inner,24),15,text(),true);
    c.text(m.artist,rect(r.left+12,r.top+50,inner,18),11,muted());
    const float q=m.duration?std::clamp(static_cast<float>(m.now()/m.duration),0.f,1.f):0.f;
    c.fill(rect(r.left+12,r.top+76,inner,5),rgb(accent,.18f),2.5f);
    if(q>0)c.fill(rect(r.left+12,r.top+76,inner*q,5),ac(),2.5f);
    iconButton(c,r.left+12,r.top+92,42,34,m.playing?10:9,[this]{media.command(0);});
    iconButton(c,r.left+58,r.top+92,34,34,8,[this]{media.command(1);});
    iconButton(c,r.left+96,r.top+92,34,34,11,[this]{media.command(2);});
    hits.push_back({content,[this]{navigate(1);}});
   }
   if(dashboardEditing){
    const float by=r.bottom-33.f;
    c.line(r.left+9,by-4,r.right-9,by-4,rgb(accent,.22f));
    button(c,r.left+9,by,28,26,L"‹",[this,id]{if(di::dashboardMoveWidget(dashboardWidgets,id,-1))saveDashboardWidgets();});
    button(c,r.left+39,by,28,26,L"›",[this,id]{if(di::dashboardMoveWidget(dashboardWidgets,id,1))saveDashboardWidgets();});
    button(c,r.left+71,by,42,26,L"Hide",[this,id]{if(di::dashboardHideWidget(dashboardWidgets,id))saveDashboardWidgets();});
    button(c,r.right-74,by,65,26,L"Replace",[this,id,index]{
     HMENU menu=CreatePopupMenu();if(!menu)return;
     for(int hidden:dashboardWidgets.hidden)AppendMenuW(menu,MF_STRING,hidden+1,di::dashboardWidgetName(hidden).c_str());
     if(dashboardWidgets.hidden.empty())AppendMenuW(menu,MF_GRAYED,0,L"Hide another tile to replace this one");
     int choice=capturePopup(menu)-1;
     if(choice>=0&&di::dashboardReplaceWidget(dashboardWidgets,index,choice))saveDashboardWidgets();
    });
   }
  }
  void dashboardCompactCard(Canvas&c,D2D1_RECT_F r,int id){
   const float x=r.left+10,y=r.top+8,w=r.right-r.left-20,h=r.bottom-r.top-16;
   styledSurface(c,r,card(),16);
   auto label=[&](const std::wstring& t){c.text(t,rect(x,y,w,18),11,muted(),true);};
   if(id==0){label(L"Local time");c.text(timefmt(L"HH:mm"),rect(x,y+19,w,std::max(24.f,h-38)),32,text(),true,true);c.text(datefmt(L"ddd, d MMM"),rect(x,r.bottom-26,w,18),10,muted(),false,true);}
   else if(id==1){
    label(datefmt(L"MMMM yyyy"));SYSTEMTIME st{};GetLocalTime(&st);std::tm tm{};tm.tm_year=st.wYear-1900;tm.tm_mon=st.wMonth-1;tm.tm_mday=st.wDay-(st.wDayOfWeek+6)%7;tm.tm_isdst=-1;
    const wchar_t* ds[]={L"M",L"T",L"W",L"T",L"F",L"S",L"S"};const float dw=w/7.f;
    for(int i=0;i<7;++i){auto d=tm;d.tm_mday+=i;mktime(&d);const bool today=d.tm_mday==st.wDay&&d.tm_mon==st.wMonth-1;
     c.text(ds[i],rect(x+i*dw,y+23,dw,14),9,muted(),false,true);auto day=rect(x+i*dw+2,y+39,dw-4,std::min(30.f,h-40));if(today)c.fill(day,ac(),10);c.text(std::to_wstring(d.tm_mday),day,12,today?buttonInk():text(),true,true);}
    dashboardCalendarBounds=r;hits.push_back({r,[this]{dashboardCalendar=true;dirty=true;}});
   }else if(id==2){label(L"Weather");auto ws=weather.get();const float side=std::min(36.f,w*.31f);
    dashboardWeatherArt(c,rect(x,y+20,side,32),di::dashboardWeatherCondition(ws.description),ac());
    c.text(ws.temperature,rect(x+side+4,y+21,w-side-4,30),21,ac(),true);
    c.text(ws.description,rect(x,y+h-34,w,16),10,text());c.text(ws.city.empty()?L"Set city":ws.city,rect(x,y+h-18,w,16),10,muted());
    iconButton(c,r.right-30,r.top+4,26,23,7,[this]{dashboardWeatherEdit=true;dirty=true;});
   }else if(id==3){
    dashboardTimerCard(c,r);
   }else if(id==4){
    taskContents(c,{x,y,r.right-10,r.bottom-8},false,text(),ac());
   }else if(id==6){
    dashboardRecorder(c,r);
   }else if(id==7){
    dashboardSystemCard(c,r);
   }else if(id==8){
    dashboardShortcutCard(c,r);
   }else{auto m=media.get();const float side=std::min(48.f,h),tx=x+side+8,tw=w-side-8;auto ar=rect(x,y+(h-side)/2,side,side);if(!c.picture(m.art,ar,12)){c.fill(ar,hoverCard(),12);icon(c,1,ar,ac());}hits.push_back({ar,[this]{navigate(1);}});
    c.text(m.title.empty()?L"Nothing playing":m.title,rect(tx,y,tw,17),12,text(),true);c.text(m.artist,rect(tx,y+17,tw,14),10,muted());
    const float controls=78;auto track=rect(tx,y+34,std::max(1.f,tw-controls),20);drawMusicSpectrum(c,track,coverBands,m.duration>0?float(m.now()/m.duration):0.f);if(m.duration>0)sliders.push_back({track,[this](float f){pendingSeek=f;dirty=true;},{}});
    iconButton(c,r.right-84,y+32,24,24,8,[this]{media.command(1);});iconButton(c,r.right-58,y+32,24,24,m.playing?10:9,[this]{media.command(0);},true);iconButton(c,r.right-32,y+32,24,24,11,[this]{media.command(2);});
   }
  }
  void dashboardBento(Canvas&c,float x,float&y,float w){
   const float available=cv?cv->H()-y-scroll-(footerNavigation()?footerHeight+10.f:15.f):340.f;
   // The default grid fills each column. Use the flexible layout when a tile is edited or expanded.
   if(!dashboardEditing&&!dashboardCalendar&&!dashboardWeatherEdit&&w>=570.f&&available>=329.f&&dashboardWidgets.order==di::dashboardDefaultOrder){
    const float gap=8.f,a=w*.21f,b=w*.40f-gap,d=w-a-b-2*gap;
    const float clockH=std::clamp(available*.27f,86.f,112.f),weatherH=std::clamp(available*.26f,85.f,104.f);
    const float timerH=std::clamp(available*.35f,111.f,142.f),quickH=43.f;
    const float tasksH=std::clamp(available*.44f,143.f,185.f);
    const float middle=x+a+gap,right=middle+b+gap;
    const float musicY=y+clockH+timerH+2*gap,quickY=y+available-quickH;
    const D2D1_RECT_F slots[]={
     rect(x,y,a,clockH),rect(middle,y,b,clockH),rect(x,y+clockH+gap,a,weatherH),
     rect(middle,y+clockH+gap,b,timerH),rect(right,y,d,tasksH),rect(middle,musicY,b,quickY-musicY-gap),
     rect(right,y+tasksH+gap,d,available-tasksH-gap),
     rect(x,y+clockH+weatherH+2*gap,a,available-clockH-weatherH-2*gap),rect(middle,quickY,b,quickH)
    };
    for(int i=0;i<di::dashboardWidgetCount;++i){const auto r=slots[i];
     if(i==3&&flipStart>=0){D2D1_MATRIX_3X2_F saved;c.d->GetTransform(&saved);float t=float(std::clamp((clockNow()-flipStart)/.24,0.,1.));c.d->SetTransform(D2D1::Matrix3x2F::Scale(1.f,std::max(.04f,std::abs(std::cos(t*3.14159f))),{(r.left+r.right)/2,(r.top+r.bottom)/2})*saved);dashboardCompactCard(c,r,i);c.d->SetTransform(saved);}
     else dashboardCompactCard(c,r,i);
    }y+=available;return;
   }
   const int columns=w>=560.f?2:1;
   const float gap=10.f,cw=(w-gap*(columns-1))/columns;
   float rowY=y,rowH=0;int col=0;
   if(dashboardWidgets.order.empty()){
    c.text(L"All tiles are hidden. Restore one below.",rect(x,y,w,30),12,muted(),false,true);rowY+=36;
   }
   for(size_t i=0;i<dashboardWidgets.order.size();++i){
    const int id=dashboardWidgets.order[i];
    const float h=dashboardCardHeight(id);
    auto r=rect(x+col*(cw+gap),rowY,cw,h);
    D2D1_MATRIX_3X2_F saved;c.d->GetTransform(&saved);bool flipping=flipStart>=0&&(id==3||flipFace>=0);
    if(flipping){float t=float(std::clamp((clockNow()-flipStart)/.24,0.,1.));c.d->SetTransform(D2D1::Matrix3x2F::Scale(1.f,std::max(.04f,std::abs(std::cos(t*3.14159f))),{(r.left+r.right)/2,(r.top+r.bottom)/2})*saved);}
    dashboardCard(c,r,id,static_cast<int>(i));if(flipping)c.d->SetTransform(saved);
    rowH=std::max(rowH,h);
    if(++col>=columns){col=0;rowY+=rowH+gap;rowH=0;}
   }
   if(col)rowY+=rowH+gap;
   y=rowY;
   if(dashboardEditing&&!dashboardWidgets.hidden.empty()){
    section(c,x,y,w,dashboardEditing?L"Hidden widgets · restore":L"Hidden widgets");
    for(int id:dashboardWidgets.hidden){
     button(c,x,y,w,30,L"Restore "+di::dashboardWidgetName(id),[this,id]{di::dashboardRestoreWidget(dashboardWidgets,id);saveDashboardWidgets();});y+=35;}
   }
   if(dashboardEditing){
    c.text(L"Context menu: finish editing or restore every tile.",rect(x,y,w,22),10,muted());
    y+=26;
   }else if(!dashboardWidgets.hidden.empty()){
    c.text(L"Right-click the dashboard to edit tiles.",rect(x,y,w,22),10,muted());
    y+=26;
   }
  }
  void dashboardTimersFace(Canvas&c,float x,float&y,float w){
   button(c,x,y,110,30,L"‹ Dashboard",[this]{beginDashboardFlip(di::DashboardHome,-1);});
   c.text(L"Timers",rect(x+122,y,w-122,30),18,ac(),true);
   y+=40;
   timerPanel(c,x,y,w);
  }
  void dashboardPanel(Canvas&c,float x,float&y,float w){
   if(profileEditing){home(c,x,y,w);return;}
   if(dashboardFace==di::DashboardTimers){dashboardTimersFace(c,x,y,w);return;}
   const float top=y;dashboardHeader(c,x,y,w,false);dashboardBento(c,x,y,w);
   if(dashboardPopover)dashboardPersonalize(c,x,top+38.f,w);
  }
