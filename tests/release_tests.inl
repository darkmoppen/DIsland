 test([]{
  CHECK(std::size(materialChoices)==5&&std::size(modeChoices)==5);
  for(auto style:materialChoices){
   CHECK(materialForSaved(style.id)==style.id);
   for(auto other:materialChoices)if(style.id!=other.id)CHECK(std::wstring_view(style.label)!=other.label);
   for(auto mode:modeChoices){
    CHECK(colorModeForSaved(mode.id,style.id)==mode.id);
    for(bool system:{false,true})for(bool wallpaper:{false,true}){
     const bool light=resolveLight(mode.id,system,wallpaper);
     switch(mode.id){
      case LightMode:CHECK(light);break;
      case CustomMode:case DarkMode:CHECK(!light);break;
      case SystemMode:CHECK(light==system);break;
      case WallpaperMode:CHECK(light==wallpaper);break;
     }
     const auto p=appearancePalette(style.id,0x80B9FC,light);
     CHECK((relativeLuminance(p.panel)>.50)==light);
     for(auto c:{p.panel,p.card,p.hover,p.accent})CHECK((c&255)>(c>>16)+8);
    }
   }
  }
 });
 test([]{
  for(int legacy:{0,2,3})CHECK(materialForSaved(legacy)==DefaultMaterial);
  CHECK(colorModeForSaved(-1,0)==DarkMode);
  CHECK(colorModeForSaved(-1,2)==LightMode&&colorModeForSaved(-1,3)==LightMode);
  for(auto style:materialChoices)CHECK(colorModeForSaved(-1,style.id)==WallpaperMode);
  CHECK(colorModeForSaved(WallpaperMode,0)==WallpaperMode);
  CHECK(colorModeForSaved(SystemMode,3)==SystemMode);
 });
 test([]{
  WallpaperTone day,night,vivid,grey,sky,ocean;
  CHECK(!day.light()&&!day.seed());
  for(int i=0;i<100;++i){
   day.add(225,225,225);night.add(2,15,40);
   if(i<73){
    sky.add(135+i,184+i/2,239);ocean.add(12+i/4,26+i/2,84+i);
   }else if(i<91){
    sky.add(255,44,24);ocean.add(255,185,10);
   }else{sky.add(255,255,255);ocean.add(0,0,0);}
  }
  day.add(10,35,255);night.add(250,255,255);
  CHECK(day.light()&&!night.light());
  grey.add(150,150,150);vivid.add(255,130,0);
  CHECK(grey.light()&&!vivid.light()&&grey.seed()==0x969696u);
  CHECK(sky.light()&&!ocean.light());
  for(const auto& image:{sky,ocean}){
   CHECK(image.seed().has_value());
   const auto c=*image.seed();
   CHECK((c&255)>((c>>8)&255)&&(c&255)>(c>>16));
   for(auto style:materialChoices){
    const auto palette=appearancePalette(style.id,c,resolveLight(WallpaperMode,!image.light(),image.light()));
    CHECK((palette.panel&255)>=(palette.panel>>16)+24);
    CHECK((relativeLuminance(palette.panel)>.5)==image.light());
   }
  }
 });
 test([]{
  using calc::evaluate;
  CHECK(evaluate(L"5 ft in inches").display==L"60 inches");
  CHECK(evaluate(L"1 in in cm").display==L"2.54 cm");
  CHECK(evaluate(L"5 ft 8 in to cm").display==L"172.72 cm");
  CHECK(evaluate(L"1h 30min in minutes").value==90);
  CHECK(evaluate(L"-3 ft 6 in to inches").display==L"-42 inches");
  CHECK(!evaluate(L"3 kg 6 ft to g").ok&&!evaluate(L"5 C 3 F to K").ok);
  CHECK(evaluate(L"-40 C to F").display==L"-40 F");
  CHECK(evaluate(L"32 F in C").value==0);
  CHECK(evaluate(L"1.5 hours to minutes").value==90);
  CHECK(evaluate(L"36 km/h to m/s").value==10);
  CHECK(evaluate(L"5 * 2 m in cm").value==1000);
  CHECK(evaluate(L"1 GiB to MiB").value==1024);
  CHECK(evaluate(L"1 MPa in kPa").value==1000);
  CHECK(evaluate(L"2^3^2").value==512);
  CHECK(evaluate(L"sqrt(pow(3,2)+pow(4,2))").value==5);
  CHECK(evaluate(L"pow(2, -3)").value==.125);
  CHECK(evaluate(L"pow(ans, 1+2)",3).value==27);
  CHECK(evaluate(L"pow(4,0.5) ft in inches").display==L"24 inches");
  for(auto s:{L"pow()",L"pow(2)",L"pow(2,)",L"pow(1,2,3)",L"pow(-2,.5)",L"pow(1e100,8)"})CHECK(!evaluate(s).ok);
  CHECK(evaluate(L"18% of 1250").display==L"225");
  CHECK(evaluate(L"sqrt(81) + 2(3+4) - 2^2").value==19);
  CHECK(evaluate(L"ans + 5",7).value==12);
  CHECK(evaluate(L"-3^2").value==-9);
  CHECK(evaluate(L"cos(pi)").value==-1);
  for(auto q:{L"1/0",L"5kg to ft",L"sqrt(-4)",L"1+",L"hello()",L"5 ft to",L"3 xyz",L"(4*3",L"1e999",L"3 ft to in spurious"})CHECK(!evaluate(q).ok);
  CHECK(!evaluate(std::wstring(70,L'-')+L"1").ok);
 });
 test([]{
  auto lines=parseLrc(L"[00:01]<00:01>One <00:02>two<00:03>\n[00:04]Three four\n[00:10]");
  auto words=musicWords(lines,20);
  CHECK(words.size()==4&&words[0].value==L"One"&&words[1].value==L"two");
  CHECK(activeMusicWord(words,0)==-1&&activeMusicWord(words,1)==0);
  CHECK(activeMusicWord(words,2.5)==1&&activeMusicWord(words,3)==-1);
  CHECK(activeMusicWord(words,4)==2&&activeMusicWord(words,5.8)==3);
  CHECK(activeMusicWord(words,10)==-1&&activeMusicWord({},0)==-1);
 });
 test([]{
  SpectrumBands input{},levels{};input.fill(1);
  smoothBands(levels,input,.04);CHECK(levels[5]>.5f&&levels[5]<1);
  auto old=levels[5];input.fill(0);smoothBands(levels,input,.04);CHECK(levels[5]<old&&levels[5]>.3f);
  CHECK(visualStyleId(3)==1&&visualStyleId(4)==4);
  StringFrame quietTone{};
  for(size_t j=0;j<quietTone.size();++j)quietTone[j]=.02f*std::sin(6.2831853f*440*j/48000);
  auto response=analyzeSpectrum(quietTone,48000);
  CHECK(*std::max_element(response.begin(),response.end())>.1f);
  StringMotion wave;StringBands stimulus{};stimulus[64]=1;
  wave.advance(stimulus,.061);
  CHECK(wave.frame==4&&wave.current[0]!=wave.current[1]&&wave.current[1]!=wave.current[2]);
  for(int i=0;i<12;i++)wave.advance({},.25);
  for(float value:wave.current[0])CHECK(std::abs(value)<.001f);
 });
 test([]{
  CHECK(shelfKind("photo.JPG",false)==ShelfKind::Images);
  CHECK(shelfKind("clip.MP4",false)==ShelfKind::Video);
  CHECK(shelfKind("track.FLAC",false)==ShelfKind::Audio);
  CHECK(shelfKind("notes.Pdf",false)==ShelfKind::Documents);
  CHECK(shelfKind("folder.zip",true)==ShelfKind::Folders);
  CHECK(shelfKind("data.xyz",false)==ShelfKind::Other);
 });
 test([]{
  ClipHistory h;
  auto text=ClipItem::fromText(L"hello"),url=ClipItem::fromText(L"https://example.com");
  auto files=ClipItem::fromFiles({L"C:\\test.txt"});
  CHECK(url.kind==ClipKind::Link);
  CHECK(!h.remember(text));h.setEnabled(true);
  CHECK(h.remember(text)&&h.remember(url)&&!h.remember(files));
  h.setRichEnabled(true);CHECK(h.remember(files)&&h.remember(text));
  CHECK(h.items().size()==3&&h.items()[0].text==L"hello");
  h.setRichEnabled(false);CHECK(h.items().size()==2);
  for(int i=0;i<24;++i)h.remember(ClipItem::fromText(std::to_wstring(i)));
  CHECK(h.items().size()==20&&h.items().back().text==L"4");
  h.setRichEnabled(true);
  for(int i=0;i<3;++i)h.remember(ClipItem::fromDib(std::vector<unsigned char>(16*1024*1024,static_cast<unsigned char>(i))));
  CHECK(h.items().size()==2&&h.items()[0].dib[0]==2);
  h.setEnabled(false);CHECK(h.items().empty());
 });
 test([]{
  using namespace std::chrono;
  auto t=steady_clock::time_point{};GifClock clock;
  clock.setRunning(true,t);CHECK(!clock.due(t));
  clock.arm(milliseconds(100),t);
  clock.setRunning(false,t+milliseconds(30));CHECK(!clock.due(t+hours(1)));
  clock.setRunning(true,t+hours(1));
  CHECK(!clock.due(t+hours(1)+milliseconds(69)));
  CHECK(clock.due(t+hours(1)+milliseconds(70)));
  clock.reset();CHECK(!clock.due(t+hours(2)));
 });
 test([]{
  for(auto mode:materialChoices){
   const auto green=appearancePalette(mode.id,0x33BB44,true);
   const auto blue=appearancePalette(mode.id,0x3355BB,true);
   CHECK(green.panel!=blue.panel&&green.card!=blue.card&&green.accent!=blue.accent);
  }
 });
 test([]{
  const auto ratio=[](unsigned a,unsigned b){
   const auto x=relativeLuminance(a),y=relativeLuminance(b);
   return (std::max(x,y)+.05)/(std::min(x,y)+.05);
  };
  for(auto mode:materialChoices)for(bool theme:{false,true})
   for(unsigned r=0;r<=255;r+=17)for(unsigned g=0;g<=255;g+=17)for(unsigned b=0;b<=255;b+=17){
   const auto seed=(r<<16)|(g<<8)|b;
   const int m=mode.id;
   for(bool vivid:{false,true})for(bool reduce:{false,true}){
    auto sample=appearancePalette(m,seed,theme,vivid,reduce,0x904318);
    for(unsigned accent:{sample.accent,sample.highlight,sample.secondary}){
     CHECK(ratio(accent,contrastInk(accent))>=4.5);
     for(unsigned background:{sample.card,sample.hover,sample.panel})CHECK(ratio(background,accent)>=4.5);
    }
    CHECK(sample.control(L"Test")==sample.control(L"Test"));
   }
   const auto p=appearancePalette(m,seed,theme);
   for(bool expanded:{false,true})for(int setting:{35,96,100}){
    const auto alpha=appearanceSurfaceAlpha(m,setting,expanded);
    CHECK(alpha>=.78&&alpha<=1.);
    for(const auto desktop:{0u,0xffffffu}){
     const auto panel=mixColor(desktop,p.panel,alpha);
     for(auto bg:{panel,p.card,p.hover,mixColor(p.hover,p.accent,.08)})
      for(auto ink:{p.text,p.muted,p.accent})CHECK(ratio(bg,ink)>=4.5);
    }
   }
   CHECK(ratio(p.accent,p.ink)>=4.5);
  }
 });
 test([]{
  auto root=fs::temp_directory_path()/("disland-assets-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  struct Cleanup{fs::path p;~Cleanup(){std::error_code ec;fs::remove_all(p,ec);}} clean{root};
  fs::create_directory(root);auto source=root/"test.gif",assets=root/"assets";
  std::ofstream(source,std::ios::binary)<<"GIF89a";
  auto saved=importPersonalAsset(source,assets,PersonalAsset::MusicGif);
  CHECK(saved&&saved->parent_path()==assets&&*saved!=source);
  CHECK(importPersonalAsset(*saved,assets,PersonalAsset::MusicGif)==saved);
  fs::remove(source);CHECK(!importPersonalAsset(source,assets,PersonalAsset::MusicGif));
  std::ifstream f(*saved,std::ios::binary);std::string data;f>>data;CHECK(data=="GIF89a");
 });
 test([]{
  FileSelection s;
  s.toggle(L"c");s.toggle(L"a");
  CHECK((s.dragPaths(L"a",{L"a",L"b",L"c",L"a"})==std::vector<std::wstring>{L"a",L"c"}));
  CHECK((s.dragPaths(L"b",{L"a",L"b",L"c"})==std::vector<std::wstring>{L"b"}));
  CHECK(s.dragPaths(L"absent",{L"a"}).empty());
  s.retain({L"c",L"other"});CHECK(!s.contains(L"a")&&s.contains(L"c"));
  s.toggle(L"c");CHECK(s.empty());
 });
 test([]{
  FileSelection s;const std::vector<std::wstring> ordered={L"folder",L"image",L"document",L"video"};
  s.selectRange(L"document",L"folder",ordered);CHECK(s.size()==3&&s.contains(L"image"));
  s.selectRange(L"video",L"video",ordered,true);CHECK(s.all(ordered));
  CHECK(s.dragPaths(L"image",ordered)==ordered);
  s.toggleGroup({L"folder",L"image"});CHECK(s.size()==2&&!s.contains(L"folder"));
  s.toggleGroup(ordered);CHECK(s.all(ordered));s.toggleGroup(ordered);CHECK(s.empty());
  s.selectRange(L"missing",L"document",ordered);CHECK(s.size()==1&&s.contains(L"document"));
  s.selectRange(L"document",L"missing",ordered);CHECK(s.size()==1);
 });
 test([]{
  ClipHistory h;h.setEnabled(true);h.setRichEnabled(true);
  h.remember(ClipItem::fromText(L"untouched"));
  h.remember(ClipItem::fromFiles({L"a",L"b"}));
  h.remember(ClipItem::fromFiles({L"a",L"c"}));
  CHECK((h.filePaths()==std::vector<std::wstring>{L"a",L"c",L"b"}));
  CHECK(h.removeFiles({L"a",L"c"}));
  CHECK(h.items().size()==2&&h.items()[0].files==std::vector<std::wstring>{L"b"});
  CHECK(h.items()[1].text==L"untouched"&&!h.removeFiles({L"a"}));
 });
 test([]{
  auto box=selectionRect(55,105,25,24);
  CHECK(selectionIntersects(box,{35,40,220,74}));
  CHECK(!selectionIntersects(box,{56,40,220,74}));
  CHECK(!selectionIntersects(box,{35,105,220,138}));
  CHECK(!keepTransferCollapsed(true,false)&&!keepTransferCollapsed(false,true));
  CHECK(keepTransferCollapsed(true,true));
 });
 test([]{
  const CaptureBounds left{-1600,0,0,900},right{0,0,1920,1080};
  CHECK(widgetFullscreenCovers(left,left,false));
  CHECK(!widgetFullscreenCovers(left,right,false));
  CHECK(!widgetFullscreenCovers({0,60,1200,750},right,false));
  CHECK(!widgetFullscreenCovers(right,right,true));
  CHECK(!widgetFullscreenCovers({0,0,1920,1040},right,false));
 });
 test([]{
  CHECK(searchTermsMatch(L"C:\\Work Files\\Report.PDF",L" report WORK "));
  CHECK(!searchTermsMatch(L"Report.PDF",L"report music"));
  CHECK(searchTermsMatch(L"Report.PDF",L" \t "));
  CHECK(transferMatches(3,3,L"copy /tmp/Report.PDF",L"report"));
  CHECK(!transferMatches(2,3,L"copy /tmp/Report.PDF",L"report"));
 });
 test([]{
  ClipHistory h;h.setEnabled(true);h.setRichEnabled(true);
  h.remember(ClipItem::fromFiles({L"a",L"b"}));
  CHECK(h.removeFiles({L"a"}));
  h.remember(ClipItem::fromText(L"new copy"));
  CHECK(h.restoreFiles({L"a",L"a"}));
  CHECK(h.items().front().text==L"new copy");
  CHECK((h.filePaths()==std::vector<std::wstring>{L"b",L"a"}));
  h.setRichEnabled(false);CHECK(!h.restoreFiles({L"a"}));
  CHECK(h.filePaths().empty());
 });
 test([]{
  FrameCadence c;c.advance(0);
  CHECK(c.first&&!c.crossed(6));
  c.advance(83);CHECK(!c.first&&!c.crossed(6));
  c.advance(170);CHECK(c.crossed(6)&&!c.crossed(60));
  c.advance(1050);CHECK(c.crossed(6)&&c.crossed(60));
  c.advance(1080);CHECK(!c.crossed(60));
  CHECK(frameDelayMs(false,false,false)==83);
  CHECK(frameDelayMs(true,false,false)==100);
  CHECK(frameDelayMs(false,true,false)==50);
  CHECK(frameDelayMs(false,true,true)==16);
 });
 test([]{
  CHECK(paletteShortcut(0).key==L'K'&&paletteShortcut(0).ctrl&&paletteShortcut(0).alt);
  CHECK(paletteShortcut(1).key==L' '&&paletteShortcut(1).ctrl&&paletteShortcut(1).shift);
  CHECK(paletteShortcut(2).alt&&paletteShortcut(2).shift);
  CHECK(!paletteShortcut(3).key&&!paletteShortcut(-1).key);
 });
 test([]{auto lines=parseLrc(L"[00:04.00]<00:04.00>雨 <00:05.25>again\n[00:07.00]Plain lyric\n[offset:-100]");
  CHECK(lines.size()==2&&lines[0].text==L"雨 again"&&lines[0].words.size()==2);
  CHECK(lines[0].words[1].offset==2&&std::abs(lines[0].words[1].sec-5.15)<.001&&lines[1].words.empty());});
 test([]{ArtworkSchedule retry;CHECK(retry.due(0));retry.finish(0,true);retry.reset();CHECK(retry.due(.5));
  retry.finish(.5,false);CHECK(!retry.due(.9)&&retry.due(1.5));retry.finish(1.5,true);CHECK(!retry.due(8)&&retry.due(32));});
 test([]{struct Store{std::map<std::wstring,int> values;int num(const wchar_t*k,int v,int a,int b){return values.count(k)?std::clamp(values[k],a,b):v;}bool put(const wchar_t*k,int v){values[k]=v;return true;}} store;
  MusicPreferences p;p.load(store);CHECK(p.hoverMs==1000&&p.preset==0&&p.instrumental==1&&p.adaptive&&!p.reducedMotion);
  p.set(store,&MusicPreferences::preset,6);p.set(store,&MusicPreferences::reducedMotion,true);
  MusicPreferences q;q.load(store);CHECK(q.preset==6&&q.reducedMotion);q.reset(store);p.load(store);CHECK(p.preset==0&&!p.reducedMotion);});
 test([]{
  CHECK(!musicSource(L"Microsoft.MicrosoftEdge_8wekyb3d8bbwe!App",true,false));
  CHECK(!musicSource(L"chrome.exe",true,false));
  CHECK(!musicSource(L"Brave.Browser",true,false));
  CHECK(!musicSource(L"Local.Player",false,false));
  CHECK(musicSource(L"Local.Player",true,false));
  CHECK(musicSource(L"Metrolist.exe",false,false));
  CHECK(playerImage(L"com.metrolist.audio",L"Metrolist.exe"));
  CHECK(!playerImage(L"Metrolist",L"chrome.exe"));
  CHECK(!playerImage(L"chrome.exe",L"chrome.exe"));
  CHECK(!playerImage(L"Spotify",L"Metrolist.exe"));
  CHECK(!musicSource(L"Spotify.exe",true,true));
  CHECK(transportLabel(L"enable shuffle",true)&&!transportLabel(L"play shuffled playlist",true));
  CHECK(transportLabel(L"repeat one",false)&&!transportLabel(L"repeat",true));
 });
 test([]{
  using namespace di::lively;
  auto root=fs::temp_directory_path()/("disland-live-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  auto project=root/"wallpapers"/"saved",src=root/"sky.mp4",copy=project/"sky.mp4";
  fs::create_directories(project);
  std::ofstream(src)<<"first";std::ofstream(copy)<<"other";
  CHECK(key(src)==key(root/"SKY.mp4")&&key(src)!=key(copy));
  auto field=[&](fs::path p,const wchar_t*){return p==project/"LivelyInfo.json"?std::wstring(L"sky.mp4"):std::wstring{};};
  CHECK(locate(src,{}, {root},field).empty());
  std::ofstream(copy)<<"first";
  CHECK(locate(src,{}, {root},field)==project);
  CHECK(locate(src,project,{},field)==project);
  CHECK(commandPath(project,root,root/"local")== (root/"local"/"wallpapers"/"saved").wstring());
  CHECK(decide(true,true,false)==Action::Reuse&&decide(false,true,false)==Action::Unresolved);
  CHECK(decide(false,false,false)==Action::Import&&decide(false,true,true)==Action::Import);
  fs::remove_all(root);
 });
 test([]{
  lively::Volume volume;
  std::wstring request;
  auto accept=[&](const std::wstring& arg){request=arg;return true;};
  CHECK(volume.observe(37)&&volume.toggle(accept)&&request==L"app --volume 0");
  CHECK(volume.muted&&volume.audible==37&&!volume.observe(0));
  CHECK(!volume.toggle([](const auto&){return false;})&&volume.muted&&volume.audible==37);
  CHECK(volume.toggle(accept)&&request==L"app --volume 37"&&!volume.muted);
  CHECK(!volume.observe(-1)&&!volume.observe(101)&&volume.audible==37);
 });
 test([]{
  lively::Volume initial;
  CHECK(initial.observe(0)&&initial.muted);
  CHECK(initial.toggle([](auto command){return command==L"app --volume 50";}));
  for(int v=1;v<=100;++v){
   initial.observe(v);
   CHECK(initial.toggle([](auto command){return command==L"app --volume 0";}));
   CHECK(initial.toggle([&](auto command){return command==L"app --volume "+std::to_wstring(v);}));
  }
 });
