 enum SettingsGroup { LookSettings, LayoutSettings, ShortcutSettings, MusicSettings, WallpaperSettings, UpdateSettings };
 void settingsNavigation(Canvas&c,float x,float&y,float w){
  section(c,x,y,w,L"Settings");
  constexpr std::pair<SettingsGroup,const wchar_t*> groups[]={
   {LookSettings,L"Appearance"},{LayoutSettings,L"Layout"},{ShortcutSettings,L"Shortcuts"},
    {MusicSettings,L"Music"},{WallpaperSettings,L"Wallpaper"},{UpdateSettings,L"Updates"}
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
 void musicSettings(Canvas&c,float x,float&y,float w){
  section(c,x,y,w,L"Playback display");
  toggle(c,x,y,w,L"Cover audio visualizer",cfg.num(L"visualizer",1,0,1),[this]{cfg.put(L"visualizer",1-cfg.num(L"visualizer",1,0,1));});
  button(c,x,y,w/2-4,32,L"Choose GIF",[this]{file(L"musicGif",gifPath);});
  button(c,x+w/2,y,w/2,32,L"Remove GIF",[this]{if(cfg.put(L"musicGif",L"")){gifPath.clear();gif.reset();}});y+=38;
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
