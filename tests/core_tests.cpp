#include <cassert>
#include "../src/core.hpp"
#include "../src/productivity.hpp"
#include "../src/music_source.hpp"
#include "../src/lively_library.hpp"
#include "../src/dashboard.hpp"
#include "../src/task_list.hpp"
#include "../src/recordings.hpp"
#include "../src/music_timing.hpp"
#include "../src/music_preferences.hpp"
#include "../src/network_core.hpp"
#include "../src/activity.hpp"
#include "../src/music_gif.hpp"
#include "../src/spectrum.hpp"
#include "../src/transfer_core.hpp"
#include "../src/file_selection.hpp"
#include "../src/polish.hpp"
#include "../src/appearance.hpp"
#include "../src/calculator.hpp"
#include "../src/music_words.hpp"
#include "../src/personal_assets.hpp"
#include <iostream>
#include <stdexcept>
#include <chrono>
#define CHECK(x) do{if(!(x))throw std::runtime_error(#x);}while(0)
static void taskListTests(){using namespace di;TaskList tasks;CHECK(tasks.add(L"First"));CHECK(tasks.add(L"Duplicate"));CHECK(tasks.add(L"Duplicate"));CHECK(tasks.size()==3&&tasks.completed()==0&&tasks.progress()==0.f);const auto first=tasks.items()[0].id,second=tasks.items()[1].id;CHECK(tasks.toggle(first)&&tasks.completed()==1&&tasks.progress()>0.33f&&tasks.progress()<0.34f);auto restored=TaskList::deserialize(tasks.serialize());CHECK(restored.items()==tasks.items());CHECK(restored.erase(second));CHECK(restored.size()==2);restored.clear();CHECK(restored.empty());auto legacy=TaskList::deserialize(L"old task|second task|");CHECK(legacy.size()==2&&!legacy.items()[0].completed&&legacy.items()[0].text==L"old task");CHECK(!legacy.add(L"  \r\n  "));}
int main(){try{using namespace di;taskListTests();
 for(double dpi:{1.,1.25,1.5}){
  assert(std::lround(compactMusicWidth*dpi)==std::lround(265*dpi));
  assert(std::lround(compactMusicHeight(30)*dpi)==std::lround(21*dpi));
 }
 assert(nextTransition(4)==5&&nextTransition(5)==6&&nextTransition(10)==0&&nextTransition(0)==1);
 assert(transitionProgress(0,950)==0&&transitionProgress(1,950)==1);
 for(int e=0;e<=4;e++)for(int i=1;i<=95;++i)assert(transitionProgress(i*.01,950,e)>=transitionProgress((i-1)*.01,950,e));
 for(unsigned key:{162u,163u}){
  CtrlTap t;
  for(int i=0;i<10;++i){
   assert(!t.event(key,true,true,true,10));assert(t.event(key,true,false,false,100));
   assert(!t.event(key,true,true,true,200));assert(!t.event(67,false,true,false,220));assert(!t.event(key,true,false,false,240));
   assert(!t.event(key,true,true,true,250));assert(!t.event(key,true,true,false,280));assert(!t.event(key,true,false,false,290));
   assert(!t.event(key,true,true,false,300));assert(!t.event(key,true,false,false,320));
   assert(!t.event(key,true,true,true,400));assert(!t.event(key,true,false,false,800));
  }
 }
 int n=1;auto test=[&](auto f){f();++n;};test([]{CHECK(image("hello.JPG"));CHECK(video("clip.MP4"));CHECK(!image("test.txt"));CHECK(!video("foo.png"));});test([]{auto a=parseLrc(L"[ar:artist]\n[00:02.50]Second\n[00:00.10][00:05.20]Repeat\n[offset:100]\n[xx:zz]bad\n[00:70]invalid");CHECK(a.size()==3);CHECK(std::abs(a[0].sec-.2)<1e-6);CHECK(a[0].text==L"Repeat");CHECK(std::abs(a[1].sec-2.6)<1e-6);CHECK(lyricIndex(a,0)==-1);CHECK(lyricIndex(a,2.6)==1);CHECK(lyricIndex(a,6)==2);});test([]{CHECK(parseLrc(L"[00:00.5]line\r\n[00:01.0]next").size()==2);CHECK(parseLrc(L"[nan:1]bad\n[-1:03]bad\n[00:inf]bad").empty());});test([]{CHECK(wave(0,50,5,24,1)==0);CHECK(wave(10,0,5,24,1)==0);for(int i=0;i<200;i++)CHECK(std::abs(wave(i,200,5,24,1))<=5.0001);CHECK(clamp(5,0,1)==1);});test([]{auto dir=fs::temp_directory_path()/("disland-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));struct Cleanup{fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}} clean{dir};fs::create_directories(dir/"Anime"/"Night");fs::create_directories(dir/"Nature");std::ofstream(dir/"root.jpg");std::ofstream(dir/"Anime"/"Z.png");std::ofstream(dir/"Anime"/"a.jpg");std::ofstream(dir/"Anime"/"Night"/"clip.mp4");std::ofstream(dir/"Nature"/"note.txt");auto g=scan(dir);CHECK(g.size()==3);CHECK(g.at(L"(Root)").size()==1);CHECK(g.at(L"Anime").size()==2);CHECK(g.at(L"Anime")[0].filename()=="a.jpg");CHECK(g.at((fs::path("Anime")/"Night").wstring()).size()==1);CHECK(!g.contains(L"Nature"));CHECK(scan(dir/"missing").empty());});test([]{CHECK(bytes(1024)==L"1.0 KB");CHECK(bytes(0)==L"0.0 B");});test([]{for(int l=0;l<5;l++)for(int p=0;p<7;p++){auto z=panelSize(1366,728,l,p,true);CHECK(z.w<=1028&&z.h<=550);auto a=panelSize(800,400,l,p,true,1000,1000);CHECK(a.w<=776&&a.h<=376);auto c=panelSize(1366,728,l,p,false);CHECK(c.h==30&&c.w==72);}CHECK(panelSize(1366,728,0,0,true).w==820);});test([]{CHECK(ease(0)==0);CHECK(ease(1)==1);double prev=0;for(int i=0;i<=100;i++){double x=ease(i/100.);CHECK(x>=prev&&x<=1);prev=x;}CHECK(ease(.5)>.5);});test([]{for(int i=0;i<5;i++){CHECK(surfaceAlpha(i,35,true)>=.76);CHECK(surfaceAlpha(i,100,false)<=1);}CHECK(contrastInk(0xFFFFFF)==0);CHECK(contrastInk(0)==0xFFFFFF);});test([]{CHECK(panelSize(1366,728,0,0,false,0,0,12,true,false,true).w==432);CHECK(panelSize(1366,728,1,3,true).w==800);CHECK(panelSize(1366,728,0,0,true,0,0,12,false,true).w==885);CHECK(mixColor(0,0xffffff,.5)==0x808080);});test([]{CHECK(normalizeLayout(1)==1);CHECK(normalizeLayout(4)==0);CHECK(normalizeStyle(1)==0);CHECK(normalizeStyle(3)==3);CHECK(initialPanel(true)==1);CHECK(initialPanel(false)==0);CHECK(sliderValue(-1,10,100)==10);CHECK(sliderValue(.5,0,255)==128);CHECK(sliderValue(2,10,100)==100);});test([]{ClockRun t;t.toggle(10,60);CHECK(t.running);CHECK(t.elapsed(25)==15);t.toggle(25,60);CHECK(t.elapsed(100)==15);t.toggle(100,60);CHECK(!t.complete(144,60));CHECK(t.complete(145,60));CHECK(t.elapsed(150)==60);t.toggle(200,60);CHECK(t.elapsed(201)==1);t.reset();CHECK(t.elapsed(1000)==0);ClockRun sw;sw.toggle(1,0);CHECK(!sw.complete(80,0));CHECK(sw.elapsed(80)==79);});test([]{CHECK(wave(100,100,5,24,1)==0);for(double phase:{0.,.5,2.,4.,6.}){CHECK(std::abs(wave(12,100,5,24,phase))<1.e-12);CHECK(wave(10,100,5,24,phase)>0&&wave(14,100,5,24,phase)<0);}auto a=coverSlot(0,700,150),b=coverSlot(1,700,150),c=coverSlot(-1,700,150);CHECK(a.w>b.w&&a.h>b.h);CHECK(b.x==-c.x&&b.w==c.w);CHECK(b.skew<0);CHECK(panelSize(1366,728,0,7,true).h==490);});test([]{CHECK(panelSize(1366,728,0,1,true).w==1028);CHECK(panelSize(1366,728,1,1,true).h==376);for(int p=0;p<15;p++){auto z=panelSize(600,350,0,p,true);CHECK(z.w<=576&&z.h<=326&&z.w>0&&z.h>0);}CHECK(panelSize(1366,728,0,9,true).w==820);});test([]{unsigned char a[]={0,0xAB,0xFF};CHECK(ssidHex(a,3)==L"00ABFF");CHECK(validWpaPass(L"password"));CHECK(!validWpaPass(L"short"));CHECK(validWpaPass(std::wstring(64,L'a')));CHECK(!validWpaPass(std::wstring(64,L'g')));CHECK(xmlEscape(L"<&\"'>")==L"&lt;&amp;&quot;&apos;&gt;");auto x=wpaProfile(a,3,L"abc&def<");CHECK(x.find(L"<hex>00ABFF</hex>")!=std::wstring::npos);CHECK(x.find(L"abc&amp;def&lt;")!=std::wstring::npos);CHECK(wpaProfile(a,3,std::wstring(64,L'a')).find(L"networkKey")!=std::wstring::npos);});test([]{int page=0;for(int id:visiblePanelOrder){CHECK(page==id);page=nextVisiblePanel(page,1);}CHECK(page==0);});test([]{CHECK(wheelTarget(true,true,true)==0);CHECK(wheelTarget(false,true,true)==1);CHECK(wheelTarget(false,false,true)==2);CHECK(wheelTarget(false,false,false)==3);CHECK(wheelValue(50,0,100,1)==55);CHECK(wheelValue(50,0,100,-1)==45);CHECK(wheelValue(98,0,100,10)==100);CHECK(wheelValue(1,0,100,-2)==0);CHECK(wheelValue(3,1,5,1)==4);});test([]{CHECK(smoothMorph(0)==0);CHECK(smoothMorph(1)==1);CHECK(smoothMorph(.5)==.5);CHECK(smoothMorph(.01)<.001);CHECK(smoothMorph(.99)>.999);double last=0;for(int i=0;i<=100;++i){double v=smoothMorph(i/100.);CHECK(v>=last);last=v;}});test([]{CHECK(nextPowerMode(-1)==0);CHECK(nextPowerMode(0)==1);CHECK(nextPowerMode(1)==2);CHECK(nextPowerMode(2)==0);});test([]{Activities a;CHECK(a.primary(0)==Idle);a.update(activityBit(Lyrics),1);CHECK(a.primary(1)==Lyrics);a.update(activityBit(Lyrics)|activityBit(Focus),2);CHECK(a.primary(2)==Focus);a.cycle(-1,3);CHECK(a.primary(3)==Lyrics);CHECK(a.badges(3).size()==1&&a.badges(3)[0]==Focus);a.update(0,4);CHECK(a.primary(4)==Idle);});test([]{Activities a;a.update(activityBit(Charging),1);CHECK(a.primary(1)==Charging);CHECK(a.primary(4)==Idle);CHECK(a.badges(4)[0]==Charging);a.dismiss(Charging);CHECK(a.badges(4).empty());a.update(activityBit(Charging),5);CHECK(!a.visible(Charging));a.update(0,6);a.update(activityBit(Charging),7);CHECK(a.primary(7)==Charging);});test([]{Activities a;a.update(activityBit(Focus)|activityBit(Recording),1);CHECK(a.primary(1)==Recording);CHECK(a.primary(4)==Focus);a.dismiss(Recording);CHECK(a.badges(4).empty());a.update(activityBit(Focus),5);a.update(activityBit(Focus)|activityBit(Recording),6);CHECK(a.primary(6)==Recording);CHECK(a.primary(9)==Focus);});test([]{Activities a;a.update(activityBit(Focus)|activityBit(Countdown)|activityBit(Stopwatch),1);CHECK(a.primary(1)==Stopwatch);CHECK(a.idlePrimary(1)==Idle);a.cycle(1,1);CHECK(a.primary(1)==Focus);a.cycle(-1,1);CHECK(a.primary(1)==Idle);a.cycle(-1,1);CHECK(a.primary(1)==Stopwatch);a.select(Focus);CHECK(a.primary(1)==Focus);CHECK(a.badges(1).size()==2);CHECK(activityProgress(30,60)==.5f);CHECK(activityProgress(80,60)==0);CHECK(activityProgress(75,0)==.25f);});test([]{CHECK(morphEnvelope(300,700)==700);CHECK(morphEnvelope(700,300)==700);CHECK(morphExtent(300,700,0)==300);CHECK(morphExtent(300,700,1)==700);CHECK(morphExtent(700,300,.5)==500);CHECK(desktopContext(true,false,true));CHECK(!desktopContext(false,false,true));CHECK(!desktopContext(true,false,false));CHECK(desktopContext(false,true,false));});test([]{for(int monitor:{1365,1366,1920})for(int host:{475,1028,1029})for(int child:{72,475,800,1028})CHECK((monitor-host)/2+centeredPixelOffset(monitor,host,child)==(monitor-child)/2);CHECK(transitionHeight(300,200,0,12)==300);CHECK(transitionHeight(200,300,12,0)==300);CHECK(transitionHeight(300,300,0,12)==312);});test([]{auto a=mediaLayout(1000,true,true);CHECK(a.wide&&a.art==200&&a.gif==200&&a.section==300&&a.details>=400);auto b=mediaLayout(650,true,true);CHECK(b.wide&&b.art<=b.gif&&b.details>200);auto c=mediaLayout(362,true,true);CHECK(!c.wide&&c.art==c.gif&&c.art>58&&c.details>=20);auto d=mediaLayout(1000,false,true);CHECK(d.gif==0&&d.art==200);});test([]{CHECK(shellSurface(L"explorer.exe",L"Shell_TrayWnd"));CHECK(shellSurface(L"explorer.exe",L"TopLevelWindowForOverflowXamlIsland"));CHECK(shellSurface(L"shellexperiencehost.exe",L"Windows.UI.Core.CoreWindow"));CHECK(shellSurface(L"explorer.exe",L"SomeUnknownFlyout"));CHECK(!shellSurface(L"explorer.exe",L"CabinetWClass"));CHECK(!shellSurface(L"chrome.exe",L"Chrome_WidgetWin_1"));CHECK(!shellSurface(L"",L"Notepad"));CHECK(shellSurface(L"startmenuexperiencehost.exe",L"Anything"));});
#include "release_tests.inl"
 test([]{
  Activities a;unsigned all=(1u<<ActivityCount)-1;a.update(all,0);a.select(Idle);
  for(auto stop:{Lyrics,Spectrum,Focus,Countdown,Stopwatch,Recording,Charging,Idle}){a.cycle(1,5);CHECK(a.idlePrimary(5)==stop);}
  for(auto stop:{Charging,Recording,Stopwatch,Countdown,Focus,Spectrum,Lyrics,Idle}){a.cycle(-1,5);CHECK(a.idlePrimary(5)==stop);}
  a.select(Countdown);a.update(all&~activityBit(Countdown),6);CHECK(a.idlePrimary(6)==Stopwatch);
 });
 test([]{
  auto dir=fs::temp_directory_path()/("disland-gifs-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  struct Cleanup{fs::path dir;~Cleanup(){std::error_code ec;fs::remove_all(dir,ec);}} guard{dir};
  fs::create_directory(dir);MusicGifChoice gif;int rolls=0;auto pick=[&](size_t n){++rolls;return n-1;};
  CHECK(gif.update(dir,L"empty",pick).empty());std::ofstream(dir/"a.GIF");std::ofstream(dir/"other.png");
  CHECK(gif.update(dir,L"one",pick)==dir/"a.GIF");std::ofstream(dir/"b.gif");
  CHECK(gif.update(dir,L"two",pick)==dir/"b.gif");auto previous=rolls;
  CHECK(gif.update(dir,L"two",pick)==dir/"b.gif"&&rolls==previous);
  CHECK(gif.update(dir,L"three",pick)==dir/"a.GIF");
  CHECK(gif.update(dir/"a.GIF",L"fixed",pick)==dir/"a.GIF");CHECK(gif.update(dir/"a.GIF",L"new",pick)==dir/"a.GIF");
  CHECK(gif.update(dir/"missing",L"new",pick).empty());
 });
 test([]{AwayFilter f;CHECK(f.update(true));CHECK(f.update(false));CHECK(f.update(false));CHECK(!f.update(false));CHECK(!f.update(false));CHECK(f.update(true));CHECK(f.update(false));CHECK(f.update(false));CHECK(f.update(true));CHECK(f.update(false));});
 test([]{
  Activities a;a.update(activityBit(Focus)|activityBit(Charging),1);
  CHECK(a.idlePrimary(1.1)==Idle);
  CHECK((a.idleBadges(1.1)==std::vector<Activity>{Focus,Charging}));
  CHECK(a.idleBadges(4)==a.idleBadges(1.1));
  a.update(activityBit(Focus),5);
  CHECK(a.idlePrimary(5)==Focus&&a.idleBadges(5).empty());
 });
 test([]{
  CHECK(badgeSideWidth(0)==0);
  CHECK(badgeSideWidth(2)==36&&badgeSideWidth(3)==72);
  CHECK(badgeCenter(0,72,36)==129.f);
  CHECK(badgeCenter(1,72,36)==15.f);
  CHECK(badgeCenter(2,72,72)==201.f);
 });
 test([]{
  auto full=captureBounds({-1920,0,0,1080},{-1920,0,0,1080});
  CHECK(full.left==-1920&&full.right==0&&full.bottom==1080);
  auto region=captureBounds({-501,41,-1900,240},{-1920,0,0,1080});
  CHECK(region.left==-1900&&region.top==41&&region.right==-502&&region.bottom==239);
  CHECK(!captureBounds({10,10,60,60},{-1920,0,0,1080}).valid());
  CHECK(recordRegion(2)&&recordAudio(3)&&!recordAudio(2)&&!recordRegion(1));
 });
 test([]{CHECK(nextVisiblePanel(7,1)==1);CHECK(nextVisiblePanel(0,std::size(visiblePanelOrder))==0);for(auto p:visiblePanelOrder)CHECK(canonicalPanel(p)==p);});
 test([]{int y=0,m=0;dashboardAddMonths(2026,1,-1,y,m);CHECK(y==2025&&m==12);dashboardAddMonths(2025,12,2,y,m);CHECK(y==2026&&m==2);
  CHECK(dashboardDaysInMonth(2024,2)==29&&dashboardDaysInMonth(2100,2)==28);
  CHECK(dashboardRouteFor(7).face==DashboardTimers&&dashboardRouteFor(14).power);
  unsigned mask=dashboardTimerMask(true,false,true);CHECK(nextDashboardTimer(mask,0)==2&&nextDashboardTimer(mask,2)==0);});
 test([]{auto w=loadDashboardWidgets(L"clock|bad|clock|timers|tasks",L"weather");
  CHECK(w.order.size()==3&&dashboardMoveWidget(w,0,1));CHECK(dashboardReplaceWidget(w,1,2));
  auto reloaded=loadDashboardWidgets(dashboardWidgetText(w.order),dashboardWidgetText(w.hidden));CHECK(w.order==reloaded.order&&w.hidden==reloaded.hidden);
  CHECK(dashboardColumns(780,1).side&&!dashboardColumns(380,1).side);});
 test([]{for(int n:{1,8,9,17,24}){int total=0;int rows=pickerRows(n);CHECK(rows>=1&&rows<=3);for(int r=0;r<rows;++r){int k=pickerColumns(n,r);CHECK(k<=8&&k>=1);CHECK(std::abs(k-pickerColumns(n,0))<=1);total+=k;}CHECK(total==n);}CHECK(pickerRows(8)==2&&pickerColumns(8,1)==4);});
 test([]{
  CHECK(actionMatches(L"Start focus timer",L"FOCUS ti"));
  CHECK(!actionMatches(L"Open settings",L"timer"));
  CHECK(!actionMatches(L"Open settings",L""));
 });
 test([]{
  auto order=panelFavorites({7,1,7,9,5});
  CHECK(order[0]==0&&order[1]==1&&order[2]==8&&order[3]==12);
  CHECK(std::count(order.begin(),order.end(),0)==1);
  CHECK(std::find(order.begin(),order.end(),5)==order.end());
 });
 test([]{for(int i=0;i<=100;i++){auto f=panelFade(i/100.);CHECK(f.oldOpacity*f.newOpacity==0.f);}CHECK(panelFade(0).oldOpacity==1.f&&panelFade(1).newOpacity==1.f);});
 test([]{
  CHECK(styledSliderTravel(160)==152.f);
  CHECK(styledSliderTravel(3)==0.f);
  CHECK(styledSliderValue(.4f,10,100)==.5f);
  CHECK(styledSliderValue(.95f,50,100)==1.f);
 });
 test([]{
  CHECK(anchoredMenuTop(200,234,150,56,472)==238.f);
  CHECK(anchoredMenuTop(385,419,150,56,472)==231.f);
  CHECK(anchoredMenuTop(150,180,160,56,230)==56.f);
 });
 test([]{
  CHECK(recorderMenuRowAt(244,240,34,4,240,260)==0);
  CHECK(recorderMenuRowAt(278,240,34,4,240,260)==-1);
  CHECK(recorderMenuRowAt(278,240,34,4,240,376)==1);
  CHECK(!intentionalMenuActivation(true)&&intentionalMenuActivation(false));
 });
 test([]{
  CHECK(caelestiaSpatial(0)==0&&caelestiaSpatial(1)==1);
  CHECK(caelestiaSpatial(.65)>1);
  CHECK(panelSlide(0,1).incoming>0&&panelSlide(0,-1).incoming<0);
  CHECK(panelSlide(1,1).incoming==0);
  CHECK(outgoingNavAt(0,false)&&outgoingNavAt(.8,false));
  CHECK(!outgoingNavAt(.8,true));
 });
 test([]{
  CHECK(std::abs(cookieRadius(0,0)-1.f)<.001f);
  CHECK(cookieRadius(3.14159265f/9.f,0)<.92f);
  CHECK(std::abs(cookieRadius(.3f,.3f)-1.f)<.001f);
 });
 test([]{
  SpectrumFrame window{};
  auto none=analyzeSpectrum(window,48000);
  CHECK(*std::max_element(none.begin(),none.end())==0.f);
  for(size_t i=0;i<window.size();++i)window[i]=.2f*std::sin(static_cast<float>(i)*6.2831853f*440.f/48000.f);
  auto bass=analyzeSpectrum(window,48000);
  for(size_t i=0;i<window.size();++i)window[i]=.2f*std::sin(static_cast<float>(i)*6.2831853f*4000.f/48000.f);
  auto treble=analyzeSpectrum(window,48000);
  auto b=std::max_element(bass.begin(),bass.end()),t=std::max_element(treble.begin(),treble.end());
  CHECK(*b>.3f&&*t>.3f);
  CHECK(t-treble.begin()>b-bass.begin()+15);
  CHECK(bass[static_cast<size_t>(t-treble.begin())]<.03f);
 });
 test([]{
  HoverReveal state;
  CHECK(state.update(false,false,false,false,0));
  CHECK(!state.update(true,false,false,false,1));
  CHECK(state.update(true,false,false,true,2));
  CHECK(state.update(true,false,false,false,2.1));
  CHECK(!state.update(true,false,false,false,2.3));
 });
 test([]{
  HoverReveal state;
  CHECK(state.update(true,true,false,false,0));
  CHECK(!state.update(true,false,false,false,1));
  CHECK(state.update(true,false,false,true,2));
  CHECK(!state.update(true,true,true,true,2.01));
  CHECK(!state.update(true,false,false,false,2.02));
 });
 test([]{
  auto top=anchoredBounds({-1920,0,0,1040},100,30,0,false);
  CHECK(top.left==-1010&&top.top==0&&top.right==-910&&top.bottom==30);
  CHECK(insideBounds(top,-960,0)&&!insideBounds(top,-960,30));
  auto bottom=anchoredBounds({-1920,0,0,1040},100,30,12,true);
  CHECK(bottom.left==-1010&&bottom.top==998&&bottom.bottom==1028);
  CHECK(insideBounds(bottom,-960,1005)&&!insideBounds(bottom,-910,1005));
 });
 test([]{
  const CaptureBounds work{-1919,-107,0,934};
  const auto centered=centeredPanelBounds(work,490,400);
  CHECK(centered.left==-1205&&centered.top==213&&centered.right==-715&&centered.bottom==613);
  const auto larger=centeredPanelBounds(work,1028,550);
  CHECK(larger.left==-1474&&larger.top==138&&larger.right==-446&&larger.bottom==688);
 });
 test([]{
  CHECK(recordingFilename(L"DIsland-20261219-125122-006.mp4"));
  CHECK(recordingFilename(L"DIsland-20261219-125122-006-video.mp4"));
  CHECK(!recordingFilename(L"holiday.mp4")&&!recordingFilename(L"DIsland-202A1219-125122-006.mp4"));
  const auto root=fs::temp_directory_path()/("disland-recording-history-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  struct Clean{fs::path directory;~Clean(){std::error_code ec;fs::remove_all(directory,ec);}} clean{root};
  fs::create_directories(root/"other");
  const auto earlier=root/"DIsland-20261218-125122-006.mp4";
  const auto latest=root/"other"/"DIsland-20261219-125122-006-video.mp4";
  std::ofstream(earlier).put('x');std::ofstream(latest).put('x');std::ofstream(root/"holiday.mp4").put('x');
  fs::create_directory(root/"DIsland-20261219-140000-000.mp4");
  const auto now=fs::file_time_type::clock::now();
  fs::last_write_time(earlier,now-std::chrono::hours(1));fs::last_write_time(latest,now);
  const auto history=recentRecordings({root,root/"other",root},3);
  CHECK(history.size()==2&&history.front()==latest&&history.back()==earlier);
  CHECK(recentRecordings({root,root/"other"},1).size()==1);
 });
 test([]{
  const auto order=panelFavorites({});
  CHECK(relativePanel(order,11,-2)==1&&relativePanel(order,11,-1)==8);
  CHECK(relativePanel(order,11,0)==12&&relativePanel(order,11,1)==13&&relativePanel(order,11,2)==3);
  CHECK(relativePanel(order,12,1)==13&&relativePanel(order,13,1)==3);
  CHECK(relativePanel(order,0,-2)==4&&relativePanel(order,0,-1)==6&&relativePanel(order,6,1)==0);
  CHECK(relativePanel(panelFavorites({7,13,11}),11,-1)==13);
  CHECK(relativePanel(order,0,2*int(order.size())+1)==1);
 });
 test([]{
  std::vector<Snippet> list{{L"Name\tOne",L"line1\nline2\\end\r"},{L"Unicode ☕",L"tab\there"}};
  auto raw=serializeSnippets(list);
  std::vector<Snippet> back;
  CHECK(deserializeSnippets(raw,back));
  CHECK(back.size()==2&&back[0].name==list[0].name&&back[0].text==list[0].text&&
        back[1].name==list[1].name&&back[1].text==list[1].text);
  std::vector<Snippet> crlf;
  CHECK(deserializeSnippets(L"a\tb\r\nc\td\n",crlf));
  CHECK(crlf.size()==2&&crlf[1].name==L"c"&&crlf[1].text==L"d");
  std::vector<Snippet> bad;
  CHECK(!deserializeSnippets(L"missing-tab\nbad\\q\tvalue\nok\tvalue\n",bad));
  CHECK(bad.size()==1&&bad[0].name==L"ok"&&bad[0].text==L"value");
  std::vector<Snippet> oversized;
  CHECK(!deserializeSnippets(serializeSnippets({{L"long",std::wstring(maxSnippetText+1,L'x')}}),oversized));
  CHECK(oversized.empty());
  std::vector<Snippet> many;
  for(size_t i=0;i<=maxSnippets;++i)many.push_back({std::to_wstring(i),L"x"});
  std::vector<Snippet> limited;
  CHECK(!deserializeSnippets(serializeSnippets(many),limited));
  CHECK(limited.size()==maxSnippets);
 });
 test([]{
  CaptureBounds work{0,0,1920,1080};
  auto right=snapWidgetBounds({1632,100,1912,250},work,{},8);
  CHECK(right.left==1640&&right.top==100&&right.vertical.size()==1&&right.vertical[0]==1920&&right.horizontal.empty());
  auto center=snapWidgetBounds({815,400,1095,550},work,{},8);
  CHECK(center.left==820&&center.vertical.size()==1&&center.vertical[0]==960);
  std::vector<CaptureBounds> others{{100,100,300,300}};
  auto aligned=snapWidgetBounds({95,102,295,252},work,others,8);
  CHECK(aligned.left==100&&aligned.top==100);
  CHECK(std::find(aligned.vertical.begin(),aligned.vertical.end(),100)!=aligned.vertical.end());
  CHECK((aligned.horizontal==std::vector<int>{100}));
  auto adjacent=snapWidgetBounds({305,100,505,250},work,others,8);
  CHECK(adjacent.left==300&&!adjacent.vertical.empty()&&adjacent.vertical[0]==300);
  auto free=snapWidgetBounds({500,500,700,650},work,{},8);
  CHECK(free.left==500&&free.top==500&&free.vertical.empty()&&free.horizontal.empty());
 });
 test([]{
  CaptureBounds work{0,0,1920,1080};
  auto tl=widgetPresetPosition(0,work,280,150,10);CHECK(tl.left==10&&tl.top==10);
  auto mid=widgetPresetPosition(4,work,280,150);CHECK(mid.left==820&&mid.top==465);
  auto br=widgetPresetPosition(8,work,280,150,10);CHECK(br.left==1630&&br.top==920);
  auto tooBig=widgetPresetPosition(4,{0,0,200,100},400,200,10);CHECK(tooBig.left==0&&tooBig.top==0);
 });
 test([]{
  AwakeSession a;
  CHECK(!a.update(1,false,true,false,false));
  a.enable(5,15);
  CHECK(a.update(904,false,true,false,false));
  CHECK(!a.update(905,false,true,false,false));
  a.enable(910,0);CHECK(a.update(7000,false,false,false,false));
  CHECK(!a.update(7001,false,false,true,true));
  CHECK(!a.update(7002,false,false,false,true));
 });
 test([]{
  AwakeSession a;
  CHECK(a.update(0,true,true,false,false));
  a.disable();CHECK(!a.update(1,true,true,false,false));
  CHECK(!a.update(2,false,true,false,false));
  CHECK(a.update(3,true,true,false,false));
  CHECK(!a.update(4,true,true,true,true));
  CHECK(!a.update(5,true,false,false,false));
 });
 test([]{
  CHECK(noteTitle(L"\n## Test\nStuff")==L"Test");
  CHECK(noteTitle(L"  \r\n")==L"Untitled");
  CHECK(noteTitle(std::wstring(81,L'b')).size()==72);
  CHECK(noteMatch(L"alpha\r\nMixed Case",L"MIXED case"));
  CHECK(!noteMatch(L"text",L"other"));
  CHECK(noteChecklist(L"test")==L"- [ ] test");
  CHECK(noteChecklist(L"- [x] test")==L"- [ ] test");
  CHECK(noteChecklist(L"- [ ] test")==L"- [x] test");
 });
 std::cout<<n<<" test groups passed\n";return 0;}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
