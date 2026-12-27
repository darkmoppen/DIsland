 // Compiled only in the temporary audit copy.
 int auditBattery=-1;
 bool auditFeed=false;
 std::wstring auditBackdrop;
 BOOL auditPower(SYSTEM_POWER_STATUS* result){
  if(auditBattery<0)return GetSystemPowerStatus(result);
  *result={};
  result->BatteryLifePercent=auditBattery==3?255:auditBattery==2?100:64;
  result->ACLineStatus=auditBattery==1||auditBattery==2;
  result->BatteryFlag=auditBattery==3?255:auditBattery==1?8:0;
  return TRUE;
 }
 void auditSeed(){
  tasks.clear();tasks.add(L"Review the clock spacing");
  tasks.add(L"Check the Shelf filters");tasks.add(L"Compare the layout");
  tasks.toggle(tasks.items()[0].id);
  clipHistory.setEnabled(true);clipHistory.setRichEnabled(true);
  clipHistory.remember(di::ClipItem::fromText(L"Disland audit sample text"));
  clipHistory.remember(di::ClipItem::fromText(L"https://example.com/disland-audit"));
  clipHistory.remember(di::ClipItem::fromText(L"#B9E5CC"));
  clipHistory.remember(di::ClipItem::fromText(L"int example = 42;\nreturn example;"));
  const auto root=std::filesystem::path(cfg.path).parent_path();
  const auto captures=root/L"recordings";
  std::filesystem::create_directories(captures);
  for(const auto* name:{L"DIsland-20261218-102203-020.mp4",L"DIsland-20261219-125302-010.mp4",L"DIsland-20261219-132840-002.mp4"}){
   std::ofstream sample(captures/name,std::ios::binary);sample.put('x');
  }
  for(const auto* name:{L"Sample photo.png",L"Sample notes.txt"}){
   const auto path=(root/name).wstring();
   shelfEntries.push_back({path,di::shelfKind(path,false)});
  }
  clipHistory.remember(di::ClipItem::fromFiles({(root/L"Sample notes.txt").wstring()}));
  ++clipEpoch;refreshShelfFiles();refreshClipboardFiles();
 }
 void auditMedia(int mode){
  MediaState sample;
  if(mode){
   sample.title=L"After the Rain";sample.artist=L"Disland Audit";sample.album=L"Nightfall";
   sample.art=cfg.get(L"photo");sample.status=L"Synchronized fixture lyrics";
   sample.duration=120;sample.playing=mode==2;sample.pos=11;
   sample.shuffleSupported=sample.repeatSupported=true;
   sample.timed=std::make_shared<const std::vector<di::Line>>(std::vector<di::Line>{
    {0,L"Lights across the avenue"},{8,L"Soft as rain against the glass",{{8,0},{9,5},{10,8},{11,13},{12,21},{13,25}}},
    {16,L"Follow where the colours move"},{24,L"Let the quiet moment pass"}});
  }
  media.auditState(std::move(sample));
 }
 void auditDump(){
  std::ofstream out(std::filesystem::path(cfg.path).parent_path()/L"audit.tsv",std::ios::binary|std::ios::trunc);
  out.imbue(std::locale::classic());
  const auto state=[&](const char* key,auto value){out<<"state\t"<<key<<'\t'<<value<<'\n';};
  state("page",page);state("expanded",expanded);state("quick",quickOpen);
  state("morph",morphElapsed);state("settings",static_cast<int>(settingsGroup));
  state("main-scroll",scroll);state("main-max",maxScroll);
  state("settings-scroll",settingsScroll);state("settings-max",settingsScrollMax);
  state("tasks",tasks.size());state("completed",tasks.completed());state("filter",shelfFilter);
  state("timer-mode",timerMode);state("focus-running",focusClock.running);
  state("widget-timer-mode",focusWidgetMode);
  state("countdown-running",timerClock.running);state("stopwatch-running",stopwatchClock.running);
  state("laps",laps.size());state("focus-seconds",configuredDuration(0));
  state("full-music",fullMusic);state("clock-view",clockMusic);state("full-karaoke",fullKaraoke);state("cd-view",cdMusic);state("music-hud",hudPainted);state("calc-help",calcHelp);
  state("visual-rows",visualRows.size());
  state("visual-position",visualCentered?1:visualTop?0:2);
  state("visual-align",visualAlign);state("visual-context",visualContext);
  state("calculator-result",calcResult.ok?calcResult.value:-1.);
  state("mode",int(colorMode));state("light",light());state("windows-light",systemLight);
  state("wallpaper-light",brightWallpaper);state("sample-failed",wallpaperReadFailed);
  const unsigned panel=colors().panel;
  state("blue-panel",(panel&255)>(panel>>16)+20&&((panel>>8)&255)<(panel&255));
  state("material",material);state("panel-only",panelOnly());state("bottom",configuredBottom());
  state("reduce-motion",musicPrefs.reducedMotion);
  const auto current=media.get();
  state("playing",current.playing);state("shuffle",current.shuffle);state("repeat",current.repeatMode);
  state("dashboard-face",dashboardFace);state("system-style",dashboardSystemStyle);
  state("recording-history",recordingHistory.size());
  state("dashboard-popover",dashboardPopover);state("karaoke",karaokeOpen);
  state("hidden",manualHidden);state("nav-only",navOnly);state("control-view",controlView);
  state("alerts",dislandNotifications.size());state("boost-dialog",boostDialog);state("boost-list",showBoostApps);
  state("centered",centerPanels);state("layout",layout);state("edit-task",editKey==L"newTask");
  state("edit-wifi",editKey==L"wifiPassword");state("recorder-setup",recorderSetupOpen);
  state("recorder-active",recorder.auditRender);
  const auto surface=[&](std::string id,HWND window,Canvas* canvas,RECT area,int ox,int oy,
                         const std::vector<Hit>* buttons,const std::vector<SlideHit>* tracks){
   if(!window||!IsWindowVisible(window)||IsIconic(window))return;
   POINT origin{};ClientToScreen(window,&origin);
   const auto width=area.right-area.left,height=area.bottom-area.top;
   if(width<2||height<2)return;
   out<<"window\t"<<id<<'\t'<<reinterpret_cast<UINT_PTR>(window)<<'\t'
      <<origin.x+area.left<<'\t'<<origin.y+area.top<<'\t'<<width<<'\t'<<height<<'\n';
   if(!canvas)return;
   const float dpi=canvas->dpi/96.f;
   const auto row=[&](const char* type,auto bounds,const std::wstring& label){
    const int x=std::max(static_cast<int>(area.left),ox+static_cast<int>(std::floor(bounds.left*dpi)));
    const int y=std::max(static_cast<int>(area.top),oy+static_cast<int>(std::floor(bounds.top*dpi)));
    const int right=std::min(static_cast<int>(area.right),ox+static_cast<int>(std::ceil(bounds.right*dpi)));
    const int bottom=std::min(static_cast<int>(area.bottom),oy+static_cast<int>(std::ceil(bounds.bottom*dpi)));
    if(right-x<2||bottom-y<2)return;
    auto clean=label;
    for(auto& ch:clean)if(ch==L'\t'||ch==L'\n'||ch==L'\r')ch=L' ';
    out<<type<<'\t'<<id<<'\t'<<x<<'\t'<<y<<'\t'<<right<<'\t'<<bottom<<'\t'<<utf8(clean)<<'\n';
   };
   for(const auto& [title,bounds]:canvas->auditLabels)row("label",bounds,title);
   if(buttons)for(const auto& hit:*buttons)if(hit.r.right>hit.r.left&&hit.r.bottom>hit.r.top){
    row("button",hit.r,hit.hint);
    if(!hit.hint.empty())row("label",hit.r,hit.hint);
   }
   if(tracks)for(const auto& slider:*tracks)if(slider.r.right>slider.r.left&&slider.r.bottom>slider.r.top)row("slider",slider.r,L"");
  };
  const auto client=[&](auto id,HWND window,Canvas* canvas,const std::vector<Hit>* buttons,const std::vector<SlideHit>* tracks){
   if(!window)return;RECT r{};GetClientRect(window,&r);surface(id,window,canvas,r,0,0,buttons,tracks);
  };
  const auto bounds=viewport();
  surface("main",hwnd,cv.get(),RECT{bounds.left,bounds.top,bounds.right,bounds.bottom},originX(),originY(),&hits,&sliders);
  client("calc",calcWindow,nullptr,nullptr,nullptr);
  client("settings",settingsWindow,settingsCanvas.get(),&settingsHits,&settingsSliders);
  client("side",notificationSide,notificationCanvas.get(),&sideHits,&sideSliders);
  for(const auto& w:widgets)client("widget-"+std::to_string(w->kind),w->h,w->c.get(),nullptr,nullptr);
 }
 LRESULT auditCommand(WPARAM op,LPARAM raw){
  const int n=static_cast<int>(raw);
  switch(op){
   case 1:auditDump();return 1;
   case 2:if(settingsWindow)ShowWindow(settingsWindow,SW_HIDE);navigate(n);break;
   case 3:collapse(true);break;
   case 4:
    if(n>=0&&n<typeCount&&types[n]){widgetSelected=n;widgetEditing=true;scroll=wantedScroll=0;openSettingsWindow();settingsGroup=WidgetSettings;}
    else if(n>=20&&n<29){widgetEditing=false;openSettingsWindow();settingsGroup=static_cast<SettingsGroup>(n-20);}
    if(settingsWindow)InvalidateRect(settingsWindow,nullptr,FALSE);
    break;
   case 5:if(settingsWindow){settingsScroll=std::clamp(float(n),0.f,settingsScrollMax);InvalidateRect(settingsWindow,nullptr,FALSE);}break;
   case 6:scroll=wantedScroll=std::clamp(float(n),0.f,maxScroll);break;
   case 7:
    for(int i=0;i<typeCount;++i)cfg.put((L"widget"+std::to_wstring(i)).c_str(),i==n);
    syncWidgets();
    for(auto& w:widgets)
     SetWindowPos(w->h,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW);
    break;
   case 8:auditBattery=n;break;
   case 9:auditMedia(n);break;
   case 10:
    auditFeed=true;
    cfg.put(L"visualizerStyle",n%5);cfg.put(L"visualizerLyrics",n>=5);cfg.put(L"visualizerCentered",n<10);
    cfg.put(L"visualTop",n>=15);cfg.put(L"visualAlign",0);cfg.put(L"visualContext",0);break;
   case 11:cfg.put(L"focusWidgetStyle",n);break;
   case 13:startQuickActions();break;
   case 14:
    if(n==1)dislandNotifications={L"Focus timer finished",L"Recording saved (fixture)"};
    else if(n==0)dislandNotifications.clear();
    openNotificationSide();break;
   case 15:if(n>=0&&n<=2){navigate(8);controlView=n;scroll=wantedScroll=0;}break;
   case 16:recorder.auditRender=n==1||n==2;recorder.stopping=n==2;recorder.message=n==3?L"Fixture: FFmpeg unavailable":L"Ready";break;
   case 17:animations=n!=0;musicPrefs.reducedMotion=n==0;break;
   case 18:
    if(n==0)cfg.put(L"panelOnly",0);
    else cfg.put(L"panelOnly",1);
    cfg.put(L"bottom",n==2);geometry();break;
   case 19:cfg.put(L"dayClockSpacing",n);break;
   case 20:
    if(n==0)auditSeed();
    else if(n==1)setShelfSearch(L"Sample");
    else if(n==2){tasks.clear();shelfEntries.clear();clipHistory.clear();refreshShelfFiles();refreshClipboardFiles();}
    else setShelfSearch(L"");
    break;
   case 21:
    focusClock.reset();
    if(n>0){focusClock.accumulated=65.;if(n==1)focusClock.toggle(clockNow(),configuredDuration(0));}break;
   case 22:manualHidden=false;hidden=false;updateVisibility();break;
   case 23:if(n>=0&&n<=2){timerMode=n;focusWidgetMode=n;}break;
   case 24:if(settingsWindow)ShowWindow(settingsWindow,SW_HIDE);break;
   case 25:if(n==0)refreshIdleGeometry();else showNavigation();break;
   case 26:controlService.auditDeviceMode=n;break;
   case 27:
    if(n==0){if(calcWindow)hideCalculator(true);break;}
    if(!calcWindow||!IsWindowVisible(calcWindow))SendMessageW(hwnd,WM_HOTKEY,4,0);
    if(!calcEdit)return 0;
    SetWindowTextW(calcEdit,n==3?L"sqrt(pow(3,2)+pow(4,2))":n==1?L"5 ft in inches":L"18% of 1250");
    if(n==3&&!calcHelp)toggleCalcHelp();break;
   case 28:if(fullMusic)setFullMusic(false);break;
   case 29:{
    const auto root=std::filesystem::path(cfg.path).parent_path();
    auditBackdrop=n==0?std::wstring{}:(root/(n==1?L"Light sky.png":L"Deep sea.png")).wstring();
    wallpaperChanged();break;
   }
   default:return 0;
  }
  sceneReady=false;dirty=true;
  for(auto& w:widgets)if(IsWindowVisible(w->h))drawWidget(*w);
  return 1;
 }
