 bool cdMusic=false,discSeeking=false,discSpin=true;
 float discX=0,discY=0,discRadius=0;
 int edgeStyle=1,edgeGlow=68,edgeTint=0;
 static float discPosition(float x,float y){
  const float turns=std::atan2(x,-y)/6.2831853f;
  return turns<0?turns+1:turns;
 }
 bool dragDisc(float x,float y){
  if(!fullMusic||!cdMusic||discRadius<=0)return false;
  x-=discX;y-=discY;
  const float distance=std::hypot(x,y);
  if(!discSeeking&&std::abs(distance-discRadius)>13)return false;
  discSeeking=true;
  if(distance>discRadius*.25f)pendingSeek=discPosition(x,y);
  revealMusicHud();return true;
 }
 void musicEdges(Canvas& c,float w,float h,unsigned rim,bool playing){
  const float unit=std::min(w,h);
  const bool live=playing&&lyricMotion();
  const float energy=live?std::clamp(coverBands[3]+.55f*coverBands[6],0.f,1.f):0;
  if(fullBorder){
   const float glow=edgeGlow*.01f;
   // Stacked, translucent strokes fall off towards the centre.
   if(glow>0)for(int i=10;i>=1;--i){
    const float t=i*.1f;
    c.outline(rect(2,2,w-4,h-4),rgb(rim,glow*(.035f+.11f*(1-t))*(1+.55f*energy)),unit*.025f,
     2+t*unit*(.084f+.05f*energy));
   }
   c.outline(rect(2,2,w-4,h-4),rgb(rim,.88f),unit*.025f,1.6f);
  }
  if(!live||!edgeStyle)return;
  auto edge=[&](bool vertical,bool opposite){
   const float length=vertical?h:w;
   const int bars=std::clamp(int(length/9),24,164);
   const float step=length*.88f/bars;
   for(int i=0;i<bars;++i){
    const float t=float(i)/(bars-1);
    const float level=di::spectrumAt(coverBands,std::abs(t*2-1))*di::pinnedEnvelope(t);
    const float p=length*.06f+step*(i+.5f);
    const float a=opposite?(vertical?w:h)-6:6;
    const float b=a+(opposite?-1:1)*(1.5f+unit*.045f*level);
    auto tint=rgb(rim,.34f+.64f*level);
    if(vertical)c.line(a,p,b,p,tint,step*.49f);
    else c.line(p,a,p,b,tint,step*.49f);
   }
  };
  if(edgeStyle!=2){edge(true,false);edge(true,true);}
  if(edgeStyle>=2)edge(false,true);
  if(edgeStyle==3)edge(false,false);
 }
 void fullDisc(Canvas& c,float w,float h,const MediaState& m,const std::vector<di::Line>& lines,double now,unsigned rim){
  const float usable=h-108;
  const bool wide=w>usable*1.32f;
  const float x=wide?w*.295f:w*.5f,y=usable*(wide?.52f:.376f)+6;
  const float r=wide?std::min(w*.205f,usable*.37f):std::min(w*.36f,usable*.287f);
  discX=x;discY=y;discRadius=m.duration>0?r:0;
  const float q=m.duration<=0?0:pendingSeek>=0?pendingSeek:std::clamp(float(now/m.duration),0.f,1.f);
  const float rotation=discSpin&&lyricMotion()?float(std::fmod(now,24.)*15.):0.f;
  c.dot(x,y,r*.965f,rgb(0x111321));
  c.dot(x,y,r*.946f,rgb(0xc4cbdf));
  const float artR=r*.897f;
  c.dot(x,y,artR,rgb(0x343156));
  if(!m.art.empty())c.discPicture(m.art,x,y,artR,rotation);
  c.dot(x,y,artR,rgb(0x090d24,.13f));
  // Opposed diffraction highlights on the reflective outer band.
  constexpr unsigned prism[]={0x89faff,0xc1a6ff,0xff9ecf,0xffecba,0xafffe5};
  for(int side=0;side<2;++side)for(int i=0;i<35;++i){
   const float a=side*3.14159265f+.39f+.014f*i;
   const float dx=std::cos(a)*r,dy=std::sin(a)*r;
   c.line(x+.898f*dx,y+.898f*dy,x+.944f*dx,y+.944f*dy,rgb(prism[i/7],.83f),r*.016f);
  }
  c.dot(x,y,r*.232f,rgb(0xe9ecff,.68f));
  c.dot(x,y,r*.205f,rgb(0x060912,.96f));
  if(musicHudVisible()){
   const float size=std::clamp(r*.31f,30.f,62.f);
   const auto hub=rect(x-size/2,y-size/2,size,size);
   icon(c,m.playing?10:9,hub,rgb(0xffffff));
   hits.push_back({hub,[this]{media.command(0);}, {},false,false,L"Playback"});
  }else c.dot(x,y,r*.069f,rgb(rim,.81f));
  if(m.duration>0){
   ring(c,x,y,r,1,rgb(0xffffff,.33f),3);
   ring(c,x,y,r,q,rgb(rim),discSeeking?6.f:4.f);
   c.dot(x+r*std::sin(q*6.2831853f),y-r*std::cos(q*6.2831853f),discSeeking?8.f:5.f,rgb(0xffffff));
  }
  const float left=wide?w*.55f:w*.08f,width=wide?w*.37f:w*.84f;
  const float row=wide?std::min(usable*.142f,width*.19f):usable*.078f;
  float top=wide?y-row*1.45f:y+r+usable*.038f;
  if(fullTitle){
   c.fittedLine(m.title.empty()?L"Nothing playing":m.title,rect(left,top,width,row),row*.62f,rgb(0xffffff),L"Segoe UI Bold");
   c.fittedLine(m.artist,rect(left,top+row,width,row*.66f),row*.37f,rgb(rim),L"Segoe UI Semibold");
  }
  const int active=di::lyricIndex(lines,now);
  if(active>=0){
   const auto line=rect(left,top+(fullTitle?1.89f:.42f)*row,width,row);
   c.fittedLine(lines[active].text,line,row*.43f*fullScale/100.f,rgb(0xffffff,.96f),L"Segoe UI Semibold");
   hits.push_back({line,[this,sec=lines[active].sec]{media.command(3,sec);}});
  }
 }
 bool fullMusic=false,clockMusic=false,fullKaraoke=false,hudPainted=false;
 int hudDelay=3,fullScale=100,fullDim=62,fullRows=5,fullFade=48;
 bool fullArtwork=true,fullBorder=true,fullTitle=true,full24=false;
 int startingLayout(){return cfg.num(L"fullscreenLayout",cfg.num(L"musicClock",0,0,1),0,3);}
 void applyFullLayout(int layout){
  if(discSeeking){discSeeking=false;pendingSeek=-1;ReleaseCapture();}
  discRadius=0;cdMusic=layout==3;clockMusic=layout==1;fullKaraoke=layout==2;
  lyricRows.clear();lyricArea={};browseUntil=seekAt=0;lyricPosition=-1;
 }
 void revealMusicHud(){musicHudUntil=clockNow()+hudDelay;dirty=true;}
 bool musicHudVisible(){return discSeeking||bool(drag)||clockNow()<musicHudUntil;}

 double musicHudUntil=0,wordDuration=-1;
 std::wstring wordTrack;
 std::shared_ptr<const std::vector<di::Line>> wordSource;
 std::vector<di::MusicWord> wordCache;
 bool wordLocal=false;
 bool immersiveMusic()const{return fullMusic||karaokeOpen;}
 di::CaptureBounds musicMonitor(){
  MONITORINFO info{sizeof info};
  GetMonitorInfoW(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST),&info);
  auto r=info.rcMonitor;
  return {r.left,r.top,r.right,r.bottom};
 }
 void setFullMusic(bool enable){
  if(enable==fullMusic||!expanded||page!=1||quickOpen)return;
  const bool fromKaraoke=karaokeOpen;
  fullMusic=enable;karaokeOpen=hoverPlayer=false;lyricArea={};lyricRows.clear();
  seekAt=browseUntil=0;pendingSeek=-1;focusIndex=-1;sceneReady=false;dirty=true;
  if(drag){drag={};relativeDrag=false;ReleaseCapture();}
  if(enable){
   hudDelay=cfg.num(L"fullscreenTimeout",3,1,10);
   fullScale=cfg.num(L"fullscreenScale",100,70,125);
   fullDim=cfg.num(L"fullscreenDim",62,40,95);
   fullRows=3+2*cfg.num(L"fullscreenRows",1,0,2);
   fullFade=cfg.num(L"fullscreenFade",48,15,85);
   fullArtwork=cfg.num(L"fullscreenArt",1,0,1)!=0;
   fullBorder=cfg.num(L"fullscreenBorder",1,0,1)!=0;
   fullTitle=cfg.num(L"fullscreenTitle",1,0,1)!=0;
   discSpin=cfg.num(L"discSpin",1,0,1)!=0;
   edgeStyle=cfg.num(L"fullscreenEdges",1,0,3);
   edgeGlow=cfg.num(L"fullscreenGlow",68,0,100);
   edgeTint=cfg.num(L"fullscreenTint",0,0,3);
   full24=cfg.num(L"fullscreen24",0,0,1)!=0;
   applyFullLayout(fromKaraoke?2:startingLayout());
   revealMusicHud();SetForegroundWindow(hwnd);SetFocus(hwnd);
  }else{
   applyFullLayout(0);hudPainted=false;
   wordSource.reset();wordCache.clear();wordDuration=-1;
  }
  geometry();
 }
 void switchMusicLayout(){
  const int next=clockMusic?2:fullKaraoke?3:cdMusic?0:1;
  applyFullLayout(next);cfg.put(L"fullscreenLayout",next);revealMusicHud();
 }
 void fullMusicKey(WPARAM key,bool repeated){
  if(key==VK_ESCAPE||key==VK_F11){if(!repeated)setFullMusic(false);return;}
  if(key==VK_LEFT||key==VK_RIGHT){
   auto state=media.get();
   if(state.duration>0)media.command(3,std::clamp(state.now()+(key==VK_LEFT?-5.:5.),0.,state.duration));
  }else if(!repeated){
   if(key==VK_SPACE)media.command(0);
   if(key==VK_TAB)switchMusicLayout();
  }
  revealMusicHud();
 }
 bool fullWords(Canvas& c,float w,float h,const MediaState& m,const std::vector<di::Line>& lines,double now){
  const bool local=&lines==&localLyrics;
  const auto track=m.title+L"\n"+m.artist;
  if(track!=wordTrack||wordSource!=m.timed||local!=wordLocal||m.duration!=wordDuration){
   wordSource=m.timed;wordLocal=local;wordTrack=track;wordDuration=m.duration;
   wordCache=di::musicWords(lines,m.duration);
  }
  int active=di::activeMusicWord(wordCache,now);
  const float unit=std::min(h,w*.64f);
  if(active<0){
   const bool moving=lyricMotion()&&m.playing;
   const float t=moving?float(std::fmod(clockNow(),628.31853)):0.f;
   const float radius=unit*(.116f+(moving?.034f*coverBands[2]:0));
   const float cx=w*.5f,cy=h*.46f;
   for(int layer=2;layer>=0;--layer){
    const auto color=rgb(layer==2?0x927DF8:layer==1?0xBCABFF:0xE1DCFF,layer==2?.24f:1.f);
    float r=radius*(1+layer*.15f);
    c.dot(cx,cy,r*.75f,color);
    for(int i=0;i<48;i++){
     float a=i*.130899694f;
     float offset=r*(.46f+.09f*std::sin(a*3+t*1.7f)+.06f*std::cos(a*5-t*1.1f)
                     +(moving?.12f*coverBands[i]:0));
     c.dot(cx+offset*std::cos(a),cy+offset*std::sin(a),r*.53f,color);
    }
   }
   return true;
  }
  const auto& current=wordCache[active];
  const float q=lyricMotion()?float(di::ease(std::clamp((now-current.start)/std::min(.20,current.end-current.start),0.,1.))):1.f;
  // Previous words recede upwards and alternate sides as the next word lands.
  const float sign=active%2?1.f:-1.f;
  const float xs[]={.5f,.5f+.084f*sign,.5f-.064f*sign,.5f};
  const float ys[]={.56f,.337f,.202f,.126f};
  const float sizes[]={.19f,.083f,.049f,.032f},opacity[]={1.f,.91f,.55f,0.f};
  for(int i=0;i<=std::min(active,3);++i){
   auto& word=wordCache[active-i];
   if(i&&wordCache[active-i+1].start-word.end>1.)break;
   float startX=i?1-xs[i-1]:.5f,startY=i?ys[i-1]:.635f;
   float xx=w*std::lerp(startX,xs[i],q),yy=h*std::lerp(startY,ys[i],q);
   float size=unit*std::lerp(i?sizes[i-1]:.125f,sizes[i],q)*(fullScale/100.f);
   auto alpha=std::lerp(i?opacity[i-1]:.18f,opacity[i],q);
   if(alpha<.01f)continue;
   auto box=rect(xx-w*.39f,yy-size*.75f,w*.78f,size*1.5f);
   auto family=L"Segoe UI Black";
   auto shadow=box;shadow.top+=3;shadow.bottom+=3;
   c.fittedLine(word.value,shadow,size,rgb(0x02040b,alpha*.54f),family);
   c.fittedLine(word.value,box,size,rgb(i==2?0xEBD8FF:0xF5FCFF,alpha),family);
  }
  return !m.playing;
 }
 void fullClock(Canvas& c,float w,float h,const MediaState& m,const std::vector<di::Line>& lines,double now){
  const float u=std::min(h,w*.85f),left=.105f*w;
  c.text(datefmt(L"dddd, d MMMM"),rect(left,h*.085f,w*.8f,u*.058f),u*.029f,rgb(0xFFFFFF),true);
  c.text(timefmt(full24?L"HH:mm":L"h:mm"),rect(left-4,h*.136f,w*.8f,u*.205f),u*.171f,rgb(0xFFFFFF),true,false,L"Segoe UI Black");
  const int current=di::lyricIndex(lines,now);
  float rise=0;
  if(current>=0&&lyricMotion())rise=float(1-di::ease(std::clamp((now-lines[current].sec)/.32,0.,1.)));
  if(current<0)c.text(m.title.empty()?L"Nothing playing":m.title,rect(left,h*.48f,w*.78f,u*.10f),u*.055f,rgb(0xffffff),true);
  for(int n=-3;n<=0&&current>=0;++n){
   int j=current+n;if(j<0||lines[j].text.empty())continue;
   const bool bubble=n>=-1;
   float yy=h*.656f+(n+rise)*u*.083f;
   float width=std::min(w*.64f,std::max(u*.18f,u*(.058f+.0165f*lines[j].text.size())));
   float xx=bubble?w-left-width:left;
   auto r=rect(xx,yy,width,u*.071f);
   if(bubble)c.fill(r,rgb(n?0x1567E8:0x0784F8),u*.032f);
   c.fittedLine(lines[j].text,rect(xx+10,yy,width-20,u*.071f),u*.031f*(fullScale/100.f),
    rgb(0xffffff,n==-3?.45f:1.f),L"Segoe UI Semibold");
   hits.push_back({r,[this,sec=lines[j].sec]{media.command(3,sec);}});
  }
 }
 void fullMusicScene(Canvas& c,float w,float h){
  auto m=media.get();const auto& lines=desktopLyrics(m);double now=m.now();
  const auto screen=rect(0,0,w,h);
  c.fill(screen,rgb(0x11101F));
  if(!clockMusic&&fullArtwork&&!m.art.empty())c.picture(m.art,screen,0);
  c.fill(screen,rgb(clockMusic?0x0E0C20:0x090611,fullDim/100.f));
  const unsigned rim=edgeTint==1?0x8FF5FF:edgeTint==2?0xFFB6DE:edgeTint==3?0xFFE29A:clockMusic?0xFFE798:0xC6B5FF;
  musicEdges(c,w,h,rim,m.playing);
  bool wordsSlip=false;
  if(cdMusic)fullDisc(c,w,h,m,lines,now,rim);
  else if(fullKaraoke){
   if(fullTitle)c.text(m.title+(m.artist.empty()?L"":L"   /   "+m.artist),
    rect(w*.08f,h*.045f,w*.84f,h*.075f),std::clamp(h*.026f,12.f,24.f),rgb(0xffffff,.87f),true,true);
   if(lines.empty()){
    c.fittedLine(m.title.empty()?L"Nothing playing":m.title,rect(.09f*w,.36f*h,.82f*w,.16f*h),
     h*.064f,rgb(0xffffff),L"Segoe UI Bold");
    c.text(L"Load timed lyrics in Music Player",rect(.05f*w,.54f*h,.9f*w,32),15,rgb(0xffffff,.86f),false,true);
   }else lyricViewport(c,rect(.07f*w,.14f*h,.86f*w,std::max(1.f,h*.78f-93)),m,lines);
  }else if(clockMusic)fullClock(c,w,h,m,lines,now);
  else wordsSlip=fullWords(c,w,h,m,lines,now);
  const bool show=musicHudVisible();hudPainted=show;
  const float controlW=std::min(590.f,w-36),x=(w-controlW)/2,y=h-94;
  if((clockMusic&&!show&&fullTitle)||(wordsSlip&&(!m.title.empty()||!m.artist.empty()||!m.art.empty()))){
   const float width=wordsSlip?std::min(320.f,w*.72f):w*.39f;
   const float xx=wordsSlip?std::clamp(w*.028f,12.f,40.f):w*.105f;
   const float side=wordsSlip?std::clamp(h*.062f,36.f,56.f):std::min(h*.075f,width*.40f);
   const float yy=wordsSlip?std::max(0.f,(show&&xx+width>x?y:h)-side-32):h*.802f;
   c.fill(rect(xx,yy,width,side+16),rgb(0x030410,.72f),13);
   if(!m.art.empty())c.picture(m.art,rect(xx+8,yy+8,side,side),7);
   else if(wordsSlip)c.text(L"\u266b",rect(xx+8,yy+8,side,side),side*.55f,rgb(rim),true,true);
   c.text(m.title,rect(xx+side+18,yy+7,width-side-32,side*.48f),side*.26f,rgb(0xFFFFFF),true);
   c.text(m.artist,rect(xx+side+18,yy+7+side*.48f,width-side-32,side*.37f),side*.21f,rgb(0xCED1DD));
   if(m.duration>0)c.fill(rect(xx+side+18,yy+side+7,(width-side-32)*std::clamp(float(now/m.duration),0.f,1.f),2),rgb(rim),1);
  }
  if(!show)return;
  c.fill(rect(x,y,controlW,77),rgb(0x090B14,.91f),20);
  auto control=[&](float offset,int id,const wchar_t* name,std::function<void()> action){
   auto r=rect(x+offset,y+26,40,40);
   if(hover(r))c.fill(r,rgb(0xffffff,.18f),14);
   icon(c,id,r,rgb(0xffffff));hits.push_back({r,std::move(action),{},false,false,name});
  };
  if(m.duration>0){
   float pos=pendingSeek>=0?pendingSeek:std::clamp(float(now/m.duration),0.f,1.f);
   auto track=rect(x+21,y+3,controlW-42,24);
   float end=std::lerp(track.left,track.right,pos);
   // Five-second keyboard seeking shares this continuous pointer scrubber.
   const int ticks=std::clamp(int((controlW-42)/5),24,110);
   for(int i=0;i<=ticks;++i){
    float t=float(i)/ticks,px=std::lerp(track.left,track.right,t);
    float radius=(i%5==0?4.f:2.f)+3.f*di::spectrumAt(coverBands,std::abs(t*2-1));
    c.line(px,y+15-radius,px,y+15+radius,px<=end?rgb(rim):rgb(0xffffff,.37f),2.f);
   }
   c.dot(end,y+15,8,rgb(rim,.28f));c.dot(end,y+15,4.5f,rgb(0xffffff));
   if(controlW>=430){
    auto stamp=[](double seconds){
     int v=int(std::max(0.,seconds));
     return std::to_wstring(v/60)+(v%60<10?L":0":L":")+std::to_wstring(v%60);
    };
    c.text(stamp(pos*m.duration),rect(x+controlW/2-128,y+26,55,40),12,rgb(rim),true,true);
    c.text(L"−"+stamp((1-pos)*m.duration),rect(x+controlW/2+73,y+26,55,40),12,rgb(rim),true,true);
   }
   sliders.push_back({track,[this](float value){pendingSeek=value;dirty=true;},{}});
  }
  control(10,clockMusic?2:fullKaraoke?1:cdMusic?2:17,L"Switch layout",[this]{switchMusicLayout();});
  control(controlW/2-68,8,L"Previous",[this]{media.command(1);});
  control(controlW/2-20,m.playing?10:9,L"Playback",[this]{media.command(0);});
  control(controlW/2+28,11,L"Next",[this]{media.command(2);});
  control(controlW-50,29,L"Exit fullscreen",[this]{setFullMusic(false);});
  if(controlW>=550){
   c.text(clockMusic?L"Lyrics · Tab":fullKaraoke?L"CD · Tab":cdMusic?L"Words · Tab":L"Clock · Tab",rect(x+49,y+26,93,40),12,rgb(0xE6E9F1));
   c.text(L"Esc",rect(x+controlW-80,y+26,30,40),12,rgb(0xE6E9F1));
  }
 }
