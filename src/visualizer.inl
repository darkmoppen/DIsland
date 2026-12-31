 double lastSpectrumTick=0,visualBrowseUntil=0;
 int visualBrowseLine=0;
 std::wstring visualTrack;
 std::vector<std::pair<D2D1_RECT_F,double>> visualRows;
 // Draw in length/depth coordinates. Map only audio to the chosen edge,
 // keeping the text and its seek targets upright, including on side edges.
 struct VisualAxes{
  int edge;
  float length,depth;
  float cosine=1,sine=0,cx=0,cy=0;
  bool circle=false;
  bool contains(float x,float y)const{
   x-=cx;y-=cy;
   if(circle)return std::hypot(x,y)<=std::min(cx,cy);
   if(edge>=2)std::swap(x,y);
   if(edge==1||edge==2)y=-y;
   return std::abs(x*cosine+y*sine)<=length/2&&std::abs(y*cosine-x*sine)<=depth/2;
  }
  bool transformed()const{return circle||cosine!=1;}

  std::pair<float,float> point(float u,float v)const{
   if(circle){
    float angle=6.2831853f*u/length,r=std::min(cx,cy)*(.62f+.32f*v/depth);
    return {cx+r*std::sin(angle),cy-r*std::cos(angle)};
   }
   if(transformed()){
    float x=u-length/2,y=v-depth/2;
    u=x*cosine-y*sine+(edge>=2?cy:cx);
    v=x*sine+y*cosine+(edge>=2?cx:cy);
    if(edge==1)return {u,2*cy-v};
    if(edge==2)return {2*cx-v,u};
   }
   switch(edge){
    case 1:return {u,depth-v};
    case 2:return {depth-v,u};
    case 3:return {v,u};
    default:return {u,v};
   }
  }
  D2D1_RECT_F box(float u,float v,float width,float height)const{
   const auto [x,y]=point(u,v);
   const auto [x2,y2]=point(u+width,v+height);
   return {std::min(x,x2),std::min(y,y2),std::max(x,x2),std::max(y,y2)};
  }
  float side()const{
   // A fifth of a desktop, widening the lyric slot on short floating widgets.
   const float gap=edge>=2?std::clamp(length*.20f,130.f,230.f):std::clamp(length*.20f,268.f,480.f);
   return (length-std::min(length*.64f,gap))*.5f;
  }
 };
 float drawVisualizerBars(Canvas& c,const VisualAxes& axis,Color tint,bool split){
  constexpr float pitch=8.f,width=pitch*.68f;
  const float w=axis.length,h=axis.depth;
  const int columns=visualFull?int((w-width)/pitch)+1:std::max(9,(int((w-20)/pitch)-1)|1);
  if(columns<9)return 0;
  const float left=(w-pitch*columns)*.5f;
  const int wing=std::clamp(int((axis.side()-left)/pitch)|1,3,(columns-3)/2);
  const int middle=columns-2*wing;
  const float inset=visualFull?0.f:12.f;
  const float height=h-2*inset;
  // Never redistribute samples when changing lyric placement. Floating center only
  // masks columns, so a transient has the same height in all four layouts.
  auto column=[&](int index){
   const int distance=std::min(index,columns-1-index);
   const float t=distance<wing?float(distance)/(wing-1):float(distance-wing+1)/(middle+1);
   float band=std::abs(2*t-1),gain=std::sqrt(di::pinnedEnvelope(t));
   if(visualFull&&visualStyle==2){
    // Two mirrored banks with the bass peaks outboard of the lyric gap.
    // Keep the midpoint responsive behind centered text.
    const float peak=(wing-1)*.5f;
    const float progress=std::max(0.f,(distance-peak)/((columns-1)*.5f-peak));
    band=std::min(1.f,std::abs(distance-peak)/peak);
    gain=distance<=peak?std::sqrt(di::pinnedEnvelope(t)):1-.45f*progress*progress;
   }
   const float level=di::spectrumAt(desktopBands,band)*gain;
   const float bar=2+(height-3)*level;
   const float x=left+(index+.5f)*pitch;
   if(axis.transformed()){
    float y=visualStyle==1?(h-bar)*.5f:h-inset-bar;
    auto a=axis.point(x,y),b=axis.point(x,y+bar);
    c.line(a.first,a.second,b.first,b.second,tint,width);return;
   }
   c.fill(axis.box(x-width*.5f,visualStyle==1?(h-bar)*.5f:h-inset-bar,width,bar),tint,width*.5f);
  };
  if(split&&!(visualFull&&visualStyle==2)){
   for(int i=0;i<wing;++i)column(i);
   for(int i=0;i<wing;++i)column(columns-1-i);
  }else for(int i=0;i<columns;++i)column(i);
  return left+wing*pitch;
 }
 di::StringMotion stringMotion;
 float visualFade=1;
 void drawAudioSpan(Canvas& c,const VisualAxes& axis,D2D1_RECT_F r,Color tint,int styleId,bool reverse){
  const float w=r.right-r.left,h=r.bottom-r.top,mid=(r.bottom+r.top)/2;
  if(w<6||h<8)return;
  auto at=[&](float t){return reverse?r.right-w*t:r.left+w*t;};
  const int count=std::clamp(int(w),96,720);
  for(int strand=styleId==4?2:0;strand>=0;--strand){
   auto prev=axis.point(at(0),mid+.5f*h*stringMotion.sample(strand,0));auto color=tint;
   color.a*=strand==2?.24f:strand==1?.48f:1.f;
   for(int j=1;j<=count;++j){
    float t=float(j)/count,x=at(t);
    float sample=stringMotion.sample(strand,t);
    if(axis.circle&&t>.94f)sample=std::lerp(sample,stringMotion.sample(strand,0),(t-.94f)/.06f);
    float y=mid+.5f*h*sample;
    const auto next=axis.point(x,y);
    c.line(prev.first,prev.second,next.first,next.second,color,strand?1.15f:2.f);
    prev=next;
   }
  }
 }
 // Read options only after a setting changes. Audio frames must not poll the INI.
 unsigned long long visualConfiguration=0;
 int visualEdge=0;
 bool visualFull=false;
 bool visualCircle=false;int visualAngle=0;
 int visualStyle=1,visualFont=21,visualInset=12,visualShade=80;
 bool visualEnabled=false,visualCentered=true,visualTop=false,visualAlign=true,visualContext=true;
 void refreshVisualOptions(){
  if(visualConfiguration==cfg.revision)return;
  visualConfiguration=cfg.revision;
  visualCircle=cfg.num(L"visualCircle",0,0,1)!=0;
  visualAngle=visualCircle?0:cfg.num(L"visualAngle",0,0,360)%360;
  visualEdge=visualCircle?0:cfg.num(L"visualEdge",0,0,3);
  visualFull=!visualCircle&&cfg.num(L"visualFull",0,0,1)!=0;
  visualStyle=di::visualStyleId(cfg.num(L"visualizerStyle",1,0,4));
  visualEnabled=cfg.num(L"visualizerLyrics",0,0,1)!=0;
  visualCentered=visualCircle||cfg.num(L"visualizerCentered",1,0,1)!=0;
  visualFont=visualCentered?cfg.num(L"visualCenterSize",21,14,36):cfg.num(L"visualSize",17,12,32);
  visualContext=visualCentered?cfg.num(L"visualNeighbors",1,0,1)!=0:cfg.num(L"visualContext",0,0,1)!=0;
  visualAlign=visualCentered||cfg.num(L"visualAlign",0,0,1);
  visualTop=cfg.num(L"visualTop",0,0,1)!=0;
  visualInset=cfg.num(L"visualInset",12,4,40);
  visualShade=cfg.num(L"visualShade",80,0,100);
 }
 // Plain lyrics are browsable but have no seek targets or synthetic times.
 std::wstring visualPlainSource;
 std::vector<di::Line> visualPlainLines;
 int visualPlainIndex=0;
 bool visualTimed=false;
 const std::vector<di::Line>& visualLines(const MediaState& m){
  const auto key=m.title+L"\n"+m.artist;
  const auto& timed=desktopLyrics(m);
  const bool hasTiming=!timed.empty();
  if(key!=visualTrack||visualTimed!=hasTiming){
   visualTrack=key;visualBrowseUntil=0;visualPlainIndex=0;
  }
  visualTimed=hasTiming;
  if(visualTimed)return timed;
  if(visualPlainSource!=m.plain){
   visualPlainSource=m.plain;visualPlainIndex=0;visualPlainLines.clear();
   std::wistringstream input(visualPlainSource);
   for(std::wstring line;std::getline(input,line);){
    if(!line.empty()&&line.back()==L'\r')line.pop_back();
    if(line.find_first_not_of(L" \t")!=line.npos)visualPlainLines.push_back({0,std::move(line)});
   }
  }
  return visualPlainLines;
 }
 void browseVisualLyrics(int steps){
  const auto m=media.get();const auto& lines=visualLines(m);
  if(lines.empty()||!steps)return;
  const int last=int(lines.size())-1;
  if(!visualTimed){visualPlainIndex=std::clamp(visualPlainIndex-steps,0,last);return;}
  if(clockNow()>=visualBrowseUntil)visualBrowseLine=std::max(0,di::lyricIndex(lines,m.now()));
  visualBrowseLine=std::clamp(visualBrowseLine-steps,0,last);
  visualBrowseUntil=clockNow()+3;
 }
 VisualAxes visualBounds{};
 void drawVisualizerWidget(Widget& widget){
  auto& c=*widget.c;
  float w,h,alpha;Color ink,tint;beginWidgetSurface(widget,c,w,h,alpha,ink,tint);
  refreshVisualOptions();
  const bool split=visualEnabled&&visualCentered;
  const bool vertical=visualEdge>=2;
  VisualAxes axis{visualEdge,vertical?h:w,vertical?w:h};
  axis.cx=w/2;axis.cy=h/2;axis.circle=visualCircle;
  if(visualCircle){axis.length=std::min(w,h)*2.45f;axis.depth=std::min(w,h)*.32f;}
  else if(visualAngle){
   auto [cs,sn]=di::rotationComponents(visualAngle);
   axis.cosine=cs;axis.sine=sn;
   float l=float(cfg.num(L"widget10W",420,180,1200)),d=float(cfg.num(L"widget10H",170,80,600));
   auto [bw,bh]=di::rotatedBounds(int(l),int(d),visualAngle);
   float scale=std::min(axis.length/bw,axis.depth/bh);
   axis.length=l*scale;axis.depth=d*scale;
  }
  visualBounds=axis;
  const float length=axis.length,depth=axis.depth;
  float side=axis.side();
  const bool bars=visualStyle==1||visualStyle==2;
  Color audio=tint;
  if(visualFull){
   if(visualStyle==2){
    audio=rgb(brightWallpaper?0x273465:0xbbcafa,alpha*.58f);
    ink=rgb(brightWallpaper?0x1c2041:0xe2e5ff,alpha);
    tint=rgb(brightWallpaper?0x111839:0xf4f5ff,alpha);
   }else audio.a*=.68f;
  }
  if(bars)side=drawVisualizerBars(c,axis,audio,split&&!axis.circle);
  else{
   const float pad=axis.circle?0.f:visualFull?1.f:(split?10.f:13.f),inset=visualFull?1.f:12.f;
   if(split&&!axis.circle){
    drawAudioSpan(c,axis,rect(pad,inset,side-pad,depth-2*inset),audio,visualStyle,false);
    drawAudioSpan(c,axis,rect(length-side,inset,side-pad,depth-2*inset),audio,visualStyle,true);
   }else drawAudioSpan(c,axis,rect(pad,inset,length-2*pad,depth-2*inset),audio,visualStyle,false);
  }
  visualRows.clear();
  if(!visualEnabled)visualBrowseUntil=0;
  else{
   const auto m=media.get();const auto& lines=visualLines(m);
   if(clockNow()>=visualBrowseUntil||lines.empty())visualBrowseUntil=0;
   const int center=!visualTimed?visualPlainIndex:visualBrowseUntil>0?
     std::clamp(visualBrowseLine,0,int(lines.size())-1):di::lyricIndex(lines,m.now());
   const float padding=std::min(float(visualInset),w*.10f);
   const float left=visualCircle?w*.27f:visualAngle?w*.14f:split?(vertical?6.f:side+std::clamp(w*.012f,5.f,12.f)):
     (bars&&!vertical?side+9.f:6.f)+padding;
   const float width=w-2*left;
   const float room=visualCircle?h*.33f:split&&vertical?h-2*side:h;
   const float size=visualCircle?std::min(float(visualFont),room*.31f):float(visualFont),secondary=std::max(11.f,std::round(size*(split?.62f:.66f)));
   const float single=std::ceil(size*1.36f),neighbor=std::ceil(secondary*1.35f);
   const bool context=visualContext&&single+2*neighbor+(split?12:20)<=room;
   const float adjacent=context?2*neighbor:0.f;
   const float clearance=split?12.f:2*std::min(float(visualInset),std::max(6.f,(room-single-adjacent-8)*.5f))+8;
   bool wrap=2*single+adjacent+clearance<=room;
   if(split&&wrap){
    if(lines.empty())wrap=c.lyricWidth(m.title.empty()?L"Waiting for music":m.title,size)>width;
    else wrap=center>=0&&center<int(lines.size())&&c.lyricWidth(lines[center].text,size)>width;
   }
   const float middle=wrap?2*single:single;
   const float total=middle+adjacent;
   const float margin=std::min(float(visualInset),std::max(4.f,(h-total-8)*.5f));
   const float top=split?(h-middle)*.5f:(visualTop?margin:h-margin-total)+adjacent*.5f;
   const float separation=(middle+neighbor)*.5f;
   const float offset=split?std::max(separation,std::min(size*1.43f,(room-12-neighbor)*.5f)):separation;
   const float shadow=alpha*(split? .82f:visualShade/100.f);
   const auto activeBox=rect(left,top,width,middle);
   for(int i=context?-1:0;i<=(context?1:0);++i){
    const int j=center+i;
    const auto box=i?rect(left,top+(middle-neighbor)*.5f+i*offset,width,neighbor):activeBox;
    auto color=i?ink:tint;if(i)color.a*=split?.66f:.74f;
    std::wstring value;
    if(lines.empty()){
     if(!i)value=m.title.empty()?L"Waiting for music":m.title;
     else if(i>0&&!m.title.empty())value=L"No timed lyrics";
    }else if(j<0||j>=int(lines.size())||lines[j].text.empty()){
     if(!i)value=L"\u00b7  \u00b7  \u00b7";
    }else{
     value=lines[j].text;
     if(visualTimed)visualRows.push_back({box,lines[j].sec});
    }
    if(!value.empty())c.lyricText(value,box,i?secondary:size,color,!i,visualAlign,!i&&wrap,shadow);
   }
  }

  c.endVisualizer();
  c.end();
 }
 // The standalone Settings window and the island use the same controls.
 void visualPlacementSettings(Canvas& c,float x,float& y,float w){
  refreshVisualOptions();
  toggle(c,x,y,w,L"Circle",visualCircle,[this]{cfg.put(L"visualCircle",int(!visualCircle));updateVisualPlacement();});
  if(visualCircle){
   slider(c,x,y,w,L"Radius",cfg.num(L"visualRadius",180,96,600),96,600,[this](int r){cfg.put(L"visualRadius",r);updateVisualPlacement();});
   return;
  }
  slider(c,x,y,w,L"Line orientation (degrees)",cfg.num(L"visualAngle",0,0,360),0,360,[this](int a){cfg.put(L"visualAngle",a);updateVisualPlacement();});
  toggle(c,x,y,w,L"Use full desktop edge",visualFull,[this]{
   cfg.put(L"visualFull",int(!visualFull));updateVisualPlacement();
  });
  section(c,x,y,w,visualFull?L"Desktop edge":L"Orientation");
  const wchar_t* edges[]={L"Bottom",L"Top",L"Left",L"Right"};
  const int cols=w>=292?4:2;
  const float step=(w+6)/cols;
  for(int i=0;i<4;++i)button(c,x+i%cols*step,y+i/cols*38.f,step-6,32,edges[i],[this,i]{
   cfg.put(L"visualEdge",i);updateVisualPlacement();
  },visualEdge==i);
  y+=38.f*(4/cols);
 }
 void visualLyricSettings(Canvas& c,float x,float& y,float w){
  auto flag=[&](const wchar_t* key,const wchar_t* label,int def){
   const bool on=cfg.num(key,def,0,1)!=0;
   toggle(c,x,y,w,label,on,[this,key,on]{cfg.put(key,int(!on));repaintVisualizer();});
  };
  auto range=[&](const wchar_t* key,const wchar_t* label,int def,int lo,int hi){
   slider(c,x,y,w,label,cfg.num(key,def,lo,hi),lo,hi,[this,key,def,lo,hi](int v){
    if(v!=cfg.num(key,def,lo,hi)){cfg.put(key,v);repaintVisualizer();}
   });
  };
  flag(L"visualizerLyrics",L"Show lyrics",0);
  if(!cfg.num(L"visualizerLyrics",0,0,1))return;
  const bool centered=visualCircle||cfg.num(L"visualizerCentered",1,0,1)!=0;
  if(!visualCircle){
  const int position=centered?1:cfg.num(L"visualTop",0,0,1)?0:2;
  section(c,x,y,w,L"Lyrics position");
  const wchar_t* labels[]={L"Top",L"Center",L"Bottom"};
  const float step=(w+6)/3;
  for(int i=0;i<3;++i)button(c,x+i*step,y,step-6,32,labels[i],[this,i]{
   if(i!=1)cfg.put(L"visualTop",int(i==0));
   cfg.put(L"visualizerCentered",int(i==1));repaintVisualizer();
  },position==i);
  y+=39;
  }
  if(centered){
   range(L"visualCenterSize",L"Center text size",21,14,36);
   flag(L"visualNeighbors",L"Previous and next lines",1);
  }else{
   flag(L"visualAlign",L"Center text horizontally",0);
   flag(L"visualContext",L"Previous and next lines",0);
   range(L"visualSize",L"Text size",17,12,32);
   range(L"visualInset",L"Edge spacing",12,4,40);
   range(L"visualShade",L"Text shadow strength",80,0,100);
  }
 }
