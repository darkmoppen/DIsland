 void compactMusic(Canvas&c,D2D1_RECT_F body){
  auto now=clockNow();auto p=activities.idlePrimary(now);spectrumIsland=p==di::Spectrum;observedMode=spectrumIsland?1:0;
   auto m=media.get();const auto& lines=manualLyrics&&localTrack==m.title+L"\n"+m.artist?localLyrics:m.lines();
  float h=body.bottom-body.top,side=std::min(15.f,h-4),y=(h-side)/2;
  auto thumb=rect(body.left+4,y,side,side);if(!c.picture(m.art,thumb,side*.38f)){
   c.fill(thumb,rgb(0x766794,.42f),side*.38f);icon(c,1,thumb,musicAccent());}
  hits.push_back({body,[this]{navigate(1);}});
  float left=thumb.right+5;auto band=rect(left,2,std::max(1.f,body.right-left-7),h-4);
  if(p==di::Spectrum){drawMusicSpectrum(c,band,coverBands,m.duration>0?float(m.now()/m.duration):0);
   if(m.duration>0){auto target=rect(left,0,band.right-left,h);sliders.push_back({target,[this](float f){pendingSeek=f;dirty=true;},{}});}
  }else{
   int idx=di::lyricIndex(lines,m.now());auto key=m.title+L"\n"+m.artist;
   if(idx!=lastCompactLine||key!=compactKey){compactChanged=clockNow();lastCompactLine=idx;compactKey=key;}
   di::Line fallback{0,m.title.empty()?L"Music":m.title};auto& line=idx>=0&&!lines[idx].text.empty()?lines[idx]:fallback;
   float q=lyricMotion()?float(std::clamp((clockNow()-compactChanged)/.19,0.,1.)):1.f;
   auto box=rect(left,0,std::max(1.f,body.right-left-28),h);
   lineArt(c,line,box,true,m.now(),true,.4f+.6f*q,(1-q)*3);
   drawMusicSpectrum(c,rect(body.right-22,3,16,h-6),coverBands,1);
  }
 }
 void miniMusicScene(Canvas&c,float w,float h){
  auto m=media.get();spectrumIsland=false;lyricArea={};lyricRows.clear();
  float side=std::min(78.f,h*.53f),tx=14+side+8,tw=w-tx-14;
  miniCover=rect(14,12,side,side);if(!c.picture(m.art,miniCover,13)){c.fill(miniCover,card(),13);icon(c,1,miniCover,musicAccent());}
  hits.push_back({miniCover,[this]{navigate(1);}});
  c.fill(rect(tx,12,tw,side),card(),13);
  c.text(m.title.empty()?L"Nothing playing":m.title,rect(tx+10,14,tw-20,24),17,text(),true);
  c.text(m.artist,rect(tx+10,38,tw-20,18),12,muted());
  float f=pendingSeek>=0?pendingSeek:m.duration?float(m.now()/m.duration):0;
  auto track=rect(tx+10,58,tw-20,24);drawMusicSpectrum(c,track,coverBands,f);
  if(m.duration>0)sliders.push_back({track,[this](float value){pendingSeek=value;dirty=true;},{}});
  float unit=(w-46)/4.5f,by=h-46;iconButton(c,14,by,unit,32,8,[this]{media.command(1);});
  iconButton(c,20+unit,by,unit*1.5f,32,m.playing?10:9,[this]{media.command(0);},true);
  iconButton(c,26+unit*2.5f,by,unit,32,11,[this]{media.command(2);});
  miniLyrics=rect(32+unit*3.5f,by,unit,32);button(c,miniLyrics.left,by,unit,32,L"Lyrics",[this]{openKaraoke();});
 }
 void musicTick(bool visible,bool compact){
  const double now=clockNow();
  if(seekAt&&now>=seekAt){auto m=media.get();if(page==1&&expanded&&pendingTrack==m.title+L"\n"+m.artist)media.command(3,seekTime);seekAt=0;browseUntil=0;dirty=true;}
  if(browseUntil&&now>=browseUntil){browseUntil=0;dirty=true;}
  if(!visible||immersiveMusic()){hoverSince=leaveSince=0;return;}
  POINT p{};if(!GetCursorPos(&p)||!ScreenToClient(hwnd,&p))return;
  auto v=viewport();bool over=di::insideBounds(v,p.x,p.y);
  if(compact&&!navOnly&&over&&morphElapsed>=1){
   if(!hoverSince)hoverSince=now;
    if(now-hoverSince>=musicPrefs.hoverMs/1000.){navigate(1,true);hoverSince=0;leaveSince=0;}
  }else hoverSince=0;
  if(hoverPlayer&&expanded&&page==1&&morphElapsed>=1&&!dialogOpen&&!drag){
   if(over)leaveSince=0;else if(!leaveSince)leaveSince=now;else if(now-leaveSince>.38){collapse();leaveSince=0;}
  }
 }
