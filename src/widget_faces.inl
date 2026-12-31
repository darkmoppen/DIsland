 di::SpectrumBands desktopBands{};
 std::vector<std::wstring> installedFontNames;
 bool fontsLoaded=false;
 std::filesystem::path accountFonts(){return std::filesystem::path(configdir())/L"Dependencies"/L"clock-fonts";}
 void loadInstalledFontNames(){
  if(fontsLoaded)return;
  fontsLoaded=true;
  gfx.clockFonts=di::clockFonts(gfx.dw.Get(),di::executablePath().parent_path()/L"clock-fonts",accountFonts());
  ComPtr<IDWriteFontCollection> system;
  gfx.dw->GetSystemFontCollection(&system,FALSE);
  for(IDWriteFontCollection* fonts:{static_cast<IDWriteFontCollection*>(gfx.clockFonts.Get()),system.Get()}){
   if(!fonts)continue;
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
  }
  std::sort(installedFontNames.begin(),installedFontNames.end());
 }
 std::wstring clockFamily(int face){
  loadInstalledFontNames();
  const std::wstring key=face==2?L"anurati":face==3?L"amanojaku":L"onsenjapan";
  for(auto& name:installedFontNames){
   auto family=di::lower(name);std::erase(family,L' ');
   if(family.starts_with(key))return name;
  }
  return face==5?L"Segoe Print":L"Segoe UI";
 }
 int missingFonts(){
  int mask=0;
  for(int i=0;i<3;i++)if(clockFamily(i+2)==L"Segoe UI")mask|=1<<i;
  return mask;
 }
 void offerFonts(bool firstRun){
  if(setupBusy||(firstRun&&cfg.num(L"clockFontsAsked",0,0,1)))return;
  int mask=missingFonts();if(!mask)return;
  std::wstring names;
  for(int i=0;i<3;i++)if(mask&(1<<i)){
   if(!names.empty())names+=L", ";
   names+=i==0?L"Anurati":i==1?L"Amanojaku":L"Onsen Japan";
  }
  setupBusy=dialogOpen=true;
  di::Popup consent{L"Clock fonts",L"Download "+names+L" for personal use from CDNFonts or DaFont? Only DIsland will use these files. You can also do this later in Settings.",
    {{IDCANCEL,L"Later"},{IDOK,L"Download fonts"}}};
  auto owner=setupOwner();int id=consent.show(owner);
  if(id)cfg.put(L"clockFontsAsked",1);
  if(id==IDOK){
   const bool complete=di::components::Setup{}.run(owner,L"Fonts -Missing "+std::to_wstring(mask));
   if(mask&1)di::unpackAnurati(gfx.dw.Get(),accountFonts());
   fontsLoaded=false;installedFontNames.clear();
   if(missingFonts()&&complete)di::notice(owner,L"Some fonts could not be loaded. Retry in Settings.",L"Clock fonts",MB_OK);
   repaintTheme();
  }
  setupBusy=dialogOpen=false;redrawComponents();
 }
 void drawDayClock(Canvas& c,float w,float h,Color ink,int face){
  const auto day=upper(datefmt(L"dddd"));
  const auto dayFamily=clockFamily(face);
  const auto timeFamily=face==3?dayFamily:L"Georgia";
  const float letterSpace=float(cfg.num(L"clockSpacing",8,0,30));
  const float size=float(cfg.num(L"clockSize",48,20,120));
  const float gap=std::min(h*.28f,float(cfg.num(L"dayClockSpacing",10,0,35)));
  const float content=std::max(1.f,h-12.f-gap);
  const float dayHeight=content*.58f,timeHeight=content*.24f,dateHeight=content-dayHeight-timeHeight;
  const float timeTop=6+dayHeight+gap;
  const float timeScale=cfg.num(L"clockTimeScale",100,50,200)/100.f;
  c.fittedLine(day,rect(6,6,w-12,dayHeight),size,ink,dayFamily,letterSpace);
  const auto digits=timefmt(cfg.num(L"24h",0,0,1)?L"HH':'mm":L"hh':'mm tt");
  const float sizeTime=std::clamp(h*.14f*timeScale,9.f,29.f);
  if(face==3&&digits.find(L':')!=std::wstring::npos){
   auto colon=digits.find(L':');
   float unit=std::min(sizeTime,w/10),center=w/2-(digits.size()>5?unit:0);
   c.fittedLine(digits.substr(0,colon),rect(center-1.8f*unit,timeTop,unit*1.65f,timeHeight),sizeTime,ink,timeFamily);
   for(float v:{.37f,.63f})c.dot(center,timeTop+v*timeHeight,std::max(1.f,unit*.065f),ink);
   c.fittedLine(digits.substr(colon+1),rect(center+.15f*unit,timeTop,(digits.size()>5?3.8f:1.65f)*unit,timeHeight),sizeTime,ink,timeFamily);
  }else c.fittedLine(digits,rect(6,timeTop,w-12,timeHeight),sizeTime,ink,timeFamily);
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
c.end();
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
c.end();
 }
