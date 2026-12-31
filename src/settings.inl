 enum SettingsGroup { LookSettings, LayoutSettings, ShortcutSettings, MusicSettings, WallpaperSettings, UpdateSettings, WidgetSettings, ControlSettings, KaraokeSettings };
 void settingsNavigation(Canvas&c,float x,float&y,float w,bool rail=false){
  section(c,x,y,w,L"Settings");
  constexpr std::pair<SettingsGroup,const wchar_t*> groups[]={
   {LookSettings,L"Appearance"},{LayoutSettings,L"Layout"},{ShortcutSettings,L"Shortcuts"},
   {MusicSettings,L"Music Player"},{KaraokeSettings,L"Karaoke"},{WallpaperSettings,L"Wallpaper"},{UpdateSettings,L"Updates"},
   {WidgetSettings,L"Widgets"},{ControlSettings,L"Controls"}
  };
  if(rail){
   constexpr int glyphs[]={28,4,21,1,2,3,15,19,5};
   for(int i=0;i<int(std::size(groups));++i){
    const auto [group,label]=groups[i];
    auto row=rect(x,y+i*36,w,33);
    const bool selected=settingsGroup==group;
    if(selected||hover(row))styledSurface(c,row,selected?ac():hoverCard(),10);
    icon(c,glyphs[i],rect(x+6,row.top,27,34),selected?buttonInk():ac());
    c.text(label,rect(x+39,row.top,w-44,34),12,selected?buttonInk():text(),selected);
    hits.push_back({row,[this,group]{
     endEdit(true);settingsGroup=group;focusIndex=-1;scroll=wantedScroll=0;sceneReady=false;
    }});
   }
   return;
  }
  const float cell=w/3;
  for(int i=0;i<static_cast<int>(std::size(groups));++i){
   const auto [group,label]=groups[i];
   button(c,x+(i%3)*cell,y+(i/3)*34,cell-4,30,label,[this,group]{
    endEdit(true);settingsGroup=group;focusIndex=-1;scroll=wantedScroll=0;sceneReady=false;
   },settingsGroup==group);
  }
  y+=107;
 }
 void appearanceSettings(Canvas& c,float x,float&y,float w){
  if(colorMode==di::CustomMode){
   const wchar_t* parts[]={L"Panel",L"Cards",L"Accent",L"Text"};
   section(c,x,y,w,L"Custom colors");
   for(int i=0;i<4;i++)button(c,x+i*(w+4)/4,y,(w+4)/4-4,31,parts[i],[this,i]{customPart=i;dirty=true;},customPart==i);
   y+=37;customValue=customColor(customPart);
   colorPicker(c,x,y,w,customKeys[customPart],customValue);
   auto bg=customColor(0),fg=customColor(3);
   if(di::contrastInk(bg)==di::contrastInk(fg)){
    c.text(L"Low contrast between text and panel",rect(x,y,w,25),12,rgb(di::contrastInk(bg)));y+=30;
   }
  }else{
  toggle(c,x,y,w,L"Colorized",colorized(material),[this]{
   if(cfg.put(colorKeyFor(material).c_str(),!colorized(material)))repaintTheme();
  });
  toggle(c,x,y,w,L"Reduce dominant tone",reduceTone(),[this]{if(cfg.put(L"reduceTone",!reduceTone()))repaintTheme();});
  }
  appearancePreview(c,x,y,w);
  if(material==di::BrutalMaterial)return;
  section(c,x,y,w,L"Surface details");
  if(material==di::GlassMaterial)cfgSlider(c,x,y,w,L"blur",L"Wallpaper blur",14,1,30);
  refSlider(c,x,y,w,L"opacity",L"Surface strength",opacity,35,100);
  refSlider(c,x,y,w,L"radius",L"Corner radius",radius,8,38);

 }
 void layoutSettings(Canvas&c,float x,float&y,float w){
  section(c,x,y,w,L"Placement");
  toggle(c,x,y,w,L"Panel only · reveal Dashboard at the screen edge",panelOnly(),[this]{
   cfg.put(L"panelOnly",!panelOnly());panelOnlyArmed=false;updateVisibility();
  });
  toggle(c,x,y,w,L"Centered floating panels",centerPanels,[this]{
   if(cfg.put(L"centeredPanels",!centerPanels)){centerPanels=!centerPanels;geometry();}
  });
  button(c,x,y,w/2-4,33,L"Island bar",[this]{if(cfg.put(L"layout",0)){layout=0;geometry();}},layout==0);
  button(c,x+w/2,y,w/2,33,L"Notch bar",[this]{if(cfg.put(L"layout",1)){layout=1;geometry();}},layout==1);y+=40;
  section(c,x,y,w,L"Dashboard");
  c.text(L"System information style",rect(x+2,y,w-4,22),12,muted());y+=25;
  button(c,x,y,w/2-4,33,L"Neofetch",[this]{if(cfg.put(L"dashboardSystemStyle",0))dashboardSystemStyle=0;},dashboardSystemStyle==0);
  button(c,x+w/2,y,w/2,33,L"Graphical",[this]{if(cfg.put(L"dashboardSystemStyle",1))dashboardSystemStyle=1;},dashboardSystemStyle==1);y+=40;
  toggle(c,x,y,w,L"Bar at bottom edge",cfg.num(L"bottom",0,0,1),[this]{
   if(cfg.put(L"bottom",1-cfg.num(L"bottom",0,0,1)))geometry();
  });
  section(c,x,y,w,L"Panel navigation");
  toggle(c,x,y,w,L"Footer navigation",navTop,[this]{navTop=!navTop;cfg.put(L"navTop",navTop);geometry();});
  toggle(c,x,y,w,L"Show panel labels",navLabels,[this]{navLabels=!navLabels;cfg.put(L"navLabels",navLabels);geometry();});
  section(c,x,y,w,L"Visibility and startup");
  toggle(c,x,y,w,L"Reveal on hover",revealOnHover,[this]{revealOnHover=!revealOnHover;cfg.put(L"revealOnHover",revealOnHover);});
  toggle(c,x,y,w,L"Show greeting instead of time",showGreeting,[this]{showGreeting=!showGreeting;cfg.put(L"showGreeting",showGreeting);geometry();});
  toggle(c,x,y,w,L"Hide when clicking outside",closeOutside,[this]{closeOutside=!closeOutside;cfg.put(L"closeOutside",closeOutside);});
  toggle(c,x,y,w,L"Hide in fullscreen",autoHide,[this]{autoHide=!autoHide;cfg.put(L"autoHide",autoHide);});
  startupToggle(c,x,y,w);
  section(c,x,y,w,L"Motion and size");
  toggle(c,x,y,w,L"Animations",animations,[this]{animations=!animations;cfg.put(L"animations",animations);geometry();});
  if(animations)refSlider(c,x,y,w,L"motion",L"Animation speed",motion,25,200);
  toggle(c,x,y,w,L"Compact content margins",cfg.num(L"compactDensity",0,0,1)!=0,[this]{cfg.put(L"compactDensity",1-cfg.num(L"compactDensity",0,0,1));});
  cfgSlider(c,x,y,w,L"panelWidth",L"Panel width (0 = auto)",0,0,1000,true);
  cfgSlider(c,x,y,w,L"panelHeight",L"Panel height (0 = auto)",0,0,1000,true);
  cfgSlider(c,x,y,w,L"gap",L"Island gap",12,4,60,true);
  cfgSlider(c,x,y,w,L"idleWidth",L"Idle width (0 = compact)",0,0,240,true);
  button(c,x,y,w,32,L"Reset automatic dimensions",[this]{cfg.put(L"panelWidth",0);cfg.put(L"panelHeight",0);cfg.put(L"idleWidth",0);geometry();});y+=38;
 }
 void shortcutSettings(Canvas&c,float x,float&y,float w){
  section(c,x,y,w,L"Keyboard");
  toggle(c,x,y,w,L"Floating calculator  ·  Alt + Enter",cfg.num(L"calculatorHotkey",1,0,1)!=0,[this]{
   if(cfg.put(L"calculatorHotkey",1-cfg.num(L"calculatorHotkey",1,0,1)))registerCalculator();
  });
  if(!calcRegistered&&cfg.num(L"calculatorHotkey",1,0,1)){
   c.text(L"Shortcut unavailable. Open Floating calculator from Quick Actions.",rect(x,y,w,26),12,muted());y+=30;
  }
  toggle(c,x,y,w,L"Scratchpad · Alt + N",cfg.num(L"notesHotkey",1,0,1)!=0,[this]{
   cfg.put(L"notesHotkey",1-cfg.num(L"notesHotkey",1,0,1));registerNotes();
  });
  if(!noteRegistered&&cfg.num(L"notesHotkey",1,0,1)){
   c.text(L"Shortcut busy · use Scratchpad in Controls",rect(x,y,w,26),12,muted());y+=30;
  }
  setting(c,x,y,w,L"Quick Actions shortcut",paletteShortcutLabel(paletteChoice),[this]{choosePaletteShortcut();});
  if(!paletteShortcutStatus.empty()){c.text(paletteShortcutStatus,rect(x,y,w,25),12,muted());y+=28;}
  c.text(L"Left / Right: switch panels. Up / Down: move focus.",rect(x,y,w,24),12,text());y+=26;
  c.text(L"Enter: activate. Space in Music: play or pause.",rect(x,y,w,24),12,text());y+=29;
  c.text(L"Ctrl + Left / Right: adjust a focused slider.",rect(x,y,w,24),12,text());y+=29;
  favoriteSettings(c,x,y,w);
 }
 int musicGroup=0;
 void musicSettings(Canvas&c,float x,float&y,float w){
  using M=di::MusicPreferences;
  toggle(c,x,y,w,L"Music apps only",cfg.num(L"musicOnly",0,0,1)!=0,[this]{
   const bool on=!cfg.num(L"musicOnly",0,0,1);
   if(cfg.put(L"musicOnly",on)){media.filterMusic(on);coverBands.fill(0);desktopBands.fill(0);dirty=true;}
  });
  c.text(L"Skip websites. Visualize only the matched music app.",rect(x+2,y,w-4,20),12,muted());y+=27;
  constexpr const wchar_t* groups[]={L"Compact Island",L"Spectrum Visualizer",L"Lyrics Appearance",L"Lyrics Animations",L"Instrumental Sections",L"Appearance & Performance"};
  for(int i=0;i<6;++i)button(c,x+(i%2)*w/2,y+(i/2)*32,w/2-4,28,groups[i],[this,i]{musicGroup=i;scroll=wantedScroll=0;dirty=true;},musicGroup==i);
  y+=99;section(c,x,y,w,groups[musicGroup]);
  auto choices=[&](const wchar_t* label,int M::*field,std::initializer_list<const wchar_t*> values){
   c.text(label,rect(x+2,y,w-4,22),12,muted());y+=24;int i=0;
   for(auto name:values){int n=i++;button(c,x+(n%2)*w/2,y+(n/2)*32,w/2-4,28,name,[this,field,n]{musicPrefs.set(cfg,field,n);dirty=true;},musicPrefs.*field==n);}y+=((i+1)/2)*32+5;
  };
  auto flag=[&](const wchar_t* name,bool M::*field){toggle(c,x,y,w,name,musicPrefs.*field,[this,field]{musicPrefs.set(cfg,field,!(musicPrefs.*field));dirty=true;});};
  auto range=[&](const wchar_t* name,int M::*field,int def,int lo,int hi){
   slider(c,x,y,w,name,musicPrefs.*field<0?def:musicPrefs.*field,lo,hi,[this,field](int v){musicPrefs.set(cfg,field,v);dirty=true;});
  };
  if(musicGroup==0){
   choices(L"Default compact mode",&M::compactMode,{L"Lyrics",L"Spectrum"});
   choices(L"Single-line treatment",&M::compactStyle,{L"Progressive Karaoke",L"Moving Word Capsule",L"Soft Editorial",L"Typewriter",L"Kinetic Word Emphasis"});
   range(L"Hover delay (ms)",&M::hoverMs,1000,250,3000);
  }else if(musicGroup==1){
   choices(L"Spectrum style",&M::spectrumStyle,{L"Elastic Bars",L"Liquid Wave",L"Filled Waveform",L"Pixel Spectrum"});
   di::SpectrumBands demo{};for(size_t i=0;i<demo.size();++i)demo[i]=.15f+.65f*std::abs(std::sin(i*.37f)*std::cos(i*.13f));
   drawMusicSpectrum(c,rect(x+12,y+8,w-24,32),demo,.58f);y+=50;
  }else if(musicGroup==2){
   choices(L"Typography and treatment",&M::preset,{L"Material Kinetic",L"Liquid Karaoke",L"Ambient Cinema",L"Poetic Editorial",L"Neon Echo",L"Retro Terminal",L"Floating Capsules"});
   toggle(c,x,y,w,L"Online synchronized lyrics",lyricOpt,[this]{lyricOpt=!lyricOpt;cfg.put(L"lyrics",lyricOpt);media.lyrics(lyricOpt);});
   button(c,x,y,w,32,L"Load synchronized .lrc for current track",[this]{loadMusicLrc();});y+=38;
  }else if(musicGroup==3){
   choices(L"Transition",&M::animation,{L"Preset Default",L"Word Lift",L"Variable Font Morph",L"Elastic Scroll",L"Waterfall",L"Focus Shift",L"Breath",L"Ink Reveal",L"Echo",L"Beat Pulse",L"Dissolve",L"None"});
   range(L"Animation intensity",&M::intensity,65,0,100);range(L"Inactive opacity",&M::inactiveOpacity,55,0,100);range(L"Inactive softness",&M::inactiveBlur,0,0,100);
   button(c,x,y,w,32,L"Restore preset treatment",[this]{musicPrefs.set(cfg,&M::animation,0);musicPrefs.set(cfg,&M::intensity,-1);musicPrefs.set(cfg,&M::inactiveOpacity,-1);musicPrefs.set(cfg,&M::inactiveBlur,-1);});y+=38;
  }else if(musicGroup==4){
   choices(L"Between timed lines",&M::instrumental,{L"Breathing Dots",L"Audio-Reactive Blob",L"Immersive Spectrum",L"Lyric Countdown"});
  }else{
   flag(L"Album-art-adaptive colours",&M::adaptive);flag(L"Ambient background effects",&M::ambient);flag(L"Audio-reactive effects",&M::audioReactive);flag(L"Reduced motion",&M::reducedMotion);
   button(c,x,y,w,32,L"Reset music presentation defaults",[this]{musicPrefs.reset(cfg);dirty=true;});y+=39;
   playbackDisplaySettings(c,x,y,w);
  }
 }
 void karaokeSettings(Canvas& c,float x,float& y,float w){
  section(c,x,y,w,L"Fullscreen karaoke");
  c.text(L"F11   Fullscreen       Tab   Layout       Esc   Back",rect(x,y,w,23),12,muted());y+=30;
  const wchar_t* layouts[]={L"Words",L"Clock",L"Lyrics",L"CD"};
  const int chosen=startingLayout();
  for(int i=0;i<4;++i)button(c,x+i*(w+6)/4,y,(w+6)/4-6,34,layouts[i],[this,i]{
   cfg.put(L"fullscreenLayout",i);dirty=true;
  },chosen==i);
  y+=43;
  auto flag=[&](const wchar_t* key,const wchar_t* label,int def=1){
   toggle(c,x,y,w,label,cfg.num(key,def,0,1)!=0,[this,key,def]{cfg.put(key,1-cfg.num(key,def,0,1));dirty=true;});
  };
  cfgSlider(c,x,y,w,L"fullscreenTimeout",L"Hide controls after idle seconds",3,1,10);
  cfgSlider(c,x,y,w,L"fullscreenScale",L"Lyric text size (%)",100,70,125);
  section(c,x,y,w,L"Edge lighting");
  auto options=[&](const wchar_t* key,int def,const wchar_t* const* labels){
   const int selected=cfg.num(key,def,0,3);
   for(int i=0;i<4;i++)button(c,x+i*(w+6)/4,y,(w+6)/4-6,34,labels[i],[this,i,key]{cfg.put(key,i);dirty=true;},selected==i);
   y+=43;
  };
  flag(L"fullscreenBorder",L"Show illuminated border");
  if(cfg.num(L"fullscreenBorder",1,0,1))cfgSlider(c,x,y,w,L"fullscreenGlow",L"Glow intensity (%)",68,0,100);
  const wchar_t* tints[]={L"Auto",L"Ice",L"Rose",L"Gold"};
  options(L"fullscreenTint",0,tints);
  section(c,x,y,w,L"Edge visualizer");
  const wchar_t* edges[]={L"Off",L"Sides",L"Bottom",L"All"};
  options(L"fullscreenEdges",1,edges);
  section(c,x,y,w,L"Album and track");
  flag(L"discSpin",L"Spin CD artwork during playback");
  flag(L"fullscreenTitle",L"Track details in Clock, Lyrics and CD");
  flag(L"fullscreenArt",L"Album backdrop in Words, Lyrics and CD");
  if(cfg.num(L"fullscreenArt",1,0,1))cfgSlider(c,x,y,w,L"fullscreenDim",L"Dim background (%)",62,40,95);
  section(c,x,y,w,L"Lyrics layout");
  const int rows=cfg.num(L"fullscreenRows",1,0,2);
  for(int i=0;i<3;++i)button(c,x+i*(w+6)/3,y,(w+6)/3-6,32,std::to_wstring(3+i*2)+L" lines",
   [this,i]{cfg.put(L"fullscreenRows",i);dirty=true;},rows==i);
  y+=39;
  cfgSlider(c,x,y,w,L"fullscreenFade",L"Surrounding line opacity (%)",48,15,85);
  button(c,x,y,w,32,L"Load timed lyrics for current track",[this]{loadMusicLrc();});y+=40;
  section(c,x,y,w,L"Clock layout");
  flag(L"fullscreen24",L"24-hour time",0);
 }
 void playbackDisplaySettings(Canvas&c,float x,float&y,float w){
  section(c,x,y,w,L"Playback display");
  toggle(c,x,y,w,L"Cover audio visualizer",cfg.num(L"visualizer",1,0,1),[this]{cfg.put(L"visualizer",1-cfg.num(L"visualizer",1,0,1));});
  button(c,x,y,w/3-4,32,L"GIF file",[this]{file(L"musicGif",gifPath);});
  button(c,x+w/3,y,w/3-4,32,L"GIF folder",[this]{musicGifFolder();});
  button(c,x+2*w/3,y,w/3,32,L"Remove GIF",[this]{if(cfg.put(L"musicGif",L"")){gifPath.clear();gifChoice={};gif.reset();}});y+=38;
  c.text(gifPath.empty()?L"No GIF selected":gifPath,rect(x,y,w,22),11,muted());y+=25;
  section(c,x,y,w,L"Progress style");
  const wchar_t* styles[]={L"Wave",L"Flat",L"Segmented",L"Capsule"};constexpr int ids[]={0,2,3,4};
  for(int i=0;i<4;++i){
   const int id=ids[i];
   button(c,x+(i%2)*w/2,y+(i/2)*35,w/2-4,31,styles[i],[this,id]{style=id;cfg.put(L"style",id);},style==id);
  }
  y+=78;
  if(style==0){
   refSlider(c,x,y,w,L"amp",L"Wave height",amp,0,14);
   refSlider(c,x,y,w,L"wavelength",L"Wave length",wavelength,12,80);
   refSlider(c,x,y,w,L"speed",L"Wave speed",speed,0,250);
  }
  refSlider(c,x,y,w,L"stroke",L"Line thickness",stroke,1,12);
 }
 void resetTransitions(){
  for(auto key:{L"wallTransition",L"transitionMs",L"wallFPS",L"wallOrigin",L"wallX",L"wallY",L"wallAngle",L"wallSoft",
                L"wallEase",L"wallX1",L"wallY1",L"wallX2",L"wallY2",L"wallAmplitude",L"wallFrequency",L"wallSliders",L"wallSync"})cfg.reset(key);
  dirty=true;
 }
 void wallpaperSettings(Canvas&c,float x,float&y,float w){
  section(c,x,y,w,L"Wallpaper library");
  button(c,x,y,w,32,L"Choose library folder",[this]{root();});y+=38;
  const wchar_t* modes[]={L"Center",L"Tile",L"Stretch",L"Fit",L"Fill",L"Span"};
  setting(c,x,y,w,L"Wallpaper fit",modes[wallMode],[this]{wallMode=(wallMode+1)%6;cfg.put(L"wallMode",wallMode);});
  slider(c,x,y,w,L"Shuffle minutes (0 = off)",cfg.num(L"wallMinutes",0,0,1440),0,1440,[this](int v){
   cfg.put(L"wallMinutes",v);scheduleWallpaper();dirty=true;
  });
  section(c,x,y,w,L"Transitions");
  setting(c,x,y,w,L"Transition",di::transitionNames[transition()],[this]{selectTransition(di::nextTransition(transition()));});
  int fx=transition();
  if(fx){
   auto cycle=[&](const wchar_t* key,const wchar_t* label,int def,std::initializer_list<const wchar_t*> choices){
    int n=int(choices.size()),i=cfg.num(key,def,0,n-1);
    setting(c,x,y,w,label,choices.begin()[i],[this,key,i,n]{cfg.put(key,(i+1)%n);dirty=true;});
   };
   cfgSlider(c,x,y,w,L"transitionMs",L"Duration (ms)",1200,100,5000);
   cycle(L"wallFPS",L"FPS",0,{L"Auto",L"30",L"60",L"90",L"120",L"144"});
   cycle(L"wallEase",L"Easing",2,{L"Linear",L"Ease In",L"Ease Out",L"Ease In-Out",L"Custom B\u00e9zier"});
   if(cfg.num(L"wallEase",2,0,4)==4){
    cfgSlider(c,x,y,w,L"wallX1",L"X1 (%)",25,0,100);cfgSlider(c,x,y,w,L"wallY1",L"Y1 (%)",10,0,100);
    cfgSlider(c,x,y,w,L"wallX2",L"X2 (%)",25,0,100);cfgSlider(c,x,y,w,L"wallY2",L"Y2 (%)",100,0,100);
   }
   if(fx==1||fx==3||fx==9||fx==5){
    cycle(L"wallOrigin",L"Origin",0,{L"Center",L"Cursor",L"Notch",L"Custom",L"Random"});
    if(cfg.num(L"wallOrigin",0,0,4)==3){
     cfgSlider(c,x,y,w,L"wallX",L"Origin X (%)",50,0,100);cfgSlider(c,x,y,w,L"wallY",L"Origin Y (%)",50,0,100);
    }
   }
   if(fx==4||fx==5||fx==7||fx==8)cfgSlider(c,x,y,w,L"wallAngle",fx==7?L"Angle (nearest 90 degrees)":L"Angle (degrees)",30,0,360);
   if(fx!=6)cfgSlider(c,x,y,w,L"wallSoft",L"Edge softness (%)",5,0,100);
   if(fx==2||fx==5){
    cfgSlider(c,x,y,w,L"wallAmplitude",L"Wave amplitude (%)",8,0,50);
    cfgSlider(c,x,y,w,L"wallFrequency",L"Wave frequency",3,1,16);
   }
   if(fx==4||fx==5)cfgSlider(c,x,y,w,L"wallSliders",L"Slider count",12,2,64);
   if(fx!=6)cycle(L"wallSync",L"Multi-monitor",0,{L"Independent",L"Synchronized"});
   button(c,x,y,w,30,L"Preview selected wallpaper",[this]{apply(true);});y+=38;
  }
  button(c,x,y,w,30,L"Reset transitions",[this]{resetTransitions();});y+=38;

  section(c,x,y,w,L"Live wallpaper");
  playerPicker(c,x,y,w);
  if(playerChoice!=2){
   button(c,x,y,w,32,L"Locate Frame Rust…",[this]{
    auto path=choose();if(path.empty())return;
    auto worker=di::components::workerPath(path);
    if(worker.empty()){di::notice(setupOwner(),L"Choose frame-rust.exe or frame-tools.exe from a complete installation.",L"Frame Rust",MB_OK);return;}
    frameExe=worker.wstring();cfg.put(L"frameExe",frameExe);choosePlayer(1);
   });y+=38;
   if(playerChoice==1){
    frameControls(c,x,y,w);
    cfgSlider(c,x,y,w,L"frameVolume",L"Volume on next playback",50,1,100);
    c.text(L"Audio changes restart the video.",rect(x,y,w,24),12,muted());y+=28;
   }
  }
  if(playerChoice!=1){
  button(c,x,y,w,32,L"Connect Lively executable",[this]{file(L"lively",lively);if(!lively.empty())choosePlayer(2);});y+=38;
  const auto library=cfg.get(L"livelyLibrary");
  setting(c,x,y,w,L"Lively library",library.empty()?L"Detect automatically":library,[this]{
   auto dir=choose(true);if(!dir.empty())cfg.put(L"livelyLibrary",dir);
  });
  if(!library.empty()){button(c,x,y,w,30,L"Restore automatic detection",[this]{cfg.put(L"livelyLibrary",L"");});y+=36;}
  if(!lively.empty()){
   button(c,x,y,w/2-4,32,wallpaperVolume.muted?L"Unmute wallpapers":L"Mute wallpapers",
    [this]{toggleWallpaperMute();},wallpaperVolume.muted);
   button(c,x+w/2,y,w/2,32,L"Lively settings",[this]{launch(lively,L"app --showApp true");});y+=38;
   const auto info=volumeMessage.empty()?L"Applies to all Lively wallpapers":volumeMessage;
   c.text(info,rect(x,y,w,22),12,muted());y+=26;
  }
  }
  button(c,x,y,w,32,L"Test video decoder",[this]{auto p=choose();if(!p.empty())preview.open(p);});y+=38;
 }
 unsigned long long componentCheck=0;
 void componentSettings(Canvas& c,float x,float& y,float w){
  section(c,x,y,w,L"Optional components");
  if(missingFonts()){button(c,x,y,w,32,L"Download missing clock fonts",[this]{offerFonts(false);});y+=38;}
  if(componentCheck!=cfg.revision){
   detectPlayers();recordingExe=di::components::detect(Component::FFmpeg,recordingExe);
   componentCheck=cfg.revision;
  }
  auto row=[&](Component kind,const wchar_t* title,std::wstring& path){
   const bool found=!path.empty();
   setting(c,x,y,w,title,found?L"Show in folder":L"Install…",[this,kind,found]{
    auto& target=kind==Component::Frame?frameExe:kind==Component::Lively?lively:recordingExe;
    if(found&&di::components::present(target)){
     const auto dir=std::filesystem::path(target).parent_path();
     ShellExecuteW(setupOwner(),L"open",dir.c_str(),nullptr,nullptr,SW_SHOWNORMAL);
    }else provision(kind,target);
    componentCheck=0;redrawComponents();
   });
  };
  row(Component::Frame,L"Frame Rust",frameExe);
  row(Component::Lively,L"Lively Wallpaper",lively);
  row(Component::FFmpeg,L"FFmpeg",recordingExe);
  button(c,x,y,w,32,L"Check again",[this]{componentCheck=0;redrawComponents();});y+=40;
 }
 void resetButton(Canvas& c,float x,float& y,float w,int group){
  button(c,x,y,w,32,L"Reset panel",[this,group]{
   endEdit(true);
   bool ok=true;
   auto remove=[&](const std::wstring& key){if(!cfg.reset(key))ok=false;};
   auto clear=[&](std::initializer_list<const wchar_t*> keys){for(auto k:keys)remove(k);};
   switch(group){
    case LayoutSettings:
     clear({L"layout",L"centeredPanels",L"panelOnly",L"dashboardSystemStyle",L"bottom",L"navTop",L"navLabels",L"revealOnHover",L"showGreeting",L"closeOutside",L"autoHide",L"animations",L"motion",L"compactDensity",L"panelWidth",L"panelHeight",L"gap",L"idleWidth"});
     if(signIn==di::StartupState::On){
      if(FAILED(di::setStartup(signInFolder,signInExecutable,false)))ok=false;
      signIn=di::startupState(signInFolder,signInExecutable);
     }
     readLayout();dashboardSystemStyle=cfg.num(L"dashboardSystemStyle",0,0,1);
     panelOnlyArmed=false;updateVisibility();break;
    case ShortcutSettings:
     clear({L"calculatorHotkey",L"notesHotkey",L"paletteShortcut",L"startToday"});
     for(int i=0;i<5;i++)remove(L"favorite"+std::to_wstring(i));
     navOrder=configuredFavorites();registerCalculator();registerNotes();registerPaletteShortcut(cfg.num(L"paletteShortcut",0,0,3),false);break;
    case ControlSettings:
     clear({L"showPicker",L"showGame",L"showBoost",L"showAlerts",L"showAlarms"});boostDialog=alarmView=false;break;
    case KaraokeSettings:
     clear({L"discSpin",L"musicClock",L"fullscreenLayout",L"fullscreenTimeout",L"fullscreenScale",L"fullscreenBorder",L"fullscreenGlow",L"fullscreenTint",L"fullscreenEdges",L"fullscreenTitle",L"fullscreenArt",L"fullscreenDim",L"fullscreenRows",L"fullscreenFade",L"fullscreen24"});break;
    case MusicSettings:
     remove(L"musicOnly");media.filterMusic(cfg.num(L"musicOnly",0,0,1)!=0);
     switch(musicGroup){
      case 0:clear({L"musicCompactMode",L"musicCompactStyle",L"musicHoverMs"});break;
      case 1:remove(L"musicSpectrum");break;
      case 2:clear({L"musicLyricPreset",L"lyrics"});readLyrics();break;
      case 3:clear({L"musicAnimation",L"musicIntensity",L"musicInactiveOpacity",L"musicInactiveBlur"});break;
      case 4:remove(L"musicInstrumental");break;
      default:clear({L"musicAdaptive",L"musicAmbient",L"musicAudioReactive",L"musicReducedMotion",L"visualizer",L"musicGif",L"style",L"amp",L"wavelength",L"speed",L"stroke"});
       readPlayback();gifChoice={};gif.reset();break;
     }
     musicPrefs.load(cfg);break;
    case WallpaperSettings:
     if(wallpaperVolume.muted)toggleWallpaperMute();
     clearFrame();
     clear({L"wallRoot",L"wallMode",L"wallMinutes",L"videoPlayer",L"frameExe",L"frameVolume",L"frameMuted",L"framePath",L"lively",L"livelyLibrary",L"livelyMuted",L"livelyRestoreVolume"});
     readWallpaper();frameExe.clear();playerChoice=0;frameMuted=true;wallpaperVolume={};refreshWall();break;
    case WidgetSettings:
     for(int i:widgetIds){
      if(widgetEditing&&i!=widgetSelected)continue;
      std::wstring prefix=L"widget"+std::to_wstring(i);
      remove(prefix);
      for(auto suffix:{L"W",L"H",L"X",L"Y",L"Opacity",L"Lock",L"Material",L"Radius"}){
       remove(prefix+suffix);if(i<2)remove(L"brushClock"+std::to_wstring(i)+suffix);if(i==1)remove(std::wstring(L"splitClock")+suffix);
      }
      if(i<2){
       if(i==0||clockVariant(i)>=2){
        clear({L"clockColor",L"dayClockSpacing",L"clockTimeScale",L"clockSize",L"clockSpacing",L"24h"});readDay();
       }
       if(i==1||clockVariant(i)<2)clear({L"clock24",L"clockDate",L"splitClock24",L"splitClockDate"});
       if(i==1)clear({L"clockVariant1",L"clockFace"});else remove(L"clockVariant0");
      }
      switch(i){
       case 0:case 1:break;

       case 2:remove(L"systemStorage");break;
       case 3:remove(L"calendarMonday");break;
       case 4:remove(L"chargeMotion");break;
       case 6:remove(L"photo");photo.clear();break;
       case 7:remove(L"focusWidgetStyle");break;
       case 8:remove(L"taskPending");break;
       case 9:clear({L"weatherDetail",L"weatherCity"});weatherCity.clear();weather.set(weatherCity);break;
       case 10:clear({L"visualCircle",L"visualAngle",L"visualRadius",L"visualEdge",L"visualFull",L"visualizerStyle",L"visualizerLyrics",L"visualizerCentered",L"visualCenterSize",L"visualSize",L"visualNeighbors",L"visualContext",L"visualAlign",L"visualTop",L"visualInset",L"visualShade",L"lyrics"});readLyrics();break;
      }
     }
     syncWidgets();break;
    case UpdateSettings:componentCheck=0;break;
    default:
     for(auto choice:di::materialChoices)remove(colorKeyFor(choice.id));
     for(auto key:customKeys)remove(key);
     clear({L"reduceTone",L"material",L"colorMode",L"blur",L"radius",L"opacity"});
     readAppearance();material=di::DefaultMaterial;colorMode=di::colorModeForSaved(-1,material);wallpaperChanged();refreshGlass();repaintTheme();break;
   }
   if(!ok)di::notice(setupOwner(),L"Some settings could not be reset.",L"DIsland",MB_OK);
   scroll=wantedScroll=0;focusIndex=-1;dirty=true;sceneReady=false;geometry();
   if(settingsWindow)InvalidateRect(settingsWindow,nullptr,FALSE);
  });y+=40;
 }
 void settings(Canvas&c,float x,float&y,float w){
  if(settingsGroup!=WidgetSettings)resetButton(c,x,y,w,settingsGroup);
  switch(settingsGroup){
   case LayoutSettings:layoutSettings(c,x,y,w);break;
   case ShortcutSettings:shortcutSettings(c,x,y,w);break;
   case MusicSettings:musicSettings(c,x,y,w);break;
   case KaraokeSettings:karaokeSettings(c,x,y,w);break;
   case WallpaperSettings:wallpaperSettings(c,x,y,w);break;
   case WidgetSettings:widgetsPage(c,x,y,w);break;
   case ControlSettings:controlsSettings(c,x,y,w);break;
   case UpdateSettings:
    section(c,x,y,w,L"DIsland " DISLAND_VERSION_W);
    button(c,x,y,w,32,L"Check for updates",[this]{updates.check(cfg,true);dirty=true;});y+=39;
    c.text(updates.status,rect(x,y,w,50),12,muted());y+=54;
    componentSettings(c,x,y,w);break;
   default:appearanceSettings(c,x,y,w);break;
  }
 }
