 test([]{
  CHECK(std::size(materialChoices)==3);
  CHECK(materialChoices[0].id==0&&std::wstring_view(materialChoices[0].label)==L"Dark");
  CHECK(materialChoices[1].id==3&&std::wstring_view(materialChoices[1].label)==L"Light");
  CHECK(materialChoices[2].id==4&&std::wstring_view(materialChoices[2].label)==L"Glass");
  CHECK(materialForSaved(1)==0);
  CHECK(materialForSaved(2)==3);
  CHECK(materialForSaved(3)==3);
  CHECK(materialForSaved(4)==4);
  CHECK(materialForSaved(-1)==0&&materialForSaved(5)==0);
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
  const auto d=appearancePalette(0,0xCC3344,{},false),t=appearancePalette(1,0xCC3344,{},false);
  CHECK(d.panel==t.panel&&d.card==t.card);
  const auto c=appearancePalette(3,0xCC3344,0x33BB44,true);
  CHECK(c.panel==0xffffff&&relativeLuminance(c.text)<.1);
  const auto mint=appearancePalette(3,0xB9E5CC,{},false);
  CHECK((relativeLuminance(mint.panel)+.05)/(relativeLuminance(mint.accent)+.05)>=4.5);
  CHECK((relativeLuminance(mint.card)+.05)/(relativeLuminance(mint.accent)+.05)>=4.5);
  const auto g=appearancePalette(0,0xCC3344,0x33BB44,true), b=appearancePalette(0,0xCC3344,0x3355BB,true);
  CHECK(g.panel!=b.panel&&g.card!=b.card&&g.accent!=b.accent);
  const auto gt=appearancePalette(2,0xCC3344,0x33BB44,true);
  CHECK(gt.panel!=g.panel&&gt.card!=g.card&&gt.panel==c.panel);
  for(auto p:{d,t,c,g,b,gt}){for(auto bg:{p.panel,p.card})for(auto ink:{p.text,p.muted}){
   auto a=relativeLuminance(bg),f=relativeLuminance(ink);
   CHECK((std::max(a,f)+.05)/(std::min(a,f)+.05)>=4.5);
  }}
 });
 test([]{
  const auto ratio=[](unsigned a,unsigned b){
   const auto x=relativeLuminance(a),y=relativeLuminance(b);
   return (std::max(x,y)+.05)/(std::min(x,y)+.05);
  };
  for(int m=0;m<5;++m)for(auto seed:{0u,0xffffffu,0xffff00u,0x0000ffu})for(bool theme:{false,true}){
   const auto p=appearancePalette(m,seed,seed,theme);
   for(bool expanded:{false,true})for(int setting:{35,96,100}){
    const auto alpha=appearanceSurfaceAlpha(m,setting,expanded);
    if(m==2||m==3)CHECK(alpha<1.&&alpha>=.85);
    if(m==2)CHECK(alpha==appearanceSurfaceAlpha(3,setting,expanded));
    for(const auto desktop:{0u,0xffffffu}){
     const auto panel=mixColor(desktop,p.panel,alpha);
     for(auto bg:{panel,p.card,p.hover})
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
