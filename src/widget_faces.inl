 di::SpectrumBands desktopBands{};
 std::vector<std::wstring> installedFontNames;
 bool fontsLoaded=false;
 void loadInstalledFontNames(){
  if(fontsLoaded)return;
  fontsLoaded=true;
  ComPtr<IDWriteFontCollection> fonts;
  if(FAILED(gfx.dw->GetSystemFontCollection(&fonts,FALSE)))return;
  for(UINT32 i=0;i<fonts->GetFontFamilyCount();++i){
   ComPtr<IDWriteFontFamily> family;ComPtr<IDWriteLocalizedStrings> names;
   if(FAILED(fonts->GetFontFamily(i,&family))||FAILED(family->GetFamilyNames(&names)))continue;
   UINT32 index=0,length=0;BOOL found=FALSE;
   names->FindLocaleName(L"en-us",&index,&found);
   if(!found)index=0;
   if(FAILED(names->GetStringLength(index,&length)))continue;
   std::wstring name(length+1,L'\0');
   if(SUCCEEDED(names->GetString(index,name.data(),length+1))){
    name.resize(length);installedFontNames.push_back(std::move(name));
   }
  }
  std::sort(installedFontNames.begin(),installedFontNames.end());
 }
 void widgetFontPicker(Canvas& c,float x,float& y,float w,const wchar_t* key,const wchar_t* label,std::wstring& current){
  loadInstalledFontNames();
  field(c,x,y,w,key,label,current,[this,key,value=&current](std::wstring entered){
   if(!gfx.font(entered)){
    const auto prefix=di::lower(entered);
    auto best=std::find_if(installedFontNames.begin(),installedFontNames.end(),[&](const auto& name){
     return !prefix.empty()&&di::lower(name).starts_with(prefix);
    });
    if(best!=installedFontNames.end())entered=*best;
   }
   if(!entered.empty()){*value=std::move(entered);cfg.put(key,*value);}
  });
  const bool typing=commitEdit&&editKey==key&&!editAll;
  const auto query=typing?di::lower(editBuffer):std::wstring{};
  std::vector<std::wstring> options;
  for(const auto* suggested:{L"Anurati",L"Segoe UI Light",L"Quicksand",L"Georgia",L"Consolas",L"Trebuchet MS"}){
   if(query.empty()&&gfx.font(suggested))options.emplace_back(suggested);
  }
  if(!query.empty()||options.empty())for(const auto& name:installedFontNames){
   if(di::lower(name).find(query)!=std::wstring::npos)options.push_back(name);
   if(options.size()==6)break;
  }
  const float cell=(w-8)/3;
  for(size_t i=0;i<options.size();++i){
   const auto font=options[i];
   auto box=rect(x+(i%3)*(cell+4),y+48*(i/3),cell,43);
   buttonSurface(c,box,font==current);
   auto ink=font==current?buttonInk():text();
   c.text(L"FRIDAY",rect(box.left+3,box.top+2,cell-6,23),14,ink,false,true,font);
   c.text(font,rect(box.left+4,box.top+25,cell-8,14),10,ink,false,true);
   hits.push_back({box,[this,key,font,value=&current]{endEdit(false);*value=font;cfg.put(key,font);}});
  }
  y+=48*((options.size()+2)/3);
 }
 void drawDayClock(Canvas& c,float w,float h,Color ink){
  const auto day=upper(datefmt(L"dddd"));
  const auto dayFamily=gfx.font(dayfont)?dayfont:L"Segoe UI Light";
  const auto timeFamily=gfx.font(timefont)?timefont:L"Segoe UI";
  const float letterSpace=float(cfg.num(L"clockSpacing",8,0,30));
  const float size=float(cfg.num(L"clockSize",48,20,120));
  const float gap=std::min(h*.28f,float(cfg.num(L"dayClockSpacing",10,0,35)));
  const float content=std::max(1.f,h-12.f-gap);
  const float dayHeight=content*.58f,timeHeight=content*.24f,dateHeight=content-dayHeight-timeHeight;
  const float timeTop=6+dayHeight+gap;
  const float timeScale=cfg.num(L"clockTimeScale",100,50,200)/100.f;
  c.fittedLine(day,rect(6,6,w-12,dayHeight),size,ink,dayFamily,letterSpace);
  c.fittedLine(timefmt(cfg.num(L"24h",0,0,1)?L"HH:mm":L"hh:mm tt"),rect(6,timeTop,w-12,timeHeight),
   std::clamp(h*.14f*timeScale,9.f,29.f),ink,timeFamily);
  c.fittedLine(upper(datefmt(L"dd MMMM, yyyy")),rect(6,timeTop+timeHeight,w-12,dateHeight),
   std::clamp(h*.083f*timeScale,8.f,17.f),ink,timeFamily,1.4f);
 }
 const std::vector<di::Line>& desktopLyrics(const MediaState& mediaState)const{
  return manualLyrics&&localTrack==mediaState.title+L"\n"+mediaState.artist?localLyrics:mediaState.lines();
 }
 float systemDiskUsage=-1.f;
 double systemDiskSampleAt=-10.;
 void drawSystemWidget(Widget& a){
  auto& c=*a.c;
  float w,h,alpha;Color ink,tint;beginWidgetSurface(a,c,w,h,alpha,ink,tint);
  MEMORYSTATUSEX memory{sizeof memory};
  const float ram=GlobalMemoryStatusEx(&memory)?memory.dwMemoryLoad/100.f:-1.f;
  if(clockNow()>systemDiskSampleAt+10.){
   systemDiskSampleAt=clockNow();
   const auto root=std::filesystem::path(cfg.path).root_path().wstring();
   ULARGE_INTEGER total{},free{};
   if(GetDiskFreeSpaceExW(root.c_str(),nullptr,&total,&free)&&total.QuadPart)
    systemDiskUsage=float(1.-double(free.QuadPart)/double(total.QuadPart));
  }
  const float values[]={cpuLoad/100.f,ram,systemDiskUsage};
  const wchar_t* labels[]={L"CPU",L"RAM",L"Storage"};
  c.text(L"System",rect(12,4,w-24,19),11,tint,true);
  const int metrics=cfg.num(L"systemStorage",1,0,1)?3:2;
  for(int i=0;i<metrics;++i){
   const float x=(i+.5f)*w/metrics,y=h*.51f,radius=std::min(w/7.4f,h*.26f);
   const float value=values[i];
   ring(c,x,y,radius,std::max(0.f,value),tint,4.f);
   ring(c,x,y,radius*.77f,value<0.f?0.f:1.f-value,rgb(accent,alpha*.48f),2.f);
   c.text(value<0.f?L"—":std::to_wstring(int(std::lround(value*100)))+L"%",rect(x-radius,y-11,2*radius,22),12,ink,true,true);
   c.text(labels[i],rect(x-w/6,h*.80f,w/3,16),10,tint,false,true);
  }
  drawWidgetGrip(c,a.kind);c.end();
 }
 void drawBatteryWidget(Widget& a){
  auto& c=*a.c;
  float w,h,alpha;Color ink,tint;beginWidgetSurface(a,c,w,h,alpha,ink,tint);
  SYSTEM_POWER_STATUS power{};
  const bool valid=GetSystemPowerStatus(&power)&&power.BatteryFlag!=255&&power.BatteryLifePercent<=100&&!(power.BatteryFlag&128);
  const bool plugged=valid&&power.ACLineStatus==1;
  const bool charging=plugged&&(power.BatteryFlag&8);
  const bool motion=animations&&!musicPrefs.reducedMotion&&cfg.num(L"chargeMotion",1,0,1);
  const int percentage=valid?power.BatteryLifePercent:0;
  const float pulse=motion?float(.82+.18*std::sin(clockNow()*4.)):1.f;
  const Color state=charging?rgb(light()?0x196044:0x9CDBB8,alpha*pulse):valid?tint:rgb(0xEF8290,alpha*(motion?pulse:1.f));
  const float width=std::min(86.f,w*.42f),x=16,y=(h-31)/2;
  c.outline(rect(x,y,width,31),state,8,2);
  c.fill(rect(x+width,y+9,5,13),state,2);
  if(percentage)c.fill(rect(x+4,y+4,(width-8)*percentage/100.f,23),state,4);
  if(charging)c.text(L"ϟ",rect(x+4,y,width-8,31),17,buttonInk(),true,true);
  else if(plugged)c.text(L"✓",rect(x+4,y,width-8,31),15,buttonInk(),true,true);
  const auto label=!valid?L"Unavailable":charging?L"Charging":plugged?L"Plugged in":L"On battery";
  c.text(valid?std::to_wstring(percentage)+L"%":L"—",rect(x+width+16,y-5,w-x-width-21,25),22,ink,true);
  c.text(label,rect(x+width+16,y+21,w-x-width-21,18),10,state);
  drawWidgetGrip(c,a.kind);c.end();
 }
