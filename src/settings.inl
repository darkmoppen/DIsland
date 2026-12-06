 enum SettingsGroup { LookSettings, LayoutSettings, ShortcutSettings, MusicSettings, WallpaperSettings, UpdateSettings };
 void settingsNavigation(Canvas&c,float x,float&y,float w){
  section(c,x,y,w,L"Settings");
  constexpr std::pair<SettingsGroup,const wchar_t*> groups[]={
   {LookSettings,L"Appearance"},{LayoutSettings,L"Layout"},{ShortcutSettings,L"Shortcuts"},
   {MusicSettings,L"Music Player"},{WallpaperSettings,L"Wallpaper"},{UpdateSettings,L"Updates"}
  };
  const float cell=w/3;
  for(int i=0;i<static_cast<int>(std::size(groups));++i){
   const auto [group,label]=groups[i];
   button(c,x+(i%3)*cell,y+(i/3)*34,cell-4,30,label,[this,group]{
    endEdit(true);settingsGroup=group;focusIndex=-1;scroll=wantedScroll=0;sceneReady=false;
   },settingsGroup==group);
  }
  y+=73;
 }
 void appearanceSettings(Canvas& c,float x,float&y,float w){
  appearancePreview(c,x,y,w);
  section(c,x,y,w,L"Color source");
  const wchar_t* sources[]={L"Manual accent",L"Wallpaper accent",L"Album art accent",L"Wallpaper palette"};
  for(int i=0;i<4;++i)button(c,x+(i%2)*w/2,y+(i/2)*34,w/2-4,30,sources[i],[this,i]{setColorSource(i);},colorSource==i);
  y+=73;
  if(colorSource==0)colorPicker(c,x,y,w,L"accent",manualAccent);
  section(c,x,y,w,L"Surface details");
  if(material==di::GlassMaterial)cfgSlider(c,x,y,w,L"blur",L"Wallpaper blur",8,1,30);
  refSlider(c,x,y,w,L"opacity",L"Surface strength",opacity,35,100);
  refSlider(c,x,y,w,L"radius",L"Corner radius",radius,8,38);
  appearancePresets(c,x,y,w);
 }
 void layoutSettings(Canvas&c,float x,float&y,float w){
  section(c,x,y,w,L"Placement");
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
 void playbackDisplaySettings(Canvas&c,float x,float&y,float w){
  section(c,x,y,w,L"Playback display");
  toggle(c,x,y,w,L"Cover audio visualizer",cfg.num(L"visualizer",1,0,1),[this]{cfg.put(L"visualizer",1-cfg.num(L"visualizer",1,0,1));});
  button(c,x,y,w/3-4,32,L"GIF file",[this]{file(L"musicGif",gifPath);});
  button(c,x+w/3,y,w/3-4,32,L"GIF folder",[this]{musicGifFolder();});
  button(c,x+2*w/3,y,w/3,32,L"Remove GIF",[this]{if(cfg.put(L"musicGif",L"")){gifPath.clear();gifChoice={};gif.reset();}});y+=38;
  c.text(gifPath.empty()?L"No GIF selected":gifPath,rect(x,y,w,22),11,muted());y+=25;
  section(c,x,y,w,L"Lyrics");
  toggle(c,x,y,w,L"Online synchronized lyrics",lyricOpt,[this]{lyricOpt=!lyricOpt;cfg.put(L"lyrics",lyricOpt);media.lyrics(lyricOpt);});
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
 void wallpaperSettings(Canvas&c,float x,float&y,float w){
  section(c,x,y,w,L"Wallpaper library");
  button(c,x,y,w,32,L"Choose library folder",[this]{root();});y+=38;
  const wchar_t* modes[]={L"Center",L"Tile",L"Stretch",L"Fit",L"Fill",L"Span"};
  setting(c,x,y,w,L"Wallpaper fit",modes[wallMode],[this]{wallMode=(wallMode+1)%6;cfg.put(L"wallMode",wallMode);});
  toggle(c,x,y,w,L"Circular wallpaper reveal",cfg.num(L"wallTransition",1,0,1),[this]{cfg.put(L"wallTransition",1-cfg.num(L"wallTransition",1,0,1));});
  section(c,x,y,w,L"Live wallpaper");
  button(c,x,y,w,32,L"Connect Lively executable",[this]{file(L"lively",lively);});y+=38;
  button(c,x,y,w/2-4,32,L"Mute live",[this]{status=launch(lively,L"app --volume 0")?L"Mute requested":L"Lively unavailable";});
  button(c,x+w/2,y,w/2,32,L"Lively settings",[this]{launch(lively,L"app --showApp true");});y+=38;
  button(c,x,y,w,32,L"Test video decoder",[this]{auto p=choose();if(!p.empty())preview.open(p);});y+=38;
 }
 void settings(Canvas&c,float x,float&y,float w){
  switch(settingsGroup){
   case LayoutSettings:layoutSettings(c,x,y,w);break;
   case ShortcutSettings:shortcutSettings(c,x,y,w);break;
   case MusicSettings:musicSettings(c,x,y,w);break;
   case WallpaperSettings:wallpaperSettings(c,x,y,w);break;
   case UpdateSettings:
    section(c,x,y,w,L"DIsland " DISLAND_VERSION_W);
    button(c,x,y,w,32,L"Check for updates",[this]{updates.check(cfg,true);dirty=true;});y+=39;
    c.text(updates.status,rect(x,y,w,50),12,muted());y+=54;break;
   default:appearanceSettings(c,x,y,w);break;
  }
 }
