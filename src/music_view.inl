 bool karaokeOpen=false,hoverPlayer=false,skipLyricUp=false,spectrumIsland=false;
 di::MusicGifChoice gifChoice;std::mt19937 gifRng{std::random_device{}()};
 D2D1_RECT_F miniCover{},miniLyrics{};
 std::wstring gifSource(){return gifChoice.source==gifPath?gifChoice.selected.wstring():std::wstring{};}
 void chooseMusicGif(){
  HMENU menu=CreatePopupMenu();if(!menu)return;
  AppendMenuW(menu,MF_STRING,1,L"Choose one GIF");AppendMenuW(menu,MF_STRING,2,L"Shuffle a GIF folder");
  int cmd=capturePopup(menu);if(cmd==1)file(L"musicGif",gifPath);else if(cmd==2)musicGifFolder();
 }
 void musicGifFolder(){auto path=choose(true);if(!path.empty()&&cfg.put(L"musicGif",path)){gifPath=path;gifChoice={};gif.reset();dirty=true;}}
 double hoverSince=0,leaveSince=0,browseUntil=0,seekAt=0,seekTime=0,lastLyricDraw=0,compactChanged=0;
 int browseLine=0,lastCompactLine=-2,observedMode=-1;
 float lyricPosition=-1;std::wstring lyricTrack,compactKey,pendingTrack;
 D2D1_RECT_F lyricArea{};std::vector<std::pair<D2D1_RECT_F,double>> lyricRows;
 struct LyricLook{const wchar_t* first,*second,*fallback;float size;int weight;bool centered;float spacing;int animation;};
 static constexpr LyricLook lyricLooks[]={
  {L"Manrope",L"Plus Jakarta Sans",L"Segoe UI",19,700,true,.1f,2},{L"Inter",L"Outfit",L"Segoe UI",18,600,true,.2f,1},
  {L"Urbanist",L"Raleway",L"Segoe UI",19,500,true,.55f,5},{L"Cormorant Garamond",L"Lora",L"Georgia",20,500,false,.3f,10},
  {L"Space Grotesk",L"Syne",L"Segoe UI",18,650,true,.4f,8},{L"Cascadia Mono",L"JetBrains Mono",L"Consolas",16,500,false,0,7},
  {L"Nunito",L"Fredoka",L"Segoe UI",18,700,true,.15f,3}};
 std::array<std::wstring,7> musicFonts{};
 std::wstring musicFont(){auto n=musicPrefs.preset;auto& f=musicFonts[n];auto& p=lyricLooks[n];if(f.empty())f=gfx.font(p.first)?p.first:gfx.font(p.second)?p.second:p.fallback;return f;}
 Color musicAccent(){return musicPrefs.adaptive&&artworkSeed?rgb(di::mixColor(*artworkSeed,light()?0x352147:0xF3D9FF,light()?.58:.56)):ac();}
 bool lyricMotion()const{return animations&&!musicPrefs.reducedMotion;}
 void loadMusicLrc(){auto m=media.get();if(m.title.empty())return;auto path=choose();if(path.empty())return;
  std::error_code ec;if(std::filesystem::file_size(path,ec)>2*1024*1024||ec)return;std::ifstream f(std::filesystem::path(path),std::ios::binary);std::string s((std::istreambuf_iterator<char>(f)),{});if(s.starts_with("\xef\xbb\xbf"))s.erase(0,3);
  localLyrics=di::parseLrc(utf8(s));localTrack=m.title+L"\n"+m.artist;manualLyrics=!localLyrics.empty();wordDuration=-1;dirty=true;
 }
 void drawMusicSpectrum(Canvas&c,D2D1_RECT_F r,const di::SpectrumBands& bands,float progress){
  float w=r.right-r.left,h=r.bottom-r.top,cy=(r.top+r.bottom)/2;if(w<2||h<2)return;
  int n=std::clamp(int(w/4),3,64);float step=w/n,cut=r.left+w*std::clamp(progress,0.f,1.f);
  for(int pass=0;pass<2;++pass){float l=pass?cut:r.left,rt=pass?r.right:cut;if(rt<=l)continue;
   c.d->PushAxisAlignedClip({l,r.top,rt,r.bottom},D2D1_ANTIALIAS_MODE_ALIASED);
   Color col=pass?muted():musicAccent();if(pass)col.a*=.55f;
   float last=cy;for(int i=0;i<n;++i){float x=r.left+(i+.5f)*step;
    float envelope=std::sqrt(di::pinnedEnvelope(float(i)/(n-1)));
    float a=1.3f+envelope*std::clamp(bands[i*bands.size()/n],0.f,1.f)*(h*.46f-1.3f);
    switch(musicPrefs.spectrumStyle){case 1:{float yy=cy+(i%2?1.f:-1.f)*(a-1.3f);c.line(x-step,last,x,yy,col,1.8f);last=yy;break;}
     case 2:c.fill(rect(x-step/2,cy-a,step+.3f,2*a),col);break;
     case 3:for(float yy=0;yy<=a;yy+=4){c.fill(rect(x-1.4f,cy-yy-1,2.8f,2),col);if(yy)c.fill(rect(x-1.4f,cy+yy-1,2.8f,2),col);}break;
     default:c.fill(rect(x-step*.30f,cy-a,step*.60f,2*a),col,step*.30f);}
   }c.d->PopAxisAlignedClip();}
 }
 using MusicTextKey=std::tuple<std::wstring,std::wstring,int,int,int>;
 std::map<MusicTextKey,ComPtr<IDWriteTextLayout>> musicLayouts;
 ComPtr<ID2D1LinearGradientBrush> marqueeMask;
 ComPtr<ID2D1DeviceContext> lyricFxContext;
 ComPtr<ID2D1Effect> lyricBlur;
 using GhostKey=std::tuple<std::wstring,int,int,int,int,int,unsigned>;
 std::map<GhostKey,ComPtr<ID2D1Bitmap1>> ghostGlyphs;
 bool blurredLyric(Canvas&c,IDWriteTextLayout* layout,const std::wstring& s,Color color,float x,float y,float width,float height,int amount){
  if(!lyricFxContext&&FAILED(gfx.d2->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE,&lyricFxContext)))return false;
  if(!lyricBlur&&FAILED(c.d->CreateEffect(CLSID_D2D1GaussianBlur,&lyricBlur)))return false;
  int w=std::clamp(int(std::ceil(width))+8,9,2048),h=std::clamp(int(std::ceil(height))+8,9,128);
  unsigned rgba=(unsigned(color.r*255)<<24)|(unsigned(color.g*255)<<16)|(unsigned(color.b*255)<<8)|unsigned(color.a*255);
  GhostKey key{s,musicPrefs.preset,w,h,karaokeOpen,int(c.dpi),rgba};
  auto it=ghostGlyphs.find(key);if(it==ghostGlyphs.end()){
   if(ghostGlyphs.size()>=32)ghostGlyphs.clear();ComPtr<ID2D1Bitmap1> bm;ComPtr<ID2D1SolidColorBrush> br;
   auto props=D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET,D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),c.dpi,c.dpi);
   float scale=c.dpi/96.f;if(FAILED(lyricFxContext->CreateBitmap(D2D1::SizeU(UINT(std::ceil(w*scale)),UINT(std::ceil(h*scale))),nullptr,0,&props,&bm))||FAILED(lyricFxContext->CreateSolidColorBrush(color,&br)))return false;
   lyricFxContext->SetDpi(c.dpi,c.dpi);lyricFxContext->SetTarget(bm.Get());lyricFxContext->BeginDraw();lyricFxContext->Clear(rgb(0,0));
   lyricFxContext->DrawTextLayout({4,4},layout,br.Get());auto hr=lyricFxContext->EndDraw();lyricFxContext->SetTarget(nullptr);if(FAILED(hr))return false;
   it=ghostGlyphs.emplace(std::move(key),bm).first;
  }
  lyricBlur->SetInput(0,it->second.Get());lyricBlur->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION,amount*.017f);
  auto point=D2D1::Point2F(x-4,y-4);auto src=rect(0,0,float(w),float(h));c.d->DrawImage(lyricBlur.Get(),&point,&src);return true;
 }
 void maskedMarquee(Canvas&c,D2D1_RECT_F box){
  if(!marqueeMask){D2D1_GRADIENT_STOP stops[]={{0,rgb(0xffffff,0)},{.035f,rgb(0xffffff)},{.965f,rgb(0xffffff)},{1,rgb(0xffffff,0)}};
   ComPtr<ID2D1GradientStopCollection> sc;if(SUCCEEDED(static_cast<ID2D1RenderTarget*>(c.d.Get())->CreateGradientStopCollection(stops,4,&sc)))
    c.d->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({0,0},{1,0}),sc.Get(),&marqueeMask);}
  if(marqueeMask){marqueeMask->SetStartPoint({box.left,box.top});marqueeMask->SetEndPoint({box.right,box.top});}
  auto params=D2D1::LayerParameters1(box);params.opacityBrush=marqueeMask.Get();c.d->PushLayer(params,nullptr);
 }
 ComPtr<IDWriteTextLayout> musicLayout(const std::wstring& s,const std::wstring& font,float size,int weight,float spacing){
  MusicTextKey key{s,font,int(size*10),weight,int(spacing*100)};auto it=musicLayouts.find(key);if(it!=musicLayouts.end())return it->second;
  ComPtr<IDWriteTextFormat> fmt;ComPtr<IDWriteTextLayout> lay;
  if(FAILED(gfx.dw->CreateTextFormat(font.c_str(),nullptr,static_cast<DWRITE_FONT_WEIGHT>(weight),DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,size,L"",&fmt)))return {};
  fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
  if(FAILED(gfx.dw->CreateTextLayout(s.data(),static_cast<UINT32>(s.size()),fmt.Get(),32768,96,&lay)))return {};
  ComPtr<IDWriteTextLayout1> l1;if(spacing&&SUCCEEDED(lay.As(&l1)))l1->SetCharacterSpacing(spacing/2,spacing/2,0,{0,(UINT32)s.size()});
  if(musicLayouts.size()>=64)musicLayouts.clear();musicLayouts.emplace(std::move(key),lay);return lay;
 }
 void lineArt(Canvas&c,const di::Line& line,D2D1_RECT_F box,bool active,double play,bool compact,float fade,float offset=0){
  if(line.text.empty()||box.right<=box.left||box.bottom<=box.top)return;
  auto p=lyricLooks[musicPrefs.preset];int mode=musicPrefs.animation?musicPrefs.animation:p.animation;
  float intensity=(musicPrefs.intensity<0?65:musicPrefs.intensity)/100.f;
  bool motion=lyricMotion()&&mode!=11;auto ink=fullKaraoke?rgb(active?0xFFE9AC:0xFFFFFF):active?musicAccent():text();ink.a*=fade;
  const bool editorial=compact&&musicPrefs.compactStyle==2;
  float size=compact?12.f:std::min((box.bottom-box.top)*.78f,p.size*(karaokeOpen?1.36f:1.f)*(active?1:.81f));
  if(fullKaraoke)size=std::min((box.bottom-box.top)*.66f,54.f*fullScale/100.f)*(active?1.f:.73f);
  auto layout=musicLayout(line.text,editorial?L"Georgia":musicFont(),std::max(8.f,size),active?p.weight:400,compact?0:p.spacing);if(!layout)return;
  DWRITE_TEXT_METRICS metrics{};layout->GetMetrics(&metrics);float width=metrics.widthIncludingTrailingWhitespace,avail=box.right-box.left;
  if(fullKaraoke&&width>avail&&avail>0){
   size=std::max(8.f,size*avail/width*.98f);
   layout=musicLayout(line.text,musicFont(),size,active?p.weight:400,p.spacing);if(!layout)return;
   layout->GetMetrics(&metrics);width=metrics.widthIncludingTrailingWhitespace;
  }
  double age=std::max(0.,play-line.sec);float x=box.left+(!compact&&(fullKaraoke||p.centered)?std::max(0.f,(avail-width)/2):0),y=(box.top+box.bottom-metrics.height)/2+offset;
  if(compact&&width>avail&&lyricMotion()){double extra=width-avail,cycle=extra/30.+2.4;double phase=std::fmod(age,cycle);x-=static_cast<float>(std::clamp((phase-.9)*30.,0.,extra));}
  if(active&&motion){if(mode==1)y-=float(std::exp(-age*5))*3*intensity;if(mode==6)y+=float(std::sin(age*2))*intensity;
   if(mode==9)y-=coverBands[0]*3*intensity;if(mode==10)ink.a*=float(.35+.65*std::min(1.,age*4));}
  c.d->PushAxisAlignedClip(box,D2D1_ANTIALIAS_MODE_ALIASED);
  bool mask=compact&&width>avail;if(mask)maskedMarquee(c,box);
  bool capsule=active&&(!compact&&musicPrefs.preset==6);
  if(capsule)c.fill(rect(x-3,box.top+1,std::min(avail,width+6),box.bottom-box.top-2),rgb(accent,.14f),9);
  if(active&&musicPrefs.ambient&&!compact&&(mode==8||musicPrefs.preset==4)){auto shadow=ink;shadow.a*=.15f;c.d->DrawTextLayout({x+1,y+2},layout.Get(),c.brush(shadow));}
  size_t wi=0;while(wi<line.words.size()&&line.words[wi].sec<=play)++wi;
  bool timed=active&&wi&&(!compact||musicPrefs.compactStyle==0||musicPrefs.compactStyle==1||musicPrefs.compactStyle==4);
  DWRITE_TEXT_RANGE range{0,(UINT32)line.text.size()};DWORD start=0;
  if(timed){start=(DWORD)line.words[wi-1].offset;auto end=wi<line.words.size()?line.words[wi].offset:line.text.size();range={start,(UINT32)(end-start)};}
  FLOAT xx=0,endX=0,yy=0;DWRITE_HIT_TEST_METRICS hit{};
  if(timed&&range.length){layout->HitTestTextPosition(start,FALSE,&xx,&yy,&hit);layout->HitTestTextPosition(start+range.length-1,TRUE,&endX,&yy,&hit);
   if(compact&&musicPrefs.compactStyle==1)c.fill(rect(x+std::min(xx,endX)-2,y,std::abs(endX-xx)+4,metrics.height),rgb(accent,.23f),5);}
  const bool type=active&&motion&&(compact?musicPrefs.compactStyle==3:musicPrefs.preset==5||mode==7);
  if(type)c.d->PushAxisAlignedClip(rect(x,y,std::min(width,float((age+.08)*115)),metrics.height+3),D2D1_ANTIALIAS_MODE_ALIASED);
  Color base=timed?(fullKaraoke?rgb(0xC2C5CF):text()):ink;base.a=ink.a;
  ComPtr<ID2D1SolidColorBrush> emphasis;
  bool sweep=timed&&(!compact||musicPrefs.compactStyle==0);
  if(timed&&range.length&&SUCCEEDED(c.d->CreateSolidColorBrush(ink,&emphasis))){
   if(sweep)range={0,start};
   layout->SetDrawingEffect(emphasis.Get(),range);
  }
  DWRITE_TEXT_RANGE all{0,(UINT32)line.text.size()};ComPtr<IDWriteTextLayout4> axes;
  if(motion&&active&&mode==2){float q=float(std::exp(-age*4))*intensity;float weight=p.weight+120*q;
   if(SUCCEEDED(layout.As(&axes))){DWRITE_FONT_AXIS_VALUE axis{DWRITE_FONT_AXIS_TAG_WEIGHT,weight};axes->SetFontAxisValues(&axis,1,all);}
   else layout->SetFontWeight(static_cast<DWRITE_FONT_WEIGHT>(int(weight)),all);}
  if(active||compact||musicPrefs.inactiveBlur<=0||!blurredLyric(c,layout.Get(),line.text,base,x,y,std::min(avail,width),metrics.height,musicPrefs.inactiveBlur))
   c.d->DrawTextLayout({x,y},layout.Get(),c.brush(base));if(emphasis)layout->SetDrawingEffect(nullptr,range);
  if(timed&&xx!=endX&&(sweep||(compact&&musicPrefs.compactStyle==4))){
   double wordAge=std::max(0.,play-line.words[wi-1].sec);
   float q=sweep&&wi<line.words.size()?float(std::clamp(wordAge/std::max(.001,line.words[wi].sec-line.words[wi-1].sec),0.,1.)):1.f;
   float edge=std::lerp(xx,endX,q);auto band=rect(x+std::min(xx,edge),box.top,std::abs(xx-edge),box.bottom-box.top);
   if(band.right>band.left){c.d->PushAxisAlignedClip(band,D2D1_ANTIALIAS_MODE_ALIASED);
    float lift=motion&&(mode==1||compact&&musicPrefs.compactStyle==4)?float(2*std::exp(-wordAge*7))*intensity:0;
    c.d->DrawTextLayout({x,y-lift},layout.Get(),c.brush(ink));c.d->PopAxisAlignedClip();}
  }
  if(motion&&active&&mode==2){if(axes){DWRITE_FONT_AXIS_VALUE axis{DWRITE_FONT_AXIS_TAG_WEIGHT,float(p.weight)};axes->SetFontAxisValues(&axis,1,all);}else layout->SetFontWeight(static_cast<DWRITE_FONT_WEIGHT>(p.weight),all);}
  if(type)c.d->PopAxisAlignedClip();if(mask)c.d->PopLayer();c.d->PopAxisAlignedClip();
 }
 void instrumentalView(Canvas&c,D2D1_RECT_F b,const MediaState& m,double next){
  float x=(b.left+b.right)/2,y=(b.top+b.bottom)/2;auto a=musicAccent();double t=lyricMotion()&&m.playing?m.now():0;
  if(musicPrefs.instrumental==2){drawMusicSpectrum(c,rect(x-48,y-7,96,14),coverBands,1);return;}
  if(musicPrefs.instrumental==3&&next>m.now()){c.text(L"Next lyric in "+mm(std::ceil(next-m.now())),b,13,a,true,true);return;}
  if(musicPrefs.instrumental==0){for(int i=0;i<3;++i)c.dot(x+(i-1)*10,y,2.5f+float(.9*std::sin(t*3-i)),a);return;}
  if(musicPrefs.instrumental==1)c.dot(x-62,y,4+(musicPrefs.audioReactive?coverBands[0]*5:0),a);
  c.text(next>0?L"Instrumental":L"No synced lyrics",b,12,muted(),false,true);
 }
 void lyricViewport(Canvas&c,D2D1_RECT_F b,const MediaState&m,const std::vector<di::Line>&lines){
  lyricArea=b;lyricRows.clear();double now=clockNow(),play=m.now();int active=di::lyricIndex(lines,play);
  auto key=m.title+L"\n"+m.artist;if(key!=lyricTrack){lyricTrack=key;browseUntil=seekAt=0;lyricPosition=-1;}
  double next=active+1<int(lines.size())?lines[active+1].sec:-1;
  if(now>=browseUntil&&(active<0||(active<int(lines.size())&&lines[active].text.empty())||(next-play>6&&play-lines[active].sec>9))){
   instrumentalView(c,b,m,next);return;}
  if(lines.empty())return;
  int target=std::clamp(browseUntil>now?browseLine:active,0,int(lines.size())-1);
  double dt=std::clamp(now-lastLyricDraw,0.,.12);lastLyricDraw=now;
  if(lyricPosition<0||std::abs(lyricPosition-target)>5||!lyricMotion()||musicPrefs.animation==11)lyricPosition=float(target);
  else lyricPosition+=float((target-lyricPosition)*(1-std::exp(-dt*(musicPrefs.animation==3?12:19))));
  int n=fullKaraoke?fullRows:karaokeOpen?5:3;float row=(b.bottom-b.top)/n,mid=(b.bottom+b.top)/2;
  c.d->PushAxisAlignedClip(b,D2D1_ANTIALIAS_MODE_ALIASED);
  for(int i=std::max(0,int(lyricPosition)-n/2-1);i<std::min(int(lines.size()),int(lyricPosition)+n/2+3);++i){
   float d=i-lyricPosition,yy=mid+(d-.5f)*row;if(yy+row<=b.top||yy>=b.bottom)continue;
   auto r=rect(b.left+6,yy,b.right-b.left-12,row);
   float fade=i==active?1.f:fullKaraoke?fullFade/100.f:(musicPrefs.inactiveOpacity<0?.57f:musicPrefs.inactiveOpacity/100.f);
   if(musicPrefs.animation==5)fade*=1.f-.12f*std::min(std::abs(d),2.f);
   lineArt(c,lines[i],r,i==active,play,false,fade,musicPrefs.animation==4?std::sin(d*3.14f)*3:0);
   lyricRows.push_back({r,lines[i].sec});
  }c.d->PopAxisAlignedClip();
 }
 void openKaraoke(){if(!expanded||page!=1||karaokeOpen)return;karaokeOpen=true;seekAt=0;lyricPosition=-1;dirty=true;sceneReady=false;geometry();}
 void closeKaraoke(){karaokeOpen=false;seekAt=browseUntil=0;lyricPosition=-1;leaveSince=0;sceneReady=false;dirty=true;geometry();}
 void karaokeScene(Canvas&c,float w,float h){auto m=media.get();const auto& lines=manualLyrics&&localTrack==m.title+L"\n"+m.artist?localLyrics:m.lines();
  if(musicPrefs.ambient){auto a=musicAccent();a.a=.085f;c.fill(rect(8,8,w-16,h-16),a,18);}
  c.text(m.title,rect(20,10,w-40,26),16,text(),true,true);lyricViewport(c,rect(20,42,w-40,h-80),m,lines);
  c.text(L"F11  Fullscreen     Esc  Back",rect(w-220,h-32,208,22),11,muted(),false,true);
 }
