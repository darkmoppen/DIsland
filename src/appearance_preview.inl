 void appearancePreview(Canvas& c,float x,float& y,float w){
  section(c,x,y,w,L"Color mode");
  const int modeColumns=w>=465?4:w>=270?2:1;
  const float slotWidth=(w+7)/modeColumns;
  constexpr float stops[]={0.f,.16f,.32f,.635f,1.f};
  for(int i=0;i<int(std::size(di::modeChoices));++i){
   const auto [mode,label]=di::modeChoices[i];
   const bool selected=colorMode==mode;
   const int col=i%modeColumns;
   const float start=modeColumns==4?stops[col]*(w+7):col*slotWidth;
   const float width=modeColumns==4?(stops[col+1]-stops[col])*(w+7)-7:slotWidth-7;
   auto r=rect(x+start,y+41*(i/modeColumns),width,34);
   buttonSurface(c,r,selected);
   c.text(label,r,width<125?12.f:13.f,selected?buttonInk():text(),selected,true);
   hits.push_back({r,[this,mode]{selectColorMode(mode);}});
  }
  y+=41*((int(std::size(di::modeChoices))+modeColumns-1)/modeColumns);
  const std::wstring result=light()?L"Light palette":L"Dark palette";
  const auto source=colorMode==di::CustomMode?L"Custom":wallpaperReadFailed?L"Desktop fallback":glassPath.empty()?L"Desktop color":L"Wallpaper";
  const auto description=w<350?result:result+L"  ·  "+source;
  if(w>=210)c.text(description,rect(x+2,y,w-124,26),12,muted());
  int k=0;
  for(auto shade:{wallpaperSeed.value_or(0u),colors().panel,colors().card,colors().accent,colors().text}){
   const float xx=x+w-108+24*k++;
   c.dot(xx,y+13,9.5f,rgb(colors().muted,.5f));c.dot(xx,y+13,8.5f,rgb(shade));
  }
  y+=36;
  section(c,x,y,w,L"Style");
  const int columns=w>=452?3:w>=286?2:1;
  const int count=int(std::size(di::materialChoices));
  for(int i=0;i<count;++i){
   const int rowStart=(i/columns)*columns;
   const float slot=(w+8)/std::min(columns,count-rowStart);
   const auto [id,label]=di::materialChoices[i];
   const auto p=previewPalette(id);
   float xx=x+i%columns*slot,yy=y+i/columns*76;
   auto sw=rect(xx,yy,slot-8,68);
   const float rad=id==di::BrutalMaterial?4.f:13.f;
   if(id==di::GlassMaterial)c.glass(glassPath,sw,rad,9);
   c.fill(sw,rgb(p.panel,id==di::GlassMaterial?.78f:1.f),rad);
   const auto sample=rect(xx+10,yy+9,slot-28,25);
   if(id==di::BentoMaterial){
    for(int j=0;j<3;++j)c.fill(rect(sample.left+j*(slot-26)/3,sample.top,(slot-26)/3-3,25),rgb(j==1?p.control(label):p.card),7);
   }else{
    styledSurface(c,sample,rgb(p.card),8,false,id);
    c.dot(sample.left+13,yy+21,5,rgb(p.control(label)));
    c.fill(rect(sample.left+26,yy+19,slot*.32f,4),rgb(p.muted),2);
   }
   c.text(label,rect(xx+11,yy+37,slot-42,25),12,rgb(p.text),true);
   if(material==id)c.text(L"\uE73E",rect(sw.right-29,yy+37,23,25),13,rgb(p.accent),false,true,L"Segoe MDL2 Assets");
   c.outline(sw,rgb(p.highlight,material==id?1.f:hover(sw)?.72f:.24f),rad,material==id?2.f:1.f);
   hits.push_back({sw,[this,id]{selectMaterial(id);}});
  }
  y+=((count+columns-1)/columns)*76;
 }
