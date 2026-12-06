#include "render.hpp"
#include "launcher_pins.hpp"
#include "media.hpp"
#include "weather.hpp"
#include "audio.hpp"
#include "controls.hpp"
#include "wallpaper.hpp"
#include "extras.hpp"
#include "capture.hpp"
#include "video_posters.hpp"
#include "activity.hpp"
#include "music_gif.hpp"
#include "appearance.hpp"
#include "personal_assets.hpp"
#include "startup.hpp"
#include "transfer_win.hpp"
#include "file_selection.hpp"
#include "polish.hpp"
#include "dashboard.hpp"
#include <ctime>
#include <unordered_map>
#include <iomanip>
#include <sstream>
#include "release-update.hpp"
#include "music_preferences.hpp"
#include <dwrite_3.h>
namespace {
constexpr UINT TRAY=WM_APP+1;
constexpr unsigned ACC=0xB9E5CC, INK=0xE9EEE9, MUT=0xA1B0AB;
constexpr const wchar_t* tabs[]={L"Dashboard",L"Music",L"",L"Wallpaper",L"Widgets",L"Capture",L"Settings",L"Timers",L"Controls",L"Today",L"",L"Clipboard",L"Shelf",L"Apps",L"Power"};
constexpr int pageCount=static_cast<int>(std::size(tabs)), tabCount=static_cast<int>(std::size(di::visiblePanelOrder));
constexpr int navIcons[]={0,1,2,3,4,13,6,16,5,19,20,21,22,4,23};
static_assert(std::size(navIcons)==std::size(tabs));
static_assert([]{for(auto id:di::visiblePanelOrder)if(id<0||id>=pageCount||!tabs[id][0]||di::canonicalPanel(id)!=id)return false;return true;}());
constexpr const wchar_t* captureModes[]={L"Record fullscreen · no audio",L"Record fullscreen · with system audio",L"Record a region · no audio",L"Record a region · with system audio"};
constexpr const wchar_t* types[]={L"Day clock",L"Clock",L"System",L"Calendar",L"Battery",L"Music",L"Photo",L"Focus",L"To-do",L"Weather"};
constexpr int typeCount=10;
struct Hit{D2D1_RECT_F r;std::function<void()> action;std::function<std::optional<di::ClipItem>()> transfer{};bool pressBound=false;bool clipboard=false;};
struct SlideHit{D2D1_RECT_F r;std::function<void(float)> change;std::function<void(int)> wheel;float relativeValue=-1.f;};
struct Widget{int kind;HWND h{};std::unique_ptr<Canvas> c;bool placed=false;};
struct App{
 release_update::Service updates;
 di::MusicPreferences musicPrefs;
 RegionPicker selection;VideoPosters videoPosters;
 Config cfg;Graphics gfx;controls::Service controlService;int controlView=0,navBank=0,powerConfirm=-1;std::wstring powerStatus,wifiPasswordNetwork;Media media;Weather weather;Preview preview;HWND hwnd{};std::unique_ptr<Canvas> cv;std::vector<std::unique_ptr<Widget>> widgets;std::vector<Hit> hits;bool expanded=false,quit=false,dirty=true,hidden=false,manualLyrics=false,dragSeek=false;int page=0;float scroll=0,phase=0;int targetW=0,targetH=0,curW=0,curH=0;RECT monitor{};std::wstring status=L"Ready",videoStatus=L"Choose a local video to begin",wallRoot,folder;di::Library lib;std::map<std::wstring,size_t> indices;size_t folderStart=0;std::wstring username,greeting,profile,photo,dayfont,timefont;std::vector<std::wstring> tasks,shelf,clip;std::vector<di::Line> localLyrics;std::wstring localTrack,artKey,lastPalette;int focusMinutes=25;unsigned accent=ACC,clockColor=0xB11B21;int layout=0,material=0,style=1,wallMode=4;int amp=5,wavelength=25,speed=80,stroke=4,radius=26,opacity=96;bool animations=true,autoHide=true,lyricOpt=false,clipOpt=false;int motion=100;float maxScroll=0; float wantedScroll=0, pageMotion=1; int settingsGroup=0; bool desktopLast=false, opening=false; bool pointerInside=false; POINT pointer{}; int startW=0,startH=0; double morphElapsed=1; std::chrono::steady_clock::time_point lastFrame=std::chrono::steady_clock::now();std::wstring lively,weatherCity,glassPath;
 std::vector<SlideHit> sliders;std::function<void(float)> drag;D2D1_RECT_F dragRect{};bool navOnly=false,dialogOpen=false,lastOutsideDown=false,profileEditing=false;int widgetSelected=0;bool navTop=true,navLabels=false,showGreeting=false,closeOutside=true;std::wstring gifPath,editKey,editBuffer;bool editAll=false;std::function<void(std::wstring)> commitEdit;GifPlayer gif;Recorder recorder;std::wstring recordingExe,recordingDir;int recordingFps=30;float carouselShift=0; int wheelRemainder=0; int wheelRoute=-1; bool pageResizing=false; bool manualHidden=false,widgetEditing=false; int wallReturn=0,toolPage=0,timerMode=0,timerMinutes=10; di::ClockRun focusClock,timerClock,stopwatchClock; std::vector<double> laps; Reveal reveal;bool recordingLast=false;
 int dashboardSystemStyle=0; float dashboardReturnScroll=0; std::vector<int> dashboardCpuHistory;
 int dashboardFace=0,dashboardLayout=0,dashboardMonth=0;bool dashboardPopover=false,dashboardPower=false,dashboardCalendar=false,dashboardWeatherEdit=false,dashboardEditing=false;di::DashboardWidgets dashboardWidgets;GifPlayer avatarGif;D2D1_RECT_F dashboardCalendarBounds{};
 di::Activities activities;di::Activity lastPrimary=di::Idle;unsigned lastBadgeMask=0;int batteryPct=-1;bool plugged=false,chargeDismissedForPlug=false;double recordingStart=0;float idleMainW=72;int idleWheel=0;AudioSpectrum coverAudio;di::SpectrumBands coverBands{};float coverRotation=0;
 ComPtr<ID2D1PathGeometry> coverPath;ComPtr<ID2D1StrokeStyle> coverStroke;
 ComPtr<ID2D1Bitmap1> outgoingScene;bool sceneReady=false,scenePanel=false,outgoingPanel=false,finishMorph=false;
 int targetGap=0,startTop=0,restW=0,restH=0,transitionDirection=1,footerDelta=0;
 bool targetCentered=false,targetBottom=false,targetAttached=false;
 bool outgoingCentered=false,outgoingBottom=false,outgoingAttached=false;
 bool sceneFooter=false,outgoingFooter=false;
 D2D1_RECT_F navMarker{},oldNavMarker{};
 D2D1_RECT_F wallpaperPreviewBounds{};
 di::HoverReveal hoverRevealState;
 bool revealOnHover=cfg.num(L"revealOnHover",0,0,1)!=0;
 bool centerPanels=cfg.num(L"centeredPanels",1,0,1)!=0;
 bool relativeDrag=false,dragMoved=false;
 float dragValue=0,dragInitial=0,dragPressX=0;
 App(){username=cfg.get(L"username",user().c_str());greeting=cfg.get(L"greeting",L"Hello!");profile=cfg.get(L"profile");photo=cfg.get(L"photo");dayfont=cfg.get(L"dayfont",L"Anurati");timefont=cfg.get(L"timefont",L"Quicksand");wallRoot=cfg.get(L"wallRoot");lively=cfg.get(L"lively");layout=di::normalizeLayout(cfg.num(L"layout",0,0,4));navTop=cfg.num(L"navTop",1,0,1);navLabels=cfg.num(L"navLabels",0,0,1);showGreeting=cfg.num(L"showGreeting",0,0,1);closeOutside=cfg.num(L"closeOutside",1,0,1);gifPath=cfg.get(L"musicGif");recordingExe=cfg.get(L"recordingExe");recordingDir=cfg.get(L"recordingDir");recordingFps=cfg.num(L"recordingFps",30,15,60);material=cfg.num(L"material",0,0,4);style=di::normalizeStyle(cfg.num(L"style",0,0,4));wallMode=cfg.num(L"wallMode",4,0,5);amp=cfg.num(L"amp",5,0,14);wavelength=cfg.num(L"wavelength",25,12,80);speed=cfg.num(L"speed",80,0,250);stroke=cfg.num(L"stroke",4,1,12);radius=cfg.num(L"radius",26,8,38);opacity=cfg.num(L"opacity",96,35,100);BOOL sysMotion=TRUE;SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&sysMotion,0);animations=cfg.num(L"animations",sysMotion?1:0,0,1);motion=cfg.num(L"motion",100,25,200);autoHide=cfg.num(L"autoHide",1,0,1);lyricOpt=cfg.num(L"lyrics",0,0,1);clipOpt=cfg.num(L"clipboard",0,0,1);accent=(unsigned)cfg.num(L"accent",ACC,0,0xffffff);clockColor=(unsigned)cfg.num(L"clockColor",0xb11b21,0,0xffffff);focusMinutes=cfg.num(L"focusMinutes",25,1,180);timerMinutes=cfg.num(L"timerMinutes",10,1,180);media.lyrics(lyricOpt);weatherCity=cfg.get(L"weatherCity");if(!weatherCity.empty())weather.set(weatherCity);std::wistringstream in(cfg.get(L"tasks"));std::wstring t;while(std::getline(in,t,L'|'))if(!t.empty())tasks.push_back(t);refreshWall();refreshGlass();loadDashboard();}
 void refreshGlass(){wchar_t b[32768]{};if(SystemParametersInfoW(SPI_GETDESKWALLPAPER,(UINT)std::size(b),b,0)){if(glassPath!=b&&cv)cv->images.erase(glassPath);glassPath=b;}}
 di::ClipHistory clipHistory;size_t clipEpoch=0;
 struct ShelfEntry { std::wstring path;di::ShelfKind kind; };
 std::vector<ShelfEntry> shelfEntries;
 struct FilePanelState{
  di::FileSelection selection;
  std::vector<std::wstring> paths;
  std::wstring search;
  int filter=-1;
  std::wstring anchor;
  size_t revision=0;
 };
 FilePanelState shelfFiles,clipboardFiles;
 std::array<bool,6> shelfCollapsed{};bool activeFileClipboard=false;
 std::vector<ShelfEntry> shelfUndo;
 std::vector<std::wstring> clipboardUndo;
 std::optional<bool> editingTransferSearch;
 bool selectTransferSearch=false;
 struct FileRowHit{size_t index,revision;D2D1_RECT_F body,check;bool clipboard;};
 std::vector<FileRowHit> fileRows;
 struct FileSectionLayout{float top=0,listTop=0,bottom=0;size_t revision=0;};
 FileSectionLayout fileSections[2]{};
 std::optional<bool> transferJump;
 D2D1_RECT_F fileViewport{};
  // Enabled "Copy selected" target per section, shared by input and UI checks.
  D2D1_RECT_F transferCopyButton[2]{};
 struct FileMarquee{
  POINT clientStart,clientEnd;
  float x,y; // Anchor in list coordinates, including scroll.
  std::optional<size_t> check;
  bool clipboard,moved=false;
  size_t revision;
  bool additive=false;
 };
 std::optional<FileMarquee> fileMarquee;
 std::optional<di::ClipItem> pendingTransfer;POINT transferStart{};
 D2D1_RECT_F pendingTransferHit{};
 std::function<void()> pendingTransferClick;
 bool draggingTransfer=false,hideForFileTransfer=false,suppressTransferClick=false,pendingClipboard=false;
 std::wstring transferStatus,startupStatus;
 di::StartupState signIn=di::StartupState::Unavailable;
 std::filesystem::path signInFolder,signInExecutable;
 unsigned manualAccent=ACC;int colorSource=0;
 std::optional<unsigned> wallpaperSeed,artworkSeed;
 std::vector<di::Snippet> snippets;
 di::Snippet snippetDraft,snippetUndo;
 size_t snippetUndoAt=0;
 bool snippetEditing=false,snippetUndoAvailable=false,snippetsLoaded=false;
 std::wstring snippetStatus;
 HWND snapGuides{};
 RECT snapArea{};
 std::vector<int> snapVertical,snapHorizontal;
 void saveTasks(){std::wstring s;for(auto&t:tasks){auto z=t;std::replace(z.begin(),z.end(),L'|',L'/');s+=z+L"|";}cfg.put(L"tasks",s);}
 void refreshWall(){if(cv)cv->images.clear();videoPosters.reset();lib=di::scan(wallRoot);if(!lib.contains(folder))folder=lib.empty()?L"":lib.begin()->first;folderStart=0;dirty=true;}
 void moveFolder(int delta){if(lib.empty())return;std::vector<std::wstring> f;for(auto& [k,v]:lib)f.push_back(k);int i=(int)(std::find(f.begin(),f.end(),folder)-f.begin());i=(i+delta+(int)f.size())%(int)f.size();folder=f[i];folderStart=std::min((size_t)i,f.size()>4?f.size()-4:0);carouselShift=0;dirty=true;}
 std::vector<int> navOrder=configuredFavorites();
 int defaultPage(){return media.get().playing?1:cfg.num(L"startToday",0,0,1)?9:0;}
 void endEdit(bool save,bool explicitSubmit=false){if(!commitEdit)return;auto f=std::move(commitEdit);bool secret=editKey==L"wifiPassword";auto v=editBuffer;if(secret&&!editBuffer.empty())SecureZeroMemory(editBuffer.data(),editBuffer.size()*sizeof(wchar_t));for(auto& ch:v)if(ch==L'\r'||ch==L'\n')ch=L' ';commitEdit={};editKey.clear();editBuffer.clear();editAll=false;if(save&&(!secret||explicitSubmit))f(v);if(secret&&!v.empty())SecureZeroMemory(v.data(),v.size()*sizeof(wchar_t));dirty=true;}
 void navigate(int i,bool mini=false){
  if(karaokeOpen)return;if(i==2)i=1;hoverPlayer=mini;
  if(draggingTransfer)return;
  pendingKeyboardPage.reset();
  cancelFileMarquee();cancelPendingTransfer();
  editingTransferSearch.reset();
  if(hwnd&&GetForegroundWindow()!=hwnd)desktopVisible();endEdit(true);closeRecorderMenu();
  const int requested=(i+pageCount)%pageCount;
  const int next=di::canonicalPanel(requested);
  // Clipboard is no longer a destination of its own; its saved route lands on
  // the Clipboard section of the combined Shelf.
  transferJump.reset();
  if(next==12){activeFileClipboard=requested==11;if(requested==11)transferJump=true;}
  if(next==0){dashboardRoute(requested);powerConfirm=-1;powerStatus.clear();}
  pageResizing=expanded&&next!=page;
  oldNavMarker=navMarker;
  footerDelta=static_cast<int>(std::find(navOrder.begin(),navOrder.end(),next)-std::find(navOrder.begin(),navOrder.end(),page));
  if(footerDelta>tabCount/2)footerDelta-=tabCount;
  if(footerDelta<-(tabCount/2))footerDelta+=tabCount;
  transitionDirection=footerDelta<0?-1:1;
  oldNavHits.clear();
  if(pageResizing&&sceneReady)oldNavHits.assign(hits.begin(),hits.begin()+std::min(navHitCount,hits.size()));
  quickOpen=false;focusIndex=-1;
  if(next==3&&page!=3)wallReturn=page;
  if(next==8&&page!=8){controlView=0;controlService.refreshSystem();controlService.scanWifi(false);controlService.scanBt();}
  if(next==14){powerConfirm=-1;powerStatus.clear();}
  for(int k=0;k<tabCount;k++)if(navOrder[k]==next)navBank=k/5;
  if(next==4&&page!=4)widgetEditing=false;
  manualHidden=false;if(hwnd&&!hidden)ShowWindow(hwnd,SW_SHOWNOACTIVATE);
  reveal.close();opening=!expanded;navOnly=false;profileEditing=false;carouselShift=0;
  if(!expanded||next!=page){sceneReady=false;pageMotion=animations?0.f:1.f;scroll=wantedScroll=maxScroll=0;wheelRemainder=0;wheelRoute=-1;}
  page=next;expanded=true;dirty=true;geometry();if(hwnd&&!hidden)SetForegroundWindow(hwnd);
 }
 void openDefault(){navigate(defaultPage());}
 void backWalls(){navigate(wallReturn==3?0:wallReturn);}
 void hideManual(){if(karaokeOpen)return;collapse();manualHidden=true;reveal.close();ShowWindow(hwnd,SW_HIDE);}
 void showNavigation(){reveal.close();endEdit(true);cancelPendingTransfer();cancelFileMarquee();editingTransferSearch.reset();focusIndex=-1;navOnly=true;expanded=false;geometry();dirty=true;SetForegroundWindow(hwnd);}
 void collapse(bool immediate=false){
  if(karaokeOpen)return;hoverPlayer=false;hoverSince=0;
  cancelFileMarquee();cancelPendingTransfer();
  editingTransferSearch.reset();
  paletteFullscreenOverride=false;palettePreviousWindow=nullptr;
  reveal.close();closeRecorderMenu();pageResizing=false;sceneReady=false;endEdit(true);quickOpen=false;focusIndex=-1;pendingNav={};pendingKeyboardPage.reset();oldNavHits.clear();opening=false;expanded=false;navOnly=false;profileEditing=false;scroll=wantedScroll=maxScroll=0;wheelRemainder=0;wheelRoute=-1;
  if(immediate&&cv)cv->scene.Reset();
  geometry();
  if(immediate){outgoingScene.Reset();morphElapsed=1;curW=restW;curH=restH;}
  dirty=true;
 }

 mutable std::array<unsigned,4> colorKey{~0u,0,0,0};
 mutable di::AppearancePalette cachedColors{};
 const di::AppearancePalette& colors()const{
  auto seed=colorSource==1?wallpaperSeed:colorSource==2?artworkSeed:std::optional<unsigned>{};
  const auto key=std::array{static_cast<unsigned>(material),manualAccent,seed.value_or(~0u),
                            colorSource==3?wallpaperSeed.value_or(0xAEB6C3u):~0u};
  if(key!=colorKey){
   cachedColors=di::appearancePalette(material,seed?di::mixColor(*seed,0xffffff,.35):manualAccent,wallpaperSeed,colorSource==3);
   colorKey=key;
  }
  return cachedColors;
 }
 bool light(){return material==di::LightMaterial;}
 // This DirectComposition window has no shape-clipped system backdrop. A white
 // veil provides legibility without sampling the desktop or blurring wallpaper in its place.
 float surfaceAlpha(){return static_cast<float>(di::appearanceSurfaceAlpha(material,opacity,expanded));}
 void selectMaterial(int value){
  const auto choice=di::materialForSaved(value);
  if(cfg.put(L"material",choice)){material=choice;if(choice==di::GlassMaterial)refreshGlass();dirty=true;}
 }
 Color buttonInk(){return rgb(colors().ink);}
 int lastHover=-2;int hoverId(){if(!pointerInside)return -2;float x=pointer.x/scale(),y=pointer.y/scale();for(size_t i=hits.size();i-->0;){auto&r=hits[i].r;if(x>=r.left&&x<r.right&&y>=r.top&&y<r.bottom)return (int)i;}for(size_t i=sliders.size();i-->0;){auto&r=sliders[i].r;if(x>=r.left&&x<=r.right&&y>=r.top&&y<=r.bottom)return 100000+(int)i;}return -1;}
 bool hover(D2D1_RECT_F r){float x=pointer.x/scale(),y=pointer.y/scale();return pointerInside&&x>=r.left&&x<r.right&&y>=r.top&&y<r.bottom;}
 
 Color bg(){return rgb(colors().panel,surfaceAlpha());}
 Color card(){return rgb(colors().card);}
 Color hoverCard(){return rgb(colors().hover);}
 Color text(){return rgb(colors().text);}
 Color muted(){return rgb(colors().muted);}
 
 Color ac(){return rgb(colors().accent);}
 float scale(){return hwnd?std::max(1.f,GetDpiForWindow(hwnd)/96.f):1.f;}
 bool side(){return false;}
 bool attached(){return layout==1&&(!expanded||(!centerPanels&&page!=3));}
 // The HWND/swap chain is sized once for the largest panel and kept while expanded, so switching panels of
 // different sizes never resizes the window or swap chain; only the drawn content (and its hit area) changes.
 int xOffset(int width)const{return di::centeredPixelOffset(monitor.right-monitor.left,curW,width);}
 int panelTop(int height)const{
  di::CaptureBounds work{0,0,monitor.right-monitor.left,monitor.bottom-monitor.top};
  return (targetCentered?di::centeredPanelBounds(work,1,height):di::anchoredBounds(work,1,height,targetGap,targetBottom)).top;
 }
 int hostTop()const{
  if(centerPanels)return 0;
  const int resting=panelTop(restH);
  if(morphElapsed>=1)return resting;
  const int end=panelTop(targetH);
  return std::clamp(resting,std::max(startTop+startH,end+targetH)-curH,std::min(startTop,end));
 }
 di::CaptureBounds viewport()const{
  const double t=std::clamp(di::caelestiaSpatial(morphElapsed),0.,1.);
  const int w=di::morphExtent(startW,targetW,t),h=di::morphExtent(startH,targetH,t);
  const int x=xOffset(w),y=static_cast<int>(std::lround(std::lerp(double(startTop),double(panelTop(targetH)),t)))-hostTop();
  return {x,y,x+w,y+h};
 }
 int originX()const{return xOffset(targetW);}
 int originY()const{return panelTop(targetH)-hostTop();}
 static int sceneOffsetY(di::CaptureBounds view,int height,bool centered,bool bottom){
  return centered?view.top+(view.bottom-view.top-height)/2:bottom?view.bottom-height:view.top;
 }
 void geometry(){
  auto prior=viewport();const int priorTop=prior.top+hostTop();
  MONITORINFO m{sizeof m};if(!GetMonitorInfoW(MonitorFromWindow(hwnd,MONITOR_DEFAULTTOPRIMARY),&m))return;
  const bool workChanged=!EqualRect(&monitor,&m.rcWork);
  monitor=m.rcWork;
  const bool centered=expanded&&!navOnly&&centerPanels&&(!hoverPlayer||karaokeOpen),bottom=cfg.num(L"bottom",0,0,1)!=0,attach=attached();
  const float dpi=scale();const int gap=attach?0:std::max(4,cfg.num(L"gap",12,0,60));
  const int aw=int((monitor.right-monitor.left)/dpi),ah=int((monitor.bottom-monitor.top)/dpi);
  const int userW=cfg.num(L"panelWidth",0,0,1000),userH=cfg.num(L"panelHeight",0,0,1000);
  const auto sizeFor=[&](int p,bool panel,bool picker,bool editing){
   return di::panelSize(aw,ah,layout,p,panel,userW,userH,gap,navTop,navLabels,picker,editing);
  };
  auto z=sizeFor(page,expanded,navOnly,profileEditing);
  if(expanded&&page==0&&!navOnly&&!profileEditing&&!hoverPlayer&&!quickOpen){
   if(dashboardPower){z.w=std::min(480,std::max(1,aw-2*gap));z.h=std::min(powerConfirm>=0?190:(!powerStatus.empty()?148:122),std::max(1,ah-2*gap));}
   else if(dashboardFace==2){refreshSysInfo();const int drives=static_cast<int>(sysInfo.disks.size());
    z.w=std::min(dashboardSystemStyle?600:510,std::max(1,aw-2*gap));
    z.h=std::min(dashboardSystemStyle?std::max(282,225+drives*30):std::max(222,184+drives*24),std::max(1,ah-2*gap));}
  }
  if(expanded&&hoverPlayer&&!karaokeOpen){z.w=std::min(420,std::max(1,aw-2*gap));z.h=std::min(152,std::max(1,ah-2*gap));}
  if(!expanded&&!navOnly){
   auto now=clockNow();const int extra=2*di::badgeSideWidth(activities.idleBadges(now).size());
   const int available=std::max(1,aw-2*gap);
   const int custom=cfg.num(L"idleWidth",0,0,240);int base=std::max(66,custom?custom:72);
   auto kind=activities.idlePrimary(now);
   if(kind==di::Idle&&showGreeting)base=std::min(360,std::max(base,22+(int)(greeting.size()+username.size())*8));
   if(di::musicActivity(kind))base=std::max(base,420);
   if(kind==di::Recording||kind==di::Charging)base=std::max(base,136);
   if(kind==di::Focus||kind==di::Countdown||kind==di::Stopwatch)base=std::max(base,96);
   idleMainW=(float)std::max(1,std::min(base,std::max(1,available-extra)));z.w=std::min(available,(int)idleMainW+extra);
  }
  const auto pixels=[&](int n){return std::max(1,(int)std::lround(n*dpi));};
  const int nw=pixels(z.w),nh=pixels(z.h),ng=static_cast<int>(std::lround(gap*dpi));
  if(restW==0||workChanged||nw!=targetW||nh!=targetH||ng!=targetGap||centered!=targetCentered||
     bottom!=targetBottom||attach!=targetAttached||(pageResizing&&pageMotion==0&&morphElapsed>=1)){
   startW=targetW?prior.right-prior.left:nw;startH=targetH?prior.bottom-prior.top:nh;
   startTop=std::clamp(priorTop,0,std::max(0,static_cast<int>(monitor.bottom-monitor.top)-startH));
   outgoingCentered=targetCentered;outgoingBottom=targetBottom;outgoingAttached=targetAttached;
   targetW=nw;targetH=nh;targetGap=ng;targetCentered=centered;targetBottom=bottom;targetAttached=attach;
   restW=nw;restH=nh;
   if(expanded&&!navOnly&&!centerPanels)for(int p=0;p<pageCount;++p){
    auto size=sizeFor(p,true,false,p==0);restW=std::max(restW,pixels(size.w));restH=std::max(restH,pixels(size.h));
   }
   // An HWND move and a swap-chain present are separate compositor operations.
   // Keep both extents fixed from the collapsed frame through the centered open.
   if(centerPanels){
    restH=monitor.bottom-monitor.top;
    restW=std::max(nw,pixels(std::min(aw,680)));
    for(int p=0;p<pageCount;++p){
     auto size=di::panelSize(aw,ah,layout,p,true,userW,userH,0,navTop,navLabels);
     restW=std::max(restW,pixels(size.w));
    }
   }
   sceneReady=false;finishMorph=false;
   if(animations&&!workChanged&&cv&&cv->scene&&!drag&&curW){
    outgoingScene=cv->scene;outgoingPanel=scenePanel;outgoingFooter=sceneFooter;cv->scene.Reset();morphElapsed=0;
    curW=centerPanels?restW:std::max({curW,startW,restW});
    const int end=panelTop(targetH);
    curH=std::max(restH,std::max(startTop+startH,end+targetH)-std::min(startTop,end));
   }else{
    outgoingScene.Reset();morphElapsed=1;curW=restW;curH=restH;
   }
  }
  if(!cv)position();
 }

 di::CaptureBounds anchored(int width,int height,int gap){
  return di::anchoredBounds({monitor.left,monitor.top,monitor.right,monitor.bottom},width,height,gap,cfg.num(L"bottom",0,0,1)!=0);
 }
 void position(){
  const auto x=di::centeredPanelBounds({monitor.left,monitor.top,monitor.right,monitor.bottom},curW,curH).left;
  const int y=monitor.top+hostTop();
  RECT old{};GetWindowRect(hwnd,&old);
  if(old.left!=x||old.top!=y||old.right!=x+curW||old.bottom!=y+curH)
   SetWindowPos(hwnd,HWND_TOPMOST,x,y,curW,curH,SWP_NOACTIVATE|SWP_NOOWNERZORDER);
 }
 // Outside the settled shape, other processes must receive clicks and OLE drops.
 // Open up the region only while animating; repeat draws do not recreate it.
 RECT appliedInputBounds{};bool hasInputBounds=false;
 void syncInputBounds(bool settled){
  const bool limit=centerPanels&&settled;
  if(!limit){
   if(hasInputBounds&&SetWindowRgn(hwnd,nullptr,FALSE))hasInputBounds=false;
   return;
  }
  const auto v=viewport();const RECT r{v.left,v.top,v.right,v.bottom};
  if(hasInputBounds&&EqualRect(&r,&appliedInputBounds))return;
  if(auto region=CreateRectRgn(r.left,r.top,r.right,r.bottom)){
   if(SetWindowRgn(hwnd,region,FALSE)){appliedInputBounds=r;hasInputBounds=true;}
   else DeleteObject(region);
  }
 }
 bool updateVisibility(){
   bool blocked=hidden||manualHidden||hideForFileTransfer;
  bool keepOpen=expanded||navOnly||dialogOpen||selection.window||recorder.running()||static_cast<bool>(drag);
  bool over=false;
  if(revealOnHover&&!blocked&&!keepOpen){
   POINT pointer{};
   over=GetCursorPos(&pointer)&&di::insideBounds(anchored(targetW,targetH,targetGap),pointer.x,pointer.y);
  }
  bool show=hoverRevealState.update(revealOnHover,keepOpen,blocked,over,clockNow());
  if(show!=(IsWindowVisible(hwnd)!=FALSE)){
   if(show){
    // Present the current collapsed scene before exposing the window after a hidden layout change.
    if(revealOnHover&&!keepOpen&&cv){draw();dirty=false;}
    ShowWindow(hwnd,SW_SHOWNOACTIVATE);
   }else{
    pointerInside=false;lastHover=-2;
    ShowWindow(hwnd,SW_HIDE);
   }
   dirty=true;
  }
  return show;
 }

 struct ButtonVisual {float radius=0;Color color{};double at=0;};
 std::map<std::tuple<int,int,int,int,int>,ButtonVisual> buttonVisuals;
 bool buttonMotionPending=false;
 // Shared independent Caelestia-style control surface: primary/tonal roles and expressive pressed geometry.
 void buttonSurface(Canvas& c,D2D1_RECT_F r,bool active=false,bool session=false){
  const bool over=hover(r),pressed=over&&GetKeyState(VK_LBUTTON)<0;
  const float half=std::max(0.f,std::min(r.right-r.left,r.bottom-r.top)/2);
  const float rad=std::min(half,pressed?7.f:session?(over?half:18.f):active?half:over?half:14.f);
  Color target=active?ac():over?hoverCard():card();
  if(pressed){const Color overlay=active?buttonInk():ac();target.r=std::lerp(target.r,overlay.r,.12f);target.g=std::lerp(target.g,overlay.g,.12f);target.b=std::lerp(target.b,overlay.b,.12f);}
  if(!animations||musicPrefs.reducedMotion||morphElapsed<1){c.fill(r,target,rad);return;}
  const auto key=std::make_tuple(page,int(std::round(r.left)),int(std::round(r.top)),int(std::round(r.right-r.left)),int(std::round(r.bottom-r.top)));
  const double now=clockNow();
  if(buttonVisuals.size()>1024)std::erase_if(buttonVisuals,[now](const auto& entry){return now-entry.second.at>1.;});
  auto& v=buttonVisuals.try_emplace(key,ButtonVisual{rad,target,now}).first->second;
  const float q=static_cast<float>(1.-std::exp(-std::clamp(now-v.at,0.,.2)*24.));v.at=now;
  v.radius=std::lerp(v.radius,rad,q);v.color.r=std::lerp(v.color.r,target.r,q);v.color.g=std::lerp(v.color.g,target.g,q);v.color.b=std::lerp(v.color.b,target.b,q);v.color.a=std::lerp(v.color.a,target.a,q);
  const bool moving=std::abs(v.radius-rad)>.12f||std::abs(v.color.r-target.r)+std::abs(v.color.g-target.g)+std::abs(v.color.b-target.b)+std::abs(v.color.a-target.a)>.005f;
  if(!moving){v.radius=rad;v.color=target;}buttonMotionPending|=moving;
  c.fill(r,v.color,std::clamp(v.radius,0.f,half));
 }
 void button(Canvas&c,float x,float y,float w,float h,const std::wstring& s,std::function<void()> fn,bool active=false){if(w<=0||h<=0)return;auto r=rect(x,y,w,h);buttonSurface(c,r,active);c.text(s,rect(x+4,y,w-8,h),13,active?buttonInk():text(),active,true);hits.push_back({r,std::move(fn)});}
 void title(Canvas&c,float x,float y,float w,const std::wstring& t,const std::wstring& sub=L""){c.text(t,rect(x,y,w,33),25,text(),true);if(!sub.empty())c.text(sub,rect(x,y+34,w,23),12,muted());}
 void row(Canvas&c,float x,float y,float w,const std::wstring& k,const std::wstring& v){c.fill(rect(x,y,w,32),card(),8);c.text(k,rect(x+12,y,w*.34f-12,32),12,muted());c.text(v,rect(x+w*.34f,y,w*.66f-12,32),13,text());}
 void setting(Canvas&c,float x,float&y,float w,const std::wstring& k,const std::wstring& v,std::function<void()> f){auto r=rect(x,y,w,40);buttonSurface(c,r);c.text(k,rect(x+12,y,w*.52f-12,40),13,text());c.text(v,rect(x+w*.52f,y,w*.48f-27,40),12,muted());c.text(L"›",rect(x+w-25,y,20,40),18,muted(),false,true);hits.push_back({r,std::move(f)});y+=46;}
 
 void icon(Canvas& c,int id,D2D1_RECT_F r,Color col){float x=(r.left+r.right)/2,y=(r.top+r.bottom)/2;auto l=[&](float a,float b,float u,float v){c.line(x+a,y+b,x+u,y+v,col,1.8f);};auto box=[&](float a,float b,float w,float h){c.outline(rect(x+a,y+b,w,h),col,2,1.6f);};switch(id){case 0:c.outline(rect(x-4,y-9,8,8),col,4,1.7f);c.outline(rect(x-8,y+1,16,8),col,4,1.7f);break;case 1:l(-2,-7,-2,6);l(-2,-7,6,-9);l(6,-9,6,2);c.dot(x-5,y+6,3,col);c.dot(x+3,y+2,3,col);break;case 2:for(int i=-6;i<=6;i+=6)l(-8,static_cast<float>(i),i==0?3.f:8.f,static_cast<float>(i));break;case 3:box(-9,-7,18,14);c.dot(x+4,y-3,2,col);l(-8,5,-2,-1);l(-2,-1,3,5);break;case 4:for(int i=0;i<4;i++)box(static_cast<float>(-8+(i%2)*9),static_cast<float>(-8+(i/2)*9),7,7);break;case 5:l(-8,-5,8,-5);l(-8,5,8,5);c.dot(x-3,y-5,3,col);c.dot(x+4,y+5,3,col);break;case 6:c.outline(rect(x-7,y-7,14,14),col,7,2);for(int i=0;i<8;i++){float a=i*3.14159f/4;l(7*cos(a),7*sin(a),10*cos(a),10*sin(a));}break;case 7:{D2D1_MATRIX_3X2_F old;c.d->GetTransform(&old);c.d->SetTransform(D2D1::Matrix3x2F::Rotation(45,{x,y})*old);c.outline(rect(x-8,y-8,16,16),col,4,1.3f);c.fill(rect(x-2.3f,y-5.6f,4.6f,8.5f),col,1.8f);l(-2,3,0,6);l(0,6,2,3);c.d->SetTransform(old);break;}case 8:l(-6,-7,-6,7);l(6,-7,-3,0);l(-3,0,6,7);break;case 9:l(-4,-7,-4,7);l(-4,-7,7,0);l(7,0,-4,7);break;case 10:l(-5,-7,-5,7);l(5,-7,5,7);break;case 11:l(6,-7,6,7);l(-6,-7,3,0);l(3,0,-6,7);break;case 12:l(-6,-6,6,6);l(6,-6,-6,6);break;case 13:c.dot(x,y,6,col);break;case 14:box(-6,-6,12,12);break;case 15:l(-8,0,7,0);l(1,-6,7,0);l(7,0,1,6);break;case 16:c.outline(rect(x-8,y-8,16,16),col,8,1.7f);l(0,-5,0,0);l(0,0,4,2);break;case 18:l(7,0,-7,0);l(-7,0,-1,-6);l(-7,0,-1,6);break;case 19:box(-8,-7,16,15);l(-8,-2,8,-2);l(-4,-9,-4,-5);l(4,-9,4,-5);break;case 20:l(-8,7,-8,-1);l(-2,7,-2,-6);l(4,7,4,-3);l(9,7,9,-9);break;case 21:box(-7,-6,14,15);box(-3,-9,6,4);l(-4,0,4,0);l(-4,4,3,4);break;case 22:box(-9,-5,18,12);l(-9,-5,-9,-8);l(-9,-8,-2,-8);l(-2,-8,0,-5);break;case 24:for(int i=0;i<3;i++){float a=static_cast<float>(8-i*3), yy=static_cast<float>(-6+i*3);l(-a,yy,0,yy-2);l(0,yy-2,a,yy);}c.dot(x,y+6,1.8f,col);break;case 25:l(0,-9,0,9);l(0,-9,6,-4);l(6,-4,-6,5);l(-6,-5,6,4);l(6,4,0,9);break;case 26:l(-7,4,-7,-4);l(-7,-4,-3,-4);l(-3,-4,2,-8);l(2,-8,2,8);l(2,8,-3,4);l(-3,4,-7,4);l(5,-4,8,0);l(8,0,5,4);break;case 27:box(-3,-8,6,11);l(-7,0,-7,4);l(-7,4,0,7);l(0,7,7,4);l(7,4,7,0);l(0,7,0,10);break;case 28:c.outline(rect(x-6,y-6,12,12),col,6,1.6f);l(0,-8,0,-5);l(0,5,0,8);l(-8,0,-5,0);l(5,0,8,0);break;case 23:c.outline(rect(x-8,y-7,16,16),col,8,1.7f);l(0,-10,0,0);break;default:c.dot(x,y,3,col);}}
 void iconButton(Canvas&c,float x,float y,float w,float h,int id,std::function<void()> f,bool active=false,const std::wstring& label=L""){auto r=rect(x,y,w,h);auto col=active?buttonInk():ac();buttonSurface(c,r,active);icon(c,id,label.empty()?r:rect(x+5,y,29,h),col);if(!label.empty())c.text(label,rect(x+33,y,w-38,h),12,active?buttonInk():text());hits.push_back({r,std::move(f)});}
 void section(Canvas& c,float x,float& y,float w,const std::wstring& t){c.text(upper(t),rect(x+2,y,w-4,23),11,ac(),true);y+=26;}
 void slider(Canvas& c,float x,float& y,float w,const std::wstring& label,int val,int lo,int hi,std::function<void(int)> f){c.text(label,rect(x+2,y,w-64,22),13,text());c.text(std::to_wstring(val),rect(x+w-60,y,58,22),12,ac(),true,true);auto r=rect(x+6,y+26,w-12,18);float q=(float)di::clamp((val-lo)/double(hi-lo),0,1);c.fill(rect(r.left,r.top+5,r.right-r.left,8),rgb(accent,.19f),4);if(q>0)c.fill(rect(r.left,r.top+5,(r.right-r.left)*q,8),ac(),4);c.dot(r.left+(r.right-r.left)*q,r.top+9,7,ac());sliders.push_back({r,[=](float v){f(di::sliderValue(v,lo,hi));},[=](int n)mutable{val=di::wheelValue(val,lo,hi,n);f(val);}});y+=49;}
 void cfgSlider(Canvas& c,float x,float&y,float w,const wchar_t* key,const std::wstring& label,int def,int lo,int hi,bool resize=false){slider(c,x,y,w,label,cfg.num(key,def,lo,hi),lo,hi,[this,key,resize](int v){cfg.put(key,v);if(resize)geometry();dirty=true;});}
 void refSlider(Canvas& c,float x,float&y,float w,const wchar_t* key,const std::wstring&label,int&val,int lo,int hi,bool resize=false){auto ptr=&val;slider(c,x,y,w,label,val,lo,hi,[this,key,ptr,resize](int v){*ptr=v;cfg.put(key,v);if(resize)geometry();dirty=true;});}
 void toggle(Canvas& c,float x,float& y,float w,const std::wstring& label,bool on,std::function<void()> f){auto r=rect(x,y,w,36);c.text(label,rect(x+2,y,w-55,36),13,text());c.fill(rect(x+w-44,y+8,40,21),on?ac():card(),11);c.dot(x+w-(on?15:33),y+18.5f,8,on?buttonInk():muted());hits.push_back({r,std::move(f)});y+=40;}
 void field(Canvas&c,float x,float& y,float w,const std::wstring& key,const std::wstring&label,const std::wstring&val,std::function<void(std::wstring)> save){c.text(label+(commitEdit&&editKey==key?L"  ·  Enter to save / Esc to cancel":L""),rect(x+2,y,w,21),12,muted());y+=23;auto r=rect(x,y,w,35);bool active=commitEdit&&editKey==key;c.fill(r,card(),10);if(active)c.outline(r,ac(),10,1.5f);c.text(active?(key==L"wifiPassword"?std::wstring(editBuffer.size(),L'•'):editBuffer)+L" │":val.empty()?L"Click to enter":val,rect(x+10,y,w-20,35),14,active?ac():text());hits.push_back({r,[this,key,val,save]{endEdit(true);editKey=key;editBuffer=val;editAll=true;commitEdit=save;SetFocus(hwnd);}});y+=43;}
 void strField(Canvas&c,float x,float&y,float w,const wchar_t* key,const std::wstring&label,std::wstring&value,std::function<void()> changed={}){auto ptr=&value;field(c,x,y,w,key,label,value,[this,key,ptr,changed](std::wstring v){*ptr=v;cfg.put(key,v);if(changed)changed();});}
 void colorPicker(Canvas& c,float x,float&y,float w,const wchar_t* key,unsigned& value){auto ptr=&value;wchar_t hex[16];swprintf(hex,16,L"#%06X",value);c.fill(rect(x,y,34,24),rgb(value),8);c.text(hex,rect(x+44,y,w-44,24),13,text(),true,false,L"Consolas");y+=32;const unsigned sw[]={0xB9E5CC,0xB4C8FF,0xE9B5D4,0xE5CB95,0xB11B21,0xFFFFFF};float cw=w/6;for(int i=0;i<6;i++){auto r=rect(x+i*cw,y,cw-5,25);c.fill(r,rgb(sw[i]),12);if(value==sw[i])c.outline(r,text(),12,2);hits.push_back({r,[this,key,ptr,v=sw[i]]{*ptr=v;cfg.put(key,(int)v);if(ptr==&manualAccent)setColorSource(0);}});}y+=31;for(int ch=0;ch<3;ch++){int shift=16-8*ch;slider(c,x,y,w,ch==0?L"Red":ch==1?L"Green":L"Blue",(value>>shift)&255,0,255,[this,key,ptr,shift](int v){*ptr=(*ptr&~(255u<<shift))|((unsigned)v<<shift);cfg.put(key,(int)*ptr);if(ptr==&manualAccent)setColorSource(0);});}}
 std::wstring choose(bool folder=false){dialogOpen=true;auto p=pick(hwnd,folder);dialogOpen=false;SetForegroundWindow(hwnd);return p;}
 std::filesystem::path assetFolder()const{return std::filesystem::path(cfg.path).parent_path()/L"assets";}
 bool importAsset(const wchar_t* key,std::wstring& selection,const std::wstring& path,di::PersonalAsset kind,bool report){
  if(path.empty())return false;
  const auto folder=assetFolder();
  if(di::managedPersonalAsset(path,folder,kind)&&path==selection)return true;
  ComPtr<IWICBitmapDecoder> d;ComPtr<IWICBitmapFrameDecode> f;ComPtr<IWICFormatConverter> converted;UINT w=0,h=0;
  WICRect sample{0,0,1,1};BYTE pixel[4]{};
  if(FAILED(gfx.wic->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&d))||
     FAILED(d->GetFrame(0,&f))||FAILED(f->GetSize(&w,&h))||!w||!h||
     FAILED(gfx.wic->CreateFormatConverter(&converted))||
     FAILED(converted->Initialize(f.Get(),GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom))||
     FAILED(converted->CopyPixels(&sample,4,sizeof pixel,pixel))){
   if(report)MessageBoxW(hwnd,L"This image could not be opened. Your previous selection was kept.",L"DIsland",MB_OK|MB_ICONWARNING);
   return false;
  }
  auto saved=di::importPersonalAsset(path,folder,kind);
  if(!saved||!cfg.put(key,saved->wstring())){
   if(saved&&*saved!=path){std::error_code e;std::filesystem::remove(*saved,e);}
   if(report)MessageBoxW(hwnd,L"The image could not be saved. Your previous selection was kept.",L"DIsland",MB_OK|MB_ICONWARNING);
   return false;
  }
  if(kind==di::PersonalAsset::MusicGif)gif.reset();
  selection=saved->wstring();dirty=true;return true;
 }
 void file(const wchar_t* k,std::wstring& s){
  auto p=choose();if(p.empty())return;
  if(!wcscmp(k,L"profile"))importAsset(k,s,p,di::PersonalAsset::Profile,true);
  else if(!wcscmp(k,L"musicGif"))importAsset(k,s,p,di::PersonalAsset::MusicGif,true);
  else if(cfg.put(k,p)){s=p;dirty=true;}
 }
 void root(){auto p=choose(true);if(!p.empty()){wallRoot=p;cfg.put(L"wallRoot",p);refreshWall();}}

 std::wstring selected(){if(!lib.contains(folder)||lib[folder].empty())return {};auto&v=lib[folder];auto&i=indices[folder];i%=v.size();return v[i].wstring();}
 void step(int d){if(!lib.contains(folder))return;auto n=lib[folder].size();if(n){indices[folder]=(indices[folder]+(d>0?1:n-1))%n;if(n>1)carouselShift=animations?(d>0?1.f:-1.f):0.f;}dirty=true;}
 void apply(){auto p=selected();if(p.empty())return;if(di::video(p)){if(lively.empty()){videoStatus=L"Select installed Lively executable in Settings first";dirty=true;return;}videoStatus=launch(lively,L"setwp --file "+quote(p))?L"Sent to Lively; check Lively for playback status":L"Could not start Lively";}else{if(!lively.empty()&&cfg.num(L"livelyActive",0,0,1))launch(lively,L"closewp --monitor -1");bool anim=animations&&cfg.num(L"wallTransition",1,0,1)&&desktopLast&&GetForegroundWindow()==hwnd&&!recorder.running();if(anim)reveal.capture(hwnd);status=staticWallpaper(p,wallMode)?L"Wallpaper applied":L"Windows wallpaper API failed";if(status==L"Wallpaper applied"){reveal.start();wallpaperChanged();if(colorSource==1||colorSource==3)wallpaperSeed=samplePalette(p);}else reveal.close();cfg.put(L"livelyActive",0);}if(di::video(p)&&videoStatus.starts_with(L"Sent"))cfg.put(L"livelyActive",1);dirty=true;}
 void randomWall(){if(!lib.contains(folder))return;auto&v=lib[folder];if(v.empty())return;std::mt19937 r(std::random_device{}());indices[folder]=std::uniform_int_distribution<size_t>(0,v.size()-1)(r);dirty=true;}
 std::optional<unsigned> samplePalette(const std::wstring& p){
  if(p.empty())return {};
  ComPtr<IWICBitmapDecoder> dec;ComPtr<IWICBitmapFrameDecode> f;ComPtr<IWICBitmapScaler> sc;ComPtr<IWICFormatConverter> conv;
  if(FAILED(gfx.wic->CreateDecoderFromFilename(p.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&dec))||
     FAILED(dec->GetFrame(0,&f))||FAILED(gfx.wic->CreateBitmapScaler(&sc))||
     FAILED(sc->Initialize(f.Get(),24,24,WICBitmapInterpolationModeFant))||
     FAILED(gfx.wic->CreateFormatConverter(&conv))||
     FAILED(conv->Initialize(sc.Get(),GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)))return {};
  BYTE bytes[24*24*4];if(FAILED(conv->CopyPixels(nullptr,96,sizeof bytes,bytes)))return {};
  struct Bin{unsigned weight=0,r=0,g=0,b=0;};std::array<Bin,512> bins{};
  for(size_t i=0;i<sizeof bytes;i+=4){
   const unsigned b=bytes[i],g=bytes[i+1],r=bytes[i+2],hi=std::max({r,g,b}),lo=std::min({r,g,b});
   if(hi<25||bytes[i+3]<200)continue;
   const unsigned weight=12+(hi-lo)*2;auto& q=bins[(r/32)*64+(g/32)*8+b/32];
   q.weight+=weight;q.r+=r*weight;q.g+=g*weight;q.b+=b*weight;
  }
  const auto q=*std::max_element(bins.begin(),bins.end(),[](auto a,auto b){return a.weight<b.weight;});
  if(!q.weight)return {};
  return ((q.r/q.weight)<<16)|((q.g/q.weight)<<8)|(q.b/q.weight);
 }
 void setColorSource(int source){
  colorSource=source;cfg.put(L"accentSource",source);
  if(source==1||source==3){refreshGlass();wallpaperSeed=samplePalette(glassPath);}
  if(source==2){auto m=media.get();artworkSeed=samplePalette(m.art);lastPalette=m.art;}
  dirty=true;
 }
 void wallpaperChanged(){
  refreshGlass();if(cv&&!glassPath.empty())cv->images.erase(glassPath);
  if(colorSource==1||colorSource==3)wallpaperSeed=samplePalette(glassPath);
  dirty=true;
 }
 std::filesystem::path snippetFile()const{return std::filesystem::path(cfg.path).parent_path()/L"snippets.txt";}
 static std::wstring trimSnippet(std::wstring value){
  auto space=[](wchar_t ch){return ch==L' '||ch==L'\t'||ch==L'\r'||ch==L'\n';};
  while(!value.empty()&&space(value.front()))value.erase(value.begin());
  while(!value.empty()&&space(value.back()))value.pop_back();
  return value;
 }
 void loadSnippets(){
  if(snippetsLoaded)return;snippetsLoaded=true;
  std::error_code sizeError;
  const auto fileSize=std::filesystem::file_size(snippetFile(),sizeError);
  if(!sizeError&&fileSize>di::maxSnippetFileBytes){snippetStatus=L"snippets.txt is too large to read.";return;}
  std::ifstream in(snippetFile(),std::ios::binary);
  if(!in){
   std::error_code ec;if(std::filesystem::exists(snippetFile(),ec))snippetStatus=L"Could not read snippets.txt.";
   return;
  }
  std::string raw((std::istreambuf_iterator<char>(in)),{});
  if(raw.size()>=3&&static_cast<unsigned char>(raw[0])==0xef&&static_cast<unsigned char>(raw[1])==0xbb&&static_cast<unsigned char>(raw[2])==0xbf)raw.erase(0,3);
  if(!di::deserializeSnippets(utf8(raw),snippets))snippetStatus=L"Some saved snippets could not be read.";
 }
 bool writeSnippets(const std::vector<di::Snippet>& list){
  const std::filesystem::path path=snippetFile();const std::wstring temp=path.wstring()+L".tmp";
  std::error_code folderError;std::filesystem::create_directories(path.parent_path(),folderError);
  std::ofstream out(std::filesystem::path(temp),std::ios::binary|std::ios::trunc);
  if(!out){snippetStatus=L"Could not write snippets.txt.";return false;}
  const auto data=utf8(di::serializeSnippets(list));
  out.write(data.data(),static_cast<std::streamsize>(data.size()));out.close();
  if(!out){std::error_code ec;std::filesystem::remove(temp,ec);snippetStatus=L"Could not finish writing snippets.txt.";return false;}
  if(!MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
   std::error_code ec;std::filesystem::remove(temp,ec);snippetStatus=L"Could not replace snippets.txt.";return false;
  }
  return true;
 }
 bool commitSnippets(std::vector<di::Snippet> next,const wchar_t* success){
  if(!writeSnippets(next)){dirty=true;return false;}
  snippets=std::move(next);snippetStatus=success?success:L"";dirty=true;return true;
 }
 void beginSnippet(){
  endEdit(true);snippetEditing=true;snippetDraft={};snippetStatus.clear();dirty=true;
 }
 void saveSnippetDraft(){
  endEdit(true);
  auto text=trimSnippet(snippetDraft.text),name=trimSnippet(snippetDraft.name);
  if(text.empty()){snippetStatus=L"Enter snippet text before saving.";dirty=true;return;}
  if(snippets.size()>=di::maxSnippets){snippetStatus=L"Remove a snippet before adding another.";dirty=true;return;}
  if(text.size()>di::maxSnippetText)text.resize(di::maxSnippetText);
  if(name.empty())name=text.substr(0,std::min<size_t>(32,text.size()));
  if(name.size()>di::maxSnippetName)name.resize(di::maxSnippetName);
  std::vector<di::Snippet> next=snippets;next.push_back({name,text});
  if(commitSnippets(std::move(next),L"Snippet saved.")){snippetEditing=false;snippetDraft={};}
 }
 void copySnippet(const di::Snippet& snippet){
  if(copyClip(hwnd,di::ClipItem::fromText(snippet.text)))snippetStatus=L"Copied: "+snippet.name;
  else snippetStatus=L"Could not copy this snippet.";
  dirty=true;
 }
 void removeSnippet(size_t index){
  if(index>=snippets.size())return;
  std::vector<di::Snippet> next=snippets;auto removed=next[index];next.erase(next.begin()+index);
  if(commitSnippets(std::move(next),L"Snippet removed.")){
   snippetUndo=std::move(removed);snippetUndoAt=index;snippetUndoAvailable=true;
  }
 }
 void undoSnippet(){
  if(!snippetUndoAvailable)return;
  if(snippets.size()>=di::maxSnippets){snippetStatus=L"Remove a snippet before undoing.";dirty=true;return;}
  std::vector<di::Snippet> next=snippets;
  next.insert(next.begin()+std::min(snippetUndoAt,next.size()),snippetUndo);
  if(commitSnippets(std::move(next),L"Snippet restored."))snippetUndoAvailable=false;
 }
 void loadReleaseSettings(){
  musicPrefs.load(cfg);
  material=di::materialForSaved(cfg.num(L"material",di::DarkMaterial,-1,5));
  manualAccent=accent;colorSource=cfg.num(L"accentSource",0,0,3);
  if(colorSource==1||colorSource==3)wallpaperSeed=samplePalette(glassPath);
  clipHistory.setEnabled(clipOpt);clipHistory.setRichEnabled(cfg.num(L"clipboardRich",0,0,1)!=0);
  signInFolder=di::startupFolder();signInExecutable=di::executablePath();
  signIn=di::startupState(signInFolder,signInExecutable);
  importAsset(L"profile",profile,profile,di::PersonalAsset::Profile,false);
  {std::error_code ec;if(!std::filesystem::is_directory(gifPath,ec))importAsset(L"musicGif",gifPath,gifPath,di::PersonalAsset::MusicGif,false);}
  loadSnippets();
 }
 void palette(const std::wstring& artwork){artworkSeed=samplePalette(artwork);dirty=true;}
 void palette(){if(auto seed=samplePalette(selected())){manualAccent=di::mixColor(*seed,0xffffff,.35);cfg.put(L"accent",(int)manualAccent);setColorSource(0);}}
 std::wstring os(){auto b=reg(HKEY_LOCAL_MACHINE,L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",L"CurrentBuildNumber");return (b!=L"Unknown"&&b.size()==5&&b>=L"22000"?L"Windows 11":L"Windows 10")+std::wstring(L" · build ")+b;}
 std::wstring cpu(){return reg(HKEY_LOCAL_MACHINE,L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",L"ProcessorNameString");}
 std::wstring ram(){MEMORYSTATUSEX m{sizeof m};GlobalMemoryStatusEx(&m);return di::bytes(m.ullTotalPhys)+L" · "+std::to_wstring(m.dwMemoryLoad)+L"% used";}
 std::wstring battery(){SYSTEM_POWER_STATUS s{};if(!GetSystemPowerStatus(&s)||s.BatteryLifePercent==255)return L"AC / unavailable";return std::to_wstring(s.BatteryLifePercent)+L"%"+(s.ACLineStatus==1?L" · plugged in":L"");}
 std::wstring focus(){return mm(std::max(0.,focusMinutes*60.-focusClock.elapsed(clockNow())));}

 void toggleFocus(){focusClock.toggle(clockNow(),focusMinutes*60.);dirty=true;}
 double clockNow(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
 void timerPanel(Canvas&c,float x,float&y,float w){const wchar_t* modes[]={L"Focus",L"Countdown",L"Stopwatch"};for(int i=0;i<3;i++)button(c,x+i*w/3,y,w/3-4,34,modes[i],[this,i]{timerMode=i;},timerMode==i);y+=48;auto* t=timerMode==0?&focusClock:timerMode==1?&timerClock:&stopwatchClock;double duration=timerMode==0?focusMinutes*60.:timerMode==1?timerMinutes*60.:0.;double now=clockNow(),elapsed=t->elapsed(now),remaining=duration?std::max(0.,duration-elapsed):elapsed;float r=52,mid=x+w/2,cy=y+61;c.outline(rect(mid-r,cy-r,r*2,r*2),rgb(accent,.16f),r,5);double q=duration?remaining/duration:std::fmod(elapsed,60.)/60.;for(int i=0;i<100*q;i++){float a=(float)(i*6.2831853/100-1.5707963);c.dot(mid+r*std::cos(a),cy+r*std::sin(a),2.5f,ac());}c.text(mm(remaining),rect(mid-r,cy-22,2*r,44),27,ac(),true,true,L"Consolas");y+=126;button(c,x,y,w/2-4,36,t->running?L"Pause":elapsed>0?L"Resume":L"Start",[this,t,duration]{t->toggle(clockNow(),duration);},true);button(c,x+w/2,y,w/2,36,L"Reset",[this,t]{t->reset();if(t==&stopwatchClock)laps.clear();});y+=44;if(timerMode==0)slider(c,x,y,w,L"Focus minutes",focusMinutes,1,180,[this](int v){focusMinutes=v;cfg.put(L"focusMinutes",v);focusClock.reset();});else if(timerMode==1)slider(c,x,y,w,L"Countdown minutes",timerMinutes,1,180,[this](int v){timerMinutes=v;cfg.put(L"timerMinutes",v);timerClock.reset();});else{button(c,x,y,w,30,L"Lap",[this]{if(stopwatchClock.running&&laps.size()<100)laps.push_back(stopwatchClock.elapsed(clockNow()));});y+=38;for(size_t i=laps.size();i>0;i--){row(c,x,y,w,L"Lap "+std::to_wstring(i),mm(laps[i-1]));y+=36;}}}

 static std::wstring mm(double t){int s=(int)std::max(0.,t);wchar_t b[32];swprintf(b,32,L"%d:%02d",s/60,s%60);return b;}
 void bar(Canvas&c,float x,float y,float w,double p,bool interactive,MediaState m){float f=(float)di::clamp(p,0,1),end=x+w*f;auto base=rgb(accent,.23f);if(style==0){if(f<1)c.line(end,y,x+w,y,base,(float)stroke);if(f>0){ComPtr<ID2D1PathGeometry> geo;ComPtr<ID2D1GeometrySink> sink;ComPtr<ID2D1StrokeStyle> st;if(SUCCEEDED(static_cast<ID2D1Factory*>(gfx.f.Get())->CreatePathGeometry(&geo))&&SUCCEEDED(geo->Open(&sink))){sink->BeginFigure({x,y},D2D1_FIGURE_BEGIN_HOLLOW);for(float t=1.5f;;t+=1.5f){float q=std::min(t,w*f);float headY=y+(float)di::wave(q,w*f,amp,wavelength,phase);sink->AddLine({x+q,headY});if(q>=w*f)break;}sink->EndFigure(D2D1_FIGURE_END_OPEN);if(SUCCEEDED(sink->Close())){auto prop=D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND,D2D1_CAP_STYLE_ROUND,D2D1_CAP_STYLE_ROUND,D2D1_LINE_JOIN_ROUND);static_cast<ID2D1Factory*>(gfx.f.Get())->CreateStrokeStyle(&prop,nullptr,0,&st);c.d->DrawGeometry(geo.Get(),c.brush(ac()),(float)stroke,st.Get());}}}c.fill(rect(end-3,y-11,6,22),ac(),3);}else if(style==4){c.fill(rect(x,y-5,w,10),base,5);if(f>0)c.fill(rect(x,y-5,w*f,10),ac(),5);}else if(style==3){int n=std::max(1,int(w/10));for(int i=0;i<n;i++)c.fill(rect(x+i*w/n,y-2,w/n-3,4),i/(float)n<f?ac():base,2);}else{c.line(x,y,x+w,y,base,(float)stroke);c.line(x,y,end,y,ac(),(float)stroke);c.dot(end,y,4,ac());}if(interactive&&m.duration>0){seekBounds=rect(x,y-15,w,30);sliders.push_back({seekBounds,[this](float a){pendingSeek=a;dirty=true;},[this](int n){auto m=media.get();if(m.duration>0)media.command(3,std::clamp(m.now()+n*5.,0.,m.duration));dirty=true;}});}}

 D2D1_RECT_F seekBounds{};float pendingSeek=-1;
 // Profile page runs on every redraw; registry reads and drive queries must not (a sleeping HDD can block for 100s of ms).
 struct SysInfo{bool init=false;std::wstring host,os,cpu,ram;std::vector<std::pair<std::wstring,std::wstring>> disks;std::map<std::wstring,float> diskUsage;std::chrono::steady_clock::time_point ramAt{},diskAt{};bool diskInit=false;} sysInfo;
 void refreshSysInfo(){using namespace std::chrono;auto now=steady_clock::now();if(!sysInfo.init){sysInfo.host=computer();sysInfo.os=this->os();sysInfo.cpu=this->cpu();sysInfo.init=true;}if(sysInfo.ram.empty()||now-sysInfo.ramAt>seconds(2)){sysInfo.ram=this->ram();sysInfo.ramAt=now;}if(!sysInfo.diskInit||now-sysInfo.diskAt>seconds(20)){sysInfo.disks.clear();sysInfo.diskUsage.clear();DWORD drives=GetLogicalDrives();for(int i=0;i<26;i++)if(drives&(1u<<i)){std::wstring d=std::wstring(1,wchar_t(L'A'+i))+L":\\";if(GetDriveTypeW(d.c_str())!=DRIVE_FIXED)continue;ULARGE_INTEGER fr{},total{};if(GetDiskFreeSpaceExW(d.c_str(),&fr,&total,nullptr)){sysInfo.disks.push_back({d.substr(0,2),di::bytes(total.QuadPart-fr.QuadPart)+L" / "+di::bytes(total.QuadPart)});if(total.QuadPart)sysInfo.diskUsage[d.substr(0,2)]=float(1.-double(fr.QuadPart)/total.QuadPart);}}sysInfo.diskAt=now;sysInfo.diskInit=true;}}
 D2D1_RECT_F profileEditBounds{};
 void home(Canvas&c,float x,float&y,float w){if(profileEditing){c.text(L"Edit your profile",rect(x,y,w-38,29),20,text(),true);iconButton(c,x+w-32,y,32,29,12,[this]{endEdit(true);profileEditing=false;scroll=wantedScroll=0;geometry();});y+=38;strField(c,x,y,w,L"username",L"Name",username);strField(c,x,y,w,L"greeting",L"Greeting",greeting);button(c,x,y,w,34,L"Choose profile image",[this]{file(L"profile",profile);});y+=42;button(c,x,y,w,32,L"Done",[this]{endEdit(true);profileEditing=false;scroll=wantedScroll=0;geometry();},true);y+=38;return;}
 float pic=std::min(112.f,w*.28f);float tx=x+pic+16,tw=w-pic-16;float top=y;auto pr=rect(x,y+8,pic,pic);dashboardAvatar(c,pr);hits.push_back({pr,[this]{dashboardPopover=!dashboardPopover;dirty=true;}});profileEditBounds=rect(x+pic-27,y+pic-14,30,30);iconButton(c,x+pic-27,y+pic-14,30,30,7,[this]{profileEditing=true;scroll=wantedScroll=0;geometry();});c.text(greeting+L" "+username,rect(tx,y,tw,36),22,ac(),true);c.line(tx,y+38,tx+tw,y+38,rgb(accent,.36f));y+=45;auto info=[&](const std::wstring& key,const std::wstring& value){float kw=std::min(65.f,tw*.34f);c.text(key,rect(tx,y,kw,24),12,ac(),true,false,L"Consolas");c.text(value,rect(tx+kw+3,y,tw-kw-3,24),12,text(),false,false,L"Consolas");y+=25;};refreshSysInfo();info(L"Host",sysInfo.host);info(L"OS",sysInfo.os);info(L"CPU",sysInfo.cpu);info(L"RAM",sysInfo.ram);for(auto&[d,u]:sysInfo.disks)info(d,u);float sw=(pic-20)/6;for(int i=0;i<6;i++)c.dot(x+12+i*sw,top+pic+45,5,rgb(di::mixColor(accent,i<3?0x19231E:0xFFFFFF,(i%3)*.23+.1)));y=std::max(y,top+pic+57);}

#include "music_view.inl"
#include "compact_music.inl"
 void musicPage(Canvas&c,float x,float&y,float w){auto m=media.get();auto current=m.title+L"\n"+m.artist;if(current!=artKey){artKey=current;for(auto it=c.images.begin();it!=c.images.end();)if(it->first.find(L"\\art-")!=std::wstring::npos)it=c.images.erase(it);else ++it;}if(localTrack!=current){manualLyrics=false;localLyrics.clear();}const auto& lines=manualLyrics?localLyrics:m.lines();std::wstring gifFile=gifSource();auto ml=di::mediaLayout(w,!gifFile.empty(),cfg.num(L"visualizer",1,0,1)!=0);float art=ml.art,gifW=ml.gif,pad=cfg.num(L"visualizer",1,0,1)?22.f:0.f;
 if(ml.wide){float section=ml.section,tx=x+section+16,tw=ml.details;float top=y+12,cy=y+145;float ax=x+(section-art)/2,ay=cy-art/2;auto cover=rect(ax,ay,art,art);drawAlbumCover(c,cover,m.art,pad>0);
 c.text(m.title.empty()?L"Nothing playing":m.title,rect(tx,top,tw,34),22,text(),true);c.text(m.artist,rect(tx,top+36,tw,25),15,muted());
 iconButton(c,tx,top+67,32,28,2,[this]{openKaraoke();});iconButton(c,tx+38,top+67,32,28,6,[this]{settingsGroup=3;navigate(6);});
  if(gifW>0){float gx=x+w-gifW-4,gy=cy-gifW/2;auto r=rect(gx,gy,gifW,gifW);if(!gif.draw(c,gifFile,r))c.picture(gifFile,r,20);iconButton(c,gx+gifW-30,gy+gifW-30,28,28,7,[this]{chooseMusicGif();});}else iconButton(c,tx+76,top+67,32,28,3,[this]{chooseMusicGif();});
 lyricViewport(c,rect(tx,top+100,tw,62),m,lines);float barY=top+184;bar(c,tx+6,barY,tw-12,pendingSeek>=0?pendingSeek:m.duration?m.now()/m.duration:0,true,m);c.text(mm(m.now()),rect(tx,barY+14,80,20),12,muted());c.text(mm(m.duration),rect(tx+tw-74,barY+14,70,20),12,muted(),false,true);
 float mid=tx+tw/2,by=barY+45;iconButton(c,mid-83,by+4,44,40,8,[this]{media.command(1);});iconButton(c,mid-33,by,66,48,m.playing?10:9,[this]{media.command(0);},true);iconButton(c,mid+39,by+4,44,40,11,[this]{media.command(2);});
   y+=290;
 }else{float tx=x+art+13+pad*2,tw=std::max(20.f,w-art-13-pad*2-(gifW?gifW+10:0));drawAlbumCover(c,rect(x+pad,y+pad,art,art),m.art,pad>0);c.text(m.title.empty()?L"Nothing playing":m.title,rect(tx,y,tw,23),16,text(),true);c.text(m.artist,rect(tx,y+23,tw,18),12,muted());iconButton(c,tx,y+40,25,21,2,[this]{openKaraoke();});iconButton(c,tx+28,y+40,25,21,6,[this]{settingsGroup=3;navigate(6);});if(gifW>0){auto r=rect(x+w-gifW,y+pad,gifW,gifW);if(!gif.draw(c,gifFile,r))c.picture(gifFile,r,18);iconButton(c,x+w-26,y+pad+gifW-12,26,26,7,[this]{chooseMusicGif();});}else iconButton(c,x+w-26,y+40,26,21,3,[this]{chooseMusicGif();});y+=std::max(art+pad*2,63.f)+3;lyricViewport(c,rect(x,y,w,58),m,lines);y+=58;bar(c,x+10,y+13,w-20,pendingSeek>=0?pendingSeek:m.duration?m.now()/m.duration:0,true,m);y+=23;c.text(mm(m.now()),rect(x+4,y,80,20),12,muted());c.text(mm(m.duration),rect(x+w-74,y,70,20),12,muted(),false,true);y+=20;float mid=x+w/2;iconButton(c,mid-58,y+3,30,30,8,[this]{media.command(1);});iconButton(c,mid-20,y,40,36,m.playing?10:9,[this]{media.command(0);},true);iconButton(c,mid+28,y+3,30,30,11,[this]{media.command(2);});y+=39;}}
 void walls(Canvas&c,float x,float&y,float w,float viewportHeight){iconButton(c,x,y,32,30,18,[this]{backWalls();});iconButton(c,x+38,y,32,30,3,[this]{root();});button(c,x+76,y,62,30,L"Refresh",[this]{refreshWall();});c.text(L"Wallpapers",rect(x+145,y,w-230,30),17,ac(),true,true);button(c,x+w-82,y,78,30,L"Shuffle",[this]{randomWall();});y+=39;if(lib.empty()){c.text(L"Choose a wallpaper folder to start",rect(x,y,w,75),15,muted(),false,true);y+=80;return;}
 auto&v=lib[folder];size_t k=indices[folder]%v.size();
 const bool video=di::video(v[k]);
 if(video)videoPosters.request(v[k].wstring());
 // Reserve the folder, Apply/status and optional video rows before sizing the cover.
 float ph=std::clamp(viewportHeight-44.f-(video?125.f:93.f),52.f,148.f),mid=x+w*.5f;
 wallpaperPreviewBounds=rect(x,y,w,ph);auto clipR=rect(x+20,y,w-40,ph);
 c.d->PushAxisAlignedClip(clipR,D2D1_ANTIALIAS_MODE_ALIASED);
 for(int j=-2;j<=2;j++){
  if(v.size()==1&&j!=0)continue;if(v.size()==2&&(j<0||j>1))continue;if(v.size()==3&&std::abs(j)>1)continue;if(v.size()==4&&(j<-1||j>2))continue;
  int n=(int)v.size(),idx=((int)k+j+n)%n;double pos=j+carouselShift;auto slot=di::coverSlot(pos,w,ph);
  auto r=rect(mid+slot.x-slot.w/2,y+(ph-slot.h)/2,slot.w,slot.h);D2D1_MATRIX_3X2_F old;c.d->GetTransform(&old);
  c.d->SetTransform(D2D1::Matrix3x2F::Skew(slot.skew,0,{(r.left+r.right)/2,(r.top+r.bottom)/2})*old);
  c.fill(r,card(),11);bool movie=di::video(v[idx]);auto path=v[idx].wstring();
  bool shown=movie?videoPosters.picture(c,path,r):c.picture(path,r,11);
  if(!shown)c.text(movie?(videoPosters.unavailable(path)?L"Video preview unavailable":L"Loading video preview…"):L"Image preview unavailable",r,11,muted(),true,true);
  if(movie&&shown&&j==0){auto badge=rect(r.left+8,r.top+8,50,22);c.fill(badge,rgb(0x14171B,.82f),7);c.text(L"VIDEO",badge,9,rgb(0xFFFFFF),true,true);}
  if(std::abs(pos)>.05)c.fill(r,rgb(0x121619,(float)std::min(.48,std::abs(pos)*.16)),11);else c.outline(r,ac(),11,2);
  c.d->SetTransform(old);r.left=std::max(r.left,clipR.left);r.right=std::min(r.right,clipR.right);
  if(r.right>r.left&&static_cast<size_t>(idx)!=k)hits.push_back({r,[this,idx,j]{indices[folder]=idx;carouselShift=animations?float(j):0.f;dirty=true;}});
 }
 c.d->PopAxisAlignedClip();button(c,x,y+ph/2-16,24,32,L"‹",[this]{step(-1);});button(c,x+w-24,y+ph/2-16,24,32,L"›",[this]{step(1);});y+=ph+7;
 std::vector<std::wstring> fs;for(auto&[a,z]:lib)fs.push_back(a);size_t n=std::min<size_t>(4,fs.size());float fw=(w-60)/n;button(c,x,y,25,28,L"‹",[this]{if(folderStart)folderStart--;});for(size_t j=0;j<n&&j+folderStart<fs.size();j++){auto f=fs[j+folderStart];button(c,x+30+j*fw,y,fw-4,28,f,[this,f]{folder=f;carouselShift=0;},f==folder);}button(c,x+w-25,y,25,28,L"›",[this,fs]{if(folderStart+4<fs.size())folderStart++;});y+=34;auto p=selected();c.text(std::filesystem::path(p).filename().wstring(),rect(x,y,w-190,28),12,muted());button(c,x+w-184,y,82,28,L"Accent",[this]{palette();});button(c,x+w-98,y,98,28,L"Apply",[this]{apply();},true);y+=30;c.text(di::video(p)?videoStatus:status,rect(x,y,w,20),11,muted(),false,true);y+=22;if(di::video(p)){if(lively.empty())button(c,x,y,w,28,L"Connect Lively Wallpaper",[this]{file(L"lively",lively);});else{button(c,x,y,w/2-4,28,L"Stop video",[this]{videoStatus=launch(lively,L"closewp --monitor -1")?L"Stop requested":L"Lively unavailable";cfg.put(L"livelyActive",0);});button(c,x+w/2,y,w/2,28,L"Pause / resume",[this]{bool pause=cfg.num(L"videoPaused",0,0,1)==0;videoStatus=launch(lively,pause?L"app --play false":L"app --play true")?L"Playback request sent":L"Lively unavailable";cfg.put(L"videoPaused",pause);});}y+=32;}}


 bool widgetOn(int i){return cfg.num((L"widget"+std::to_wstring(i)).c_str(),0,0,1)!=0;}
 void toggleWidget(int i){if(i==9&&!weatherCity.empty())weather.set(weatherCity);cfg.put((L"widget"+std::to_wstring(i)).c_str(),widgetOn(i)?0:1);syncWidgets();dirty=true;}
 void widgetsPage(Canvas&c,float x,float&y,float w){if(!widgetEditing){section(c,x,y,w,L"Desktop widgets · preview");float ww=(w-8)/2;for(int i=0;i<typeCount;i++){float xx=x+(i%2)*(ww+8),yy=y+(i/2)*112;auto r=rect(xx,yy,ww,104);bool on=widgetOn(i);c.fill(r,card(),17);c.text(types[i],rect(xx+10,yy+5,ww-52,22),12,muted(),true);iconButton(c,xx+ww-34,yy+4,29,27,7,[this,i]{widgetSelected=i;widgetEditing=true;scroll=wantedScroll=0;});auto area=rect(xx+8,yy+29,ww-16,44);std::wstring a;switch(i){case 0:a=upper(datefmt(L"dddd"));break;case 1:a=timefmt(L"HH:mm");break;case 2:a=L"CPU "+std::to_wstring(cpuLoad)+L"%";break;case 3:a=datefmt(L"dd MMM yyyy");break;case 4:a=battery();break;case 5:a=media.get().title;break;case 6:a=L"Photo preview";break;case 7:a=focus();break;case 8:a=std::to_wstring(tasks.size())+L" tasks";break;case 9:a=weather.get().temperature;break;}if(i==6&&!photo.empty())c.picture(photo,area,8);else if(i==0){c.text(a,rect(xx+8,yy+27,ww-16,24),17,rgb(clockColor),false,true,gfx.font(dayfont)?dayfont:L"Segoe UI",2);c.text(upper(datefmt(L"dd MMM yyyy"))+L" · "+timefmt(L"HH:mm"),rect(xx+8,yy+50,ww-16,18),9,rgb(clockColor),false,true);}else if(i==2||i==4){c.text(a,rect(xx+8,yy+29,ww-16,27),17,ac(),true,true);int q=cpuLoad;if(i==4){SYSTEM_POWER_STATUS st{};q=GetSystemPowerStatus(&st)&&st.BatteryLifePercent<=100?st.BatteryLifePercent:0;}c.fill(rect(xx+16,yy+61,ww-32,5),rgb(accent,.18f),2.5f);c.fill(rect(xx+16,yy+61,(ww-32)*std::clamp(q,0,100)/100,5),ac(),2.5f);}else if(i==5){auto m=media.get();c.text(a.empty()?L"No track":a,rect(xx+8,yy+29,ww-16,26),15,ac(),true,true);c.text(m.artist,rect(xx+8,yy+52,ww-16,19),11,muted(),false,true);}else c.text(a,area,19,ac(),true,true);button(c,xx+8,yy+76,ww-16,23,on?L"Enabled · remove":L"Add widget",[this,i]{toggleWidget(i);},on);}y+=((typeCount+1)/2)*112;return;}iconButton(c,x,y,32,30,18,[this]{endEdit(true);widgetEditing=false;scroll=wantedScroll=0;});c.text(types[widgetSelected],rect(x+40,y,w-44,30),18,ac(),true);y+=40;int i=widgetSelected;auto resizeWidget=[this,i](const wchar_t* suffix,int val){cfg.put(wk(i,suffix).c_str(),val);for(auto& a:widgets)if(a->kind==i)widgetSize(*a);};slider(c,x,y,w,L"Width",wn(i,L"W",i==0?560:270,180,1200),180,1200,[resizeWidget](int v){resizeWidget(L"W",v);});slider(c,x,y,w,L"Height",wn(i,L"H",150,80,600),80,600,[resizeWidget](int v){resizeWidget(L"H",v);});section(c,x,y,w,L"Position presets");const wchar_t* positionNames[]={L"Top left",L"Top",L"Top right",L"Left",L"Center",L"Right",L"Bottom left",L"Bottom",L"Bottom right"};const float positionWidth=w/3;for(int p=0;p<9;++p)button(c,x+(p%3)*positionWidth,y+(p/3)*32,positionWidth-4,29,positionNames[p],[this,i,p]{applyWidgetPreset(i,p);});y+=102;c.text(L"Dragging snaps to work-area edges, centers, and other widgets.",rect(x+2,y,w-4,22),11,muted(),false,true);y+=26;slider(c,x,y,w,L"Opacity",wn(i,L"Opacity",100,20,100),20,100,[this,i](int v){cfg.put(wk(i,L"Opacity").c_str(),v);});toggle(c,x,y,w,L"Lock position",wn(i,L"Lock",0,0,1),[this,i]{cfg.put(wk(i,L"Lock").c_str(),1-wn(i,L"Lock",0,0,1));});const wchar_t* mat[]={L"Solid",L"Translucent",L"Transparent"};setting(c,x,y,w,L"Widget material",mat[wn(i,L"Material",i==0?2:0,0,2)],[this,i]{cfg.put(wk(i,L"Material").c_str(),(wn(i,L"Material",i==0?2:0,0,2)+1)%3);});if(i==0){strField(c,x,y,w,L"dayfont",L"Weekday font",dayfont);strField(c,x,y,w,L"timefont",L"Date / time font",timefont);cfgSlider(c,x,y,w,L"clockTimeScale",L"Date / time scale",100,50,200);cfgSlider(c,x,y,w,L"clockSize",L"Day text size",48,20,120);cfgSlider(c,x,y,w,L"clockSpacing",L"Letter spacing",8,0,30);toggle(c,x,y,w,L"24-hour time",cfg.num(L"24h",0,0,1),[this]{cfg.put(L"24h",1-cfg.num(L"24h",0,0,1));});section(c,x,y,w,L"Clock text color");colorPicker(c,x,y,w,L"clockColor",clockColor);if(!gfx.font(dayfont)){c.text(L"Install Anurati for the intended clock typography.",rect(x,y,w,25),12,muted());y+=28;}}else{section(c,x,y,w,L"Widget accent");for(int k=0;k<3;k++){int shift=16-8*k;unsigned val=(unsigned)wn(i,L"Accent",-1,-1,0xffffff);if(val==0xffffffff)val=accent;slider(c,x,y,w,k==0?L"Red":k==1?L"Green":L"Blue",(val>>shift)&255,0,255,[this,i,shift](int v){unsigned a=(unsigned)wn(i,L"Accent",-1,-1,0xffffff);if(a==0xffffffff)a=accent;a=(a&~(255u<<shift))|((unsigned)v<<shift);cfg.put(wk(i,L"Accent").c_str(),(int)a);});}button(c,x,y,w,30,L"Use global accent",[this,i]{cfg.put(wk(i,L"Accent").c_str(),-1);});y+=36;}if(i==6){button(c,x,y,w,32,L"Choose photo",[this]{file(L"photo",photo);});y+=38;}if(i==9)strField(c,x,y,w,L"weatherCity",L"Weather city",weatherCity,[this]{weather.set(weatherCity);});}

 #include "capture_controls.inl"
 #include "shell_actions.inl"
 void tools(Canvas&c,float x,float&y,float w){if(page==12){combinedShelf(c,x,y,w);return;}
 int toolPage=page==5?2:page==13?6:0;section(c,x,y,w,tabs[page]);
 if(page==13){button(c,x,y,w,34,L"Search Quick Actions  ·  Ctrl+K",[this]{startQuickActions();},true);y+=42;pinnedApps(c,x,y,w);savedSnippets(c,x,y,w);}
 if(toolPage==2){section(c,x,y,w,L"Screen recording");iconButton(c,x,y,44,36,recorder.running()?14:13,[this]{toggleRecording();},recorder.running());c.text(recorder.stopping?L"Finalizing…":recorder.running()?L"Recording · click to stop":L"Record display (FFmpeg)",rect(x+52,y,w-52,36),13,text());y+=42;c.text(recorder.message,rect(x,y,w,24),11,muted());y+=28;button(c,x,y,w,32,L"Choose FFmpeg executable",[this]{file(L"recordingExe",recordingExe);});y+=39;button(c,x,y,w,32,L"Recording folder",[this]{auto p=choose(true);if(!p.empty()){recordingDir=p;cfg.put(L"recordingDir",p);}});y+=39;refSlider(c,x,y,w,L"recordingFps",L"Frames per second",recordingFps,15,60);if(!recorder.output.empty()){button(c,x,y,w,32,L"Open recording location",[this]{auto p=std::filesystem::path(recorder.output).parent_path();ShellExecuteW(hwnd,L"open",p.c_str(),nullptr,nullptr,SW_SHOWNORMAL);});y+=39;}}
 if(toolPage==6){button(c,x,y,w,34,L"Choose application or file",[this]{auto p=choose();if(!p.empty())ShellExecuteW(hwnd,L"open",p.c_str(),nullptr,nullptr,SW_SHOWNORMAL);});y+=42;button(c,x,y,w,34,L"File Explorer",[this]{ShellExecuteW(hwnd,L"open",L"explorer.exe",nullptr,nullptr,SW_SHOWNORMAL);});y+=42;button(c,x,y,w,34,L"Calculator",[this]{ShellExecuteW(hwnd,L"open",L"calc.exe",nullptr,nullptr,SW_SHOWNORMAL);});y+=42;}

}

#include "control_panels.inl"
 #include "dashboard.inl"
 #include "transfer_panels.inl"
 #include "settings.inl"

 // Activity state is updated even when the island is manually hidden.
 void refreshIdleGeometry(){auto now=clockNow();auto p=activities.idlePrimary(now);unsigned mask=0;for(auto a:activities.idleBadges(now))mask|=di::activityBit(a);lastPrimary=p;lastBadgeMask=mask;if(!expanded&&!navOnly){sceneReady=false;geometry();dirty=true;}}
 void updateActivities(){double now=clockNow();auto m=media.get();unsigned mask=di::activityBit(di::Idle);if(!m.title.empty()&&(m.playing||activities.has(di::Lyrics)||activities.has(di::Spectrum)))mask|=di::activityBit(di::Lyrics)|di::activityBit(di::Spectrum);if(focusClock.running)mask|=di::activityBit(di::Focus);if(timerClock.running)mask|=di::activityBit(di::Countdown);if(stopwatchClock.running)mask|=di::activityBit(di::Stopwatch);if(recorder.running())mask|=di::activityBit(di::Recording);
  if(cadence.crossed(15)||cadence.first||cadence.current/15!=lastPowerBucket){
   lastPowerBucket=cadence.current/15;SYSTEM_POWER_STATUS st{};
   if(GetSystemPowerStatus(&st)){batteryPct=st.BatteryLifePercent<=100?st.BatteryLifePercent:-1;if(st.ACLineStatus==0){plugged=false;chargeDismissedForPlug=false;}else if(st.ACLineStatus==1)plugged=true;}
  }
  if(plugged&&!chargeDismissedForPlug&&batteryPct>=0&&batteryPct<100)mask|=di::activityBit(di::Charging);activities.update(mask,now,musicPrefs.compactMode!=0);auto p=activities.idlePrimary(now);unsigned badges=0;for(auto a:activities.idleBadges(now))badges|=di::activityBit(a);if(p!=lastPrimary||badges!=lastBadgeMask)refreshIdleGeometry();if(!expanded&&!navOnly&&((p!=di::Idle&&cadence.current/12!=lastIdleBucket)||(plugged&&now<activities.until)))dirty=true;lastIdleBucket=cadence.current/12;}
 double activityRemaining(di::Activity a,double now){if(a==di::Focus)return std::max(0.,focusMinutes*60.-focusClock.elapsed(now));if(a==di::Countdown)return std::max(0.,timerMinutes*60.-timerClock.elapsed(now));if(a==di::Stopwatch)return stopwatchClock.elapsed(now);if(a==di::Recording)return std::max(0.,now-recordingStart);return 0;}
 float activityRing(di::Activity a,double now){switch(a){case di::Focus:return di::activityProgress(focusClock.elapsed(now),focusMinutes*60.);case di::Countdown:return di::activityProgress(timerClock.elapsed(now),timerMinutes*60.);case di::Stopwatch:return di::activityProgress(stopwatchClock.elapsed(now),0);case di::Charging:return std::clamp(batteryPct/100.f,0.f,1.f);default:return 1;}}
 Color activityColor(di::Activity a){return a==di::Recording?rgb(0xF07178):a==di::Charging?rgb(0x9DDBA4):ac();}
 void ring(Canvas&c,float x,float y,float r,float q,Color col,float thickness=2){c.d->DrawEllipse(D2D1::Ellipse({x,y},r,r),c.brush(rgb(accent,.15f)),thickness);if(q<=0)return;if(q>=.999f){c.d->DrawEllipse(D2D1::Ellipse({x,y},r,r),c.brush(col),thickness);return;}ComPtr<ID2D1PathGeometry> g;ComPtr<ID2D1GeometrySink> sink;if(FAILED(static_cast<ID2D1Factory*>(gfx.f.Get())->CreatePathGeometry(&g))||FAILED(g->Open(&sink)))return;float angle=q*6.2831853f-1.5707963f;sink->BeginFigure({x,y-r},D2D1_FIGURE_BEGIN_HOLLOW);D2D1_ARC_SEGMENT arc{};arc.point={x+r*std::cos(angle),y+r*std::sin(angle)};arc.size={r,r};arc.rotationAngle=0;arc.sweepDirection=D2D1_SWEEP_DIRECTION_CLOCKWISE;arc.arcSize=q>.5f?D2D1_ARC_SIZE_LARGE:D2D1_ARC_SIZE_SMALL;sink->AddArc(arc);sink->EndFigure(D2D1_FIGURE_END_OPEN);if(SUCCEEDED(sink->Close()))c.d->DrawGeometry(g.Get(),c.brush(col),thickness);}
 void activityGlyph(Canvas&c,di::Activity a,float x,float y,Color col,double now){if(a==di::Charging){c.outline(rect(x-7,y-4,12,8),col,2,1.2f);c.fill(rect(x+5,y-2,2,4),col,1);float q=std::clamp(batteryPct/100.f,0.f,1.f);if(now<activities.until&&animations)q=std::max(q,(float)std::fmod(now*1.4,1.));if(q>0)c.fill(rect(x-5.5f,y-2.5f,9*q,5),col,1);}else if(a==di::Recording){c.dot(x,y,4,col);}else{c.line(x,y-4,x,y,col,1.4f);c.line(x,y,x+3,y+2,col,1.4f);if(a==di::Focus)c.dot(x,y-6,1.2f,col);if(a==di::Stopwatch)c.line(x-2,y-6,x+2,y-6,col,1.4f);}}
 void openActivity(di::Activity a){if(a==di::Focus||a==di::Countdown||a==di::Stopwatch){timerMode=a==di::Focus?0:a==di::Countdown?1:2;navigate(7);}else if(a==di::Recording)navigate(8);else if(a==di::Charging){chargeDismissedForPlug=true;activities.dismiss(a);refreshIdleGeometry();}else openDefault();}
 // Notch and satellite badges have separate silhouettes; the transparent gap stays transparent.
 void drawIdle(Canvas&c,float w,float h){double now=clockNow();auto p=activities.idlePrimary(now);auto list=activities.idleBadges(now);float main=std::min(idleMainW,w),left=(w-main)/2,rr=std::min((float)radius,std::min(h,main)/2);auto body=rect(left,0,main,h);panelBackground(c,body,rr,attached(),cfg.num(L"bottom",0,0,1)!=0);
 std::wstring line=showGreeting?greeting+L" "+username:timefmt(L"HH:mm");bool glyph=false;auto col=text();if(p==di::Recording){line=(recorder.stopping?L"Saving ":L"REC ")+mm(activityRemaining(p,now));glyph=true;col=activityColor(p);}else if(p==di::Charging){line=L"Charging "+std::to_wstring(std::max(0,batteryPct))+L"%";glyph=true;col=activityColor(p);}else if(p!=di::Idle){line=mm(activityRemaining(p,now));glyph=true;col=activityColor(p);}
 if(di::musicActivity(p)){compactMusic(c,body);}else {if(glyph){activityGlyph(c,p,left+17,h/2,col,now);c.text(line,rect(left+29,0,main-35,h),12,col,true,true);}else c.text(line,rect(left+5,0,main-10,h),13,col,true,true);hits.push_back({body,[this,p]{openActivity(p);}});}
 for(size_t i=0;i<list.size();i++){auto a=list[i];float cx=di::badgeCenter(i,main,left),cy=h/2;if(cx<14.9f||cx+14.9f>w)continue;c.dot(cx,cy,14,bg());auto bc=activityColor(a);ring(c,cx,cy,11.5f,activityRing(a,now),bc,1.7f);activityGlyph(c,a,cx,cy,bc,now);hits.push_back({rect(cx-15,cy-15,30,30),[this,a]{openActivity(a);}});}}
 void drawAlbumCover(Canvas&c,D2D1_RECT_F bounds,const std::wstring& art,bool visualizer){
  constexpr float tau=2.f*std::numbers::pi_v<float>;
  float cx=(bounds.left+bounds.right)/2,cy=(bounds.top+bounds.bottom)/2,r=(bounds.right-bounds.left)/2;
  if(!visualizer){if(!c.picture(art,bounds,r)){c.fill(bounds,rgb(accent,.18f),r);icon(c,1,bounds,ac());}return;}
  auto* factory=static_cast<ID2D1Factory*>(gfx.f.Get());
  if(!coverPath){
   ComPtr<ID2D1GeometrySink> sink;
   if(SUCCEEDED(factory->CreatePathGeometry(&coverPath))&&SUCCEEDED(coverPath->Open(&sink))){
    sink->BeginFigure({1,0},D2D1_FIGURE_BEGIN_FILLED);
    for(int i=1;i<216;++i){float a=tau*static_cast<float>(i)/216.f,edge=di::cookieRadius(a,0);sink->AddLine({edge*std::cos(a),edge*std::sin(a)});}
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    if(FAILED(sink->Close()))coverPath.Reset();
   }else coverPath.Reset();
  }
  float rotation=animations?coverRotation:0.f,degrees=rotation*(360.f/tau);
  ComPtr<ID2D1TransformedGeometry> shape;
  auto transform=D2D1::Matrix3x2F::Scale(r,r)*D2D1::Matrix3x2F::Rotation(degrees)*D2D1::Matrix3x2F::Translation(cx,cy);
  if(coverPath)factory->CreateTransformedGeometry(coverPath.Get(),&transform,&shape);
  auto bitmap=art.empty()?ComPtr<ID2D1Bitmap>{}:c.bitmap(art);
  if(shape&&bitmap){
   D2D1_MATRIX_3X2_F original;c.d->GetTransform(&original);
   c.d->PushLayer(D2D1::LayerParameters1(bounds,shape.Get()),nullptr);
   c.d->SetTransform(D2D1::Matrix3x2F::Rotation(degrees,{cx,cy})*original);
   c.drawPicture(bitmap.Get(),bounds,0);c.d->SetTransform(original);c.d->PopLayer();
  }else if(shape){c.d->FillGeometry(shape.Get(),c.brush(rgb(accent,.17f)));icon(c,1,bounds,ac());}
  else if(!c.picture(art,bounds,r)){c.fill(bounds,rgb(accent,.18f),r);icon(c,1,bounds,ac());}
  if(!coverStroke){
   auto props=D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND,D2D1_CAP_STYLE_ROUND,D2D1_CAP_STYLE_ROUND,D2D1_LINE_JOIN_ROUND);
   factory->CreateStrokeStyle(&props,nullptr,0,&coverStroke);
  }
  float strokeWidth=std::clamp(r*.047f,1.5f,5.1f);
  auto brush=c.brush(ac());
  for(size_t i=0;i<coverBands.size();++i){
   float energy=coverBands[i];if(energy<.012f)continue;
   float a=tau*static_cast<float>(i)/static_cast<float>(coverBands.size());
   float base=di::cookieRadius(a,rotation)*r+3.5f+strokeWidth/2;
   float end=base+std::min(17.f,r*.23f)*energy,dx=std::cos(a),dy=std::sin(a);
   c.d->DrawLine({cx+dx*base,cy+dy*base},{cx+dx*end,cy+dy*end},brush,strokeWidth,coverStroke.Get());
  }
 }
 // Content textures are native-resolution; only the viewport and translation animate.
 ComPtr<ID2D1Geometry> panelShape(D2D1_RECT_F b,float r,bool attach,bool bottom){
 ComPtr<ID2D1Geometry> out;if(!attach){ComPtr<ID2D1RoundedRectangleGeometry> g;if(SUCCEEDED(gfx.f->CreateRoundedRectangleGeometry(D2D1::RoundedRect(b,r,r),&g)))g.As(&out);return out;}
 ComPtr<ID2D1PathGeometry> g;ComPtr<ID2D1GeometrySink> q;if(FAILED(static_cast<ID2D1Factory*>(gfx.f.Get())->CreatePathGeometry(&g))||FAILED(g->Open(&q)))return out;
 if(!bottom){q->BeginFigure({b.left,b.top},D2D1_FIGURE_BEGIN_FILLED);q->AddLine({b.right,b.top});q->AddLine({b.right,b.bottom-r});q->AddQuadraticBezier(D2D1::QuadraticBezierSegment({b.right,b.bottom},{b.right-r,b.bottom}));q->AddLine({b.left+r,b.bottom});q->AddQuadraticBezier(D2D1::QuadraticBezierSegment({b.left,b.bottom},{b.left,b.bottom-r}));}
 else{q->BeginFigure({b.left,b.bottom},D2D1_FIGURE_BEGIN_FILLED);q->AddLine({b.left,b.top+r});q->AddQuadraticBezier(D2D1::QuadraticBezierSegment({b.left,b.top},{b.left+r,b.top}));q->AddLine({b.right-r,b.top});q->AddQuadraticBezier(D2D1::QuadraticBezierSegment({b.right,b.top},{b.right,b.top+r}));q->AddLine({b.right,b.bottom});}q->EndFigure(D2D1_FIGURE_END_CLOSED);if(SUCCEEDED(q->Close()))g.As(&out);return out;}
 void panelBackground(Canvas& c,D2D1_RECT_F bounds,float rad,bool attach,bool bottom,float alpha=1){
 if(material==4)c.glass(glassPath,bounds,rad,(float)cfg.num(L"blur",8,1,30));auto color=bg();color.a*=alpha;auto shape=panelShape(bounds,rad,attach,bottom);if(shape)c.d->FillGeometry(shape.Get(),c.brush(color));else c.fill(bounds,color,rad);}

 void draw(){if(!cv)return;accent=colors().accent;bool morph=morphElapsed<1;if((!morph&&!finishMorph)||!sceneReady||!cv->scene){if(morph)pointerInside=false;renderScene();sceneReady=true;if(morph)lastFrame=std::chrono::steady_clock::now();}
 if(morph)syncInputBounds(false);
 position();auto&c=*cv;c.begin();float unit=96.f/c.dpi;auto image=c.scene.Get();if(!image){c.end();return;}auto dest=image->GetPixelSize();
 auto xfor=[&](int pixels){return xOffset(pixels)*unit;};
  auto translated=[](D2D1_RECT_F r,float x,float y){r.left+=x;r.right+=x;r.top+=y;r.bottom+=y;return r;};
   if(!morph){float cx=originX()*unit,cy=originY()*unit,cw=dest.width*unit,ch=dest.height*unit;const auto panel=rect(cx,cy,cw,ch);if(scenePanel)panelBackground(c,panel,std::min({(float)radius,ch/2,cw/2}),targetAttached,targetBottom);c.blit(image,cx,cy);
    if(sceneFooter)drawFooter(c,panel,0,1.f,true);
   if(validFocusRect(navMarker))c.fill(translated(navMarker,cx,cy),ac(),1.5f);
    c.end();syncInputBounds(true);finishMorph=false;return;}
   const auto view=viewport();int vw=view.right-view.left,vh=view.bottom-view.top;float xx=view.left*unit,yy=view.top*unit;
   const bool useOldShape=morphElapsed<.5&&outgoingScene;
   const bool attach=useOldShape?outgoingAttached:targetAttached,bottom=useOldShape?outgoingBottom:targetBottom;
 float rad=std::min({(float)radius,vh*unit/2,vw*unit/2});auto bounds=rect(xx,yy,vw*unit,vh*unit);bool panel=scenePanel||outgoingPanel;
 // During a tab change keep the shared panel material at full opacity, with the content moving inside the clip.
  float effect=static_cast<float>(di::caelestiaEffect(morphElapsed));
   if(panel){panelBackground(c,bounds,rad,attach,bottom,scenePanel&&outgoingPanel?1.f:scenePanel?effect:1.f-effect);}
  auto mask=panelShape(bounds,rad,attach,bottom);bool rounded=!!mask;if(rounded)c.d->PushLayer(D2D1::LayerParameters1(bounds,mask.Get()),nullptr);else c.d->PushAxisAlignedClip(bounds,D2D1_ANTIALIAS_MODE_ALIASED);
  auto fade=scenePanel&&outgoingPanel?di::panelFade(morphElapsed):di::PanelFade{1.f-effect,effect};
   auto slide=pageResizing?di::panelSlide(morphElapsed,transitionDirection):di::PanelSlide{};
   float nx=xfor(static_cast<int>(dest.width)),ny=sceneOffsetY(view,static_cast<int>(dest.height),targetCentered,targetBottom)*unit;
    float openDirection=targetBottom?1.f:-1.f,ox=nx,oy=ny;
    const bool footerVisible=sceneFooter&&vh*unit>=footerHeight;
    const bool openingFromNotch=targetCentered&&scenePanel&&!outgoingPanel;
    const auto clipPanelBody=[&]{
     c.d->PushAxisAlignedClip(rect(xx,yy,vw*unit,std::max(1.f,vh*unit-footerHeight)),D2D1_ANTIALIAS_MODE_ALIASED);
    };
    if(footerVisible&&!openingFromNotch)clipPanelBody();
    if(outgoingScene){
    auto old=outgoingScene->GetPixelSize();ox=xfor(static_cast<int>(old.width));oy=sceneOffsetY(view,static_cast<int>(old.height),outgoingCentered,outgoingBottom)*unit;
    c.blit(outgoingScene.Get(),ox+slide.outgoing,oy+(outgoingPanel&&!scenePanel?openDirection*24.f*effect:0.f),fade.oldOpacity);
    }
    // The incoming footer reserves space in the new panel, not in the
    // outgoing notch. Applying its clip early cuts the notch off mid-fade.
    if(footerVisible&&openingFromNotch)clipPanelBody();
    c.blit(image,nx+slide.incoming,ny+(scenePanel&&!outgoingPanel?openDirection*24.f*(1.f-effect):0.f),fade.newOpacity);
   if(footerVisible)c.d->PopAxisAlignedClip();
   if(sceneFooter){
    const bool sliding=pageResizing&&outgoingScene&&outgoingFooter;
    drawFooter(c,bounds,sliding?footerShift():0.f,sliding?1.f:effect,false);
   }
  if(scenePanel&&validFocusRect(navMarker)){
   auto destination=translated(navMarker,nx,ny),from=translated(oldNavMarker,ox,oy);
   if(pageResizing&&outgoingScene&&validFocusRect(oldNavMarker)){
    float q=static_cast<float>(di::caelestiaSpatial(morphElapsed));
    auto lerp=[&](float a,float b){return std::lerp(a,b,q);};
    auto marker=D2D1_RECT_F{lerp(from.left,destination.left),lerp(from.top,destination.top),lerp(from.right,destination.right),lerp(from.bottom,destination.bottom)};
    if(validFocusRect(marker))c.fill(marker,ac(),1.5f);
   }else{auto color=ac();color.a*=fade.newOpacity;c.fill(destination,color,1.5f);}
  }
 if(rounded)c.d->PopLayer();else c.d->PopAxisAlignedClip();c.end();}
 bool footerNavigation()const{return navTop||page==3;}
 int pickerPage=0;
 void drawPanelPicker(Canvas&c,float w,float h){
  const int pages=(tabCount+23)/24;pickerPage=std::clamp(pickerPage,0,pages-1);
  int k=pickerPage*24,n=std::min(24,tabCount-k),rows=di::pickerRows(n);
  float bw=(w-16)/di::pickerColumns(n,0),bh=(h-16-(pages>1?32:0))/rows;
  for(int row=0;row<rows;++row){int cols=di::pickerColumns(n,row);float x=(w-cols*bw)/2;
   for(int col=0;col<cols;++col,++k){int id=navOrder[k];auto r=rect(x+col*bw+2,8+row*bh+2,bw-4,bh-4);
    c.fill(r,hover(r)?hoverCard():card(),12);float mid=(r.left+r.right)/2;
    drawTabGlyph(c,id,rect(mid-12,r.top+3,24,24),ac());
    c.text(tabs[id],rect(r.left+2,r.top+26,bw-8,std::max(12.f,bh-31)),11,text(),true,true);
    hits.push_back({r,[this,id]{navigate(id);}});
   }
  }
  if(pages>1){button(c,8,h-34,(w-20)/2,28,L"Previous",[this,pages]{pickerPage=(pickerPage+pages-1)%pages;focusIndex=-1;dirty=true;});
   button(c,w/2+2,h-34,(w-20)/2,28,L"Next",[this,pages]{pickerPage=(pickerPage+1)%pages;focusIndex=-1;dirty=true;});}
 }
 void renderScene(){if(!cv)return;buttonMotionPending=false;cv->beginScene(targetW,targetH);auto&c=*cv;profileEditBounds={};dashboardCalendarBounds={};hits.clear();sliders.clear();navHitCount=0;navMarker={};fileRows.clear();fileViewport={};transferCopyButton[0]={};transferCopyButton[1]={};wallpaperPreviewBounds={};sceneFooter=false;
 float w=c.W(),h=c.H();scenePanel=expanded||navOnly;if(!scenePanel){drawIdle(c,w,h);c.endScene();return;}
 if(karaokeOpen){karaokeScene(c,w,h);c.endScene();return;}
 if(hoverPlayer&&!quickOpen){miniMusicScene(c,w,h);drawKeyboardFocus(c);c.endScene();return;}
 if(quickOpen){drawQuickActions(c,w,h);c.endScene();return;}
  if(navOnly){drawPanelPicker(c,w,h);drawKeyboardFocus(c);c.endScene();return;}
 if(page==0&&!profileEditing&&(dashboardPower||dashboardFace==2)){
  navHitCount=0;float y=10-scroll,top=y;const float pad=12.f;
  c.d->PushAxisAlignedClip(rect(0,0,w,h),D2D1_ANTIALIAS_MODE_ALIASED);
  dashboardSpecial(c,pad,y,std::max(1.f,w-2*pad));c.d->PopAxisAlignedClip();
  maxScroll=std::max(0.f,y-top-h+18.f);wantedScroll=std::clamp(wantedScroll,0.f,maxScroll);
  if(scroll>maxScroll){scroll=maxScroll;dirty=true;}
  for(auto& hit:hits){hit.r.top=std::max(0.f,hit.r.top);hit.r.bottom=std::min(h,hit.r.bottom);}
  drawKeyboardFocus(c);c.endScene();return;
 }
 sceneFooter=footerNavigation();
 const bool rail=!sceneFooter;const float navW=navLabels?105.f:46.f;
 const float bottom=std::max(12.f,h-(sceneFooter?footerHeight+2:10.f));
 float head=12.f;
 float padding=page!=1&&cfg.num(L"compactDensity",0,0,1)?9.f:14.f;
  float contentX=rail?navW+padding:padding,contentW=std::max(1.f,w-contentX-padding);
  if(rail)navigationRail(c,7,6,navW-4,std::min(36.f,std::max(16.f,(h-22)/6)));
  else footerHits(rect(0,0,w,h));
  navHitCount=hits.size();
 if(page==6&&bottom-head>=166){float categories=head+5;settingsNavigation(c,contentX,categories,contentW);head=categories;}
  size_t fixedHits=hits.size();float yy=head+5-scroll,y=yy;
  if(page==12)fileViewport={contentX,head,contentX+contentW,bottom};
 c.d->PushAxisAlignedClip(rect(contentX-2,head,std::max(1.f,w-contentX-6),std::max(1.f,bottom-head)),D2D1_ANTIALIAS_MODE_ALIASED);
 switch(page){
  case 0:dashboardPanel(c,contentX,y,contentW);break;
  case 1:musicPage(c,contentX,y,contentW);break;
  case 3:walls(c,contentX,y,contentW,bottom-head);break;
  case 4:widgetsPage(c,contentX,y,contentW);break;
  case 6:if(bottom-12<166)settingsNavigation(c,contentX,y,contentW);settings(c,contentX,y,contentW);break;
  case 8:controlPanel(c,contentX,y,contentW);break;
  case 11:case 12:case 13:tools(c,contentX,y,contentW);break;
 }
  if(fileMarquee&&fileMarquee->moved&&page==12)drawFileMarquee(c);
  c.d->PopAxisAlignedClip();
 for(size_t i=fixedHits;i<hits.size();i++){hits[i].r.top=std::max(hits[i].r.top,head);hits[i].r.bottom=std::min(hits[i].r.bottom,bottom);}
 for(auto& a:sliders){a.r.top=std::max(a.r.top,head);a.r.bottom=std::min(a.r.bottom,bottom);}
 const float listH=std::max(1.f,bottom-head);
  maxScroll=std::max(0.f,y-yy-(listH-6));wantedScroll=std::clamp(wantedScroll,0.f,maxScroll);
  if(page==12&&transferJump){
   wantedScroll=std::clamp(fileSections[*transferJump].top-yy,0.f,maxScroll);
   transferJump.reset();
  }
 if(scroll>maxScroll){scroll=maxScroll;dirty=true;}
 if(maxScroll>0){const float track=std::max(1.f,listH-2);float sh=std::min(track,std::max(16.f,track*track/(maxScroll+track)));c.fill(rect(w-6,head+scroll/maxScroll*(track-sh),3,sh),rgb(accent,.5f),2);}
 if(recorderMenuOpen()&&page==8&&!controlView)drawRecorderMenu(c,w,bottom+10,head);
 else if(!sceneFooter||focusIndex<0||static_cast<size_t>(focusIndex)>=navHitCount)drawKeyboardFocus(c);
 c.endScene();}

 DWORD fgPid=0;std::wstring fgExe;
 // Raw "is the desktop (or a shell surface opened from it) in front" state; used by navigation/tray code.
 bool desktopVisible(){HWND f=GetForegroundWindow();if(!f)return desktopLast;wchar_t cl[128]{};GetClassNameW(f,cl,128);bool desktop=f==GetShellWindow()||!wcscmp(cl,L"Progman")||!wcscmp(cl,L"WorkerW");DWORD pid=0;GetWindowThreadProcessId(f,&pid);bool own=pid==GetCurrentProcessId();if(pid&&(pid!=fgPid||fgExe.empty())){fgPid=pid;fgExe=processImage(pid);}LONG_PTR ex=GetWindowLongPtrW(f,GWL_EXSTYLE);bool tool=(ex&WS_EX_TOOLWINDOW)&&!(ex&WS_EX_APPWINDOW);bool transient=own||tool||di::shellSurface(fgExe,cl);desktopLast=di::desktopContext(desktopLast,desktop,transient);return desktopLast;}

 
 std::wstring wk(int i,const wchar_t* suffix){return L"widget"+std::to_wstring(i)+suffix;}
 int wn(int i,const wchar_t* suffix,int def,int lo,int hi){return cfg.num(wk(i,suffix).c_str(),def,lo,hi);}
 void savePos(Widget& a){RECT r;GetWindowRect(a.h,&r);cfg.put(wk(a.kind,L"X").c_str(),r.left);cfg.put(wk(a.kind,L"Y").c_str(),r.top);}
 void widgetSize(Widget& a){float s=GetDpiForWindow(a.h)/96.f;int i=a.kind;int w=wn(i,L"W",i==0?560:270,180,1200),h=wn(i,L"H",i==0?150:150,80,600);MONITORINFO mi{sizeof mi};GetMonitorInfoW(MonitorFromWindow(a.h,MONITOR_DEFAULTTONEAREST),&mi);RECT r;GetWindowRect(a.h,&r);int ww=std::min((int)(w*s),(int)(mi.rcWork.right-mi.rcWork.left)),hh=std::min((int)(h*s),(int)(mi.rcWork.bottom-mi.rcWork.top));int xx=std::clamp((int)r.left,(int)mi.rcWork.left,(int)mi.rcWork.right-ww),yy=std::clamp((int)r.top,(int)mi.rcWork.top,(int)mi.rcWork.bottom-hh);SetWindowPos(a.h,nullptr,xx,yy,ww,hh,SWP_NOZORDER|SWP_NOACTIVATE);}
 void widgetMenu(Widget& a){navigate(4);widgetSelected=a.kind;widgetEditing=true;scroll=wantedScroll=0;dirty=true;}

 static LRESULT CALLBACK snapGuideProc(HWND h,UINT m,WPARAM w,LPARAM l){
  auto* a=(App*)GetWindowLongPtrW(h,GWLP_USERDATA);
  if(m==WM_NCCREATE){a=(App*)((CREATESTRUCTW*)l)->lpCreateParams;SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)a);}
  if(!a)return DefWindowProcW(h,m,w,l);
  if(m==WM_ERASEBKGND)return 1;
  if(m==WM_PAINT){
   PAINTSTRUCT ps{};HDC dc=BeginPaint(h,&ps);RECT r{};GetClientRect(h,&r);
   HBRUSH background=CreateSolidBrush(RGB(0,0,0));FillRect(dc,&r,background);DeleteObject(background);
   auto accent=a->colors().accent;if((accent&0xffffff)<0x101010)accent=0xffffff;
   HPEN pen=CreatePen(PS_SOLID,2,RGB((accent>>16)&0xff,(accent>>8)&0xff,accent&0xff));
   auto previous=SelectObject(dc,pen);
   for(int x:a->snapVertical){MoveToEx(dc,x-a->snapArea.left,0,nullptr);LineTo(dc,x-a->snapArea.left,r.bottom);}
   for(int y:a->snapHorizontal){MoveToEx(dc,0,y-a->snapArea.top,nullptr);LineTo(dc,r.right,y-a->snapArea.top);}
   SelectObject(dc,previous);DeleteObject(pen);EndPaint(h,&ps);return 0;
  }
  return DefWindowProcW(h,m,w,l);
 }
 bool ensureSnapGuides(){
  if(snapGuides&&IsWindow(snapGuides))return true;
  WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);wc.lpfnWndProc=snapGuideProc;wc.lpszClassName=L"DIslandSnapGuides";
  if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
  snapGuides=CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_NOACTIVATE,
   L"DIslandSnapGuides",L"",WS_POPUP,0,0,1,1,nullptr,nullptr,GetModuleHandleW(nullptr),this);
  if(!snapGuides)return false;
  if(!SetLayeredWindowAttributes(snapGuides,RGB(0,0,0),255,LWA_COLORKEY)){
   DestroyWindow(snapGuides);snapGuides=nullptr;return false;
  }
  return true;
 }
 void hideSnapGuides(){
  if(snapGuides&&IsWindow(snapGuides))ShowWindow(snapGuides,SW_HIDE);
  snapVertical.clear();snapHorizontal.clear();
 }
 void destroySnapGuides(){
  hideSnapGuides();
  if(snapGuides){DestroyWindow(snapGuides);snapGuides=nullptr;}
 }
 void showSnapGuides(const RECT& area,std::vector<int> vertical,std::vector<int> horizontal){
  if(vertical.empty()&&horizontal.empty()){hideSnapGuides();return;}
  if(!ensureSnapGuides())return;
  snapArea=area;snapVertical=std::move(vertical);snapHorizontal=std::move(horizontal);
  SetWindowPos(snapGuides,HWND_TOPMOST,area.left,area.top,area.right-area.left,area.bottom-area.top,SWP_NOACTIVATE|SWP_SHOWWINDOW);
  InvalidateRect(snapGuides,nullptr,FALSE);UpdateWindow(snapGuides);
 }
 void applyWidgetPreset(int kind,int preset){
  auto it=std::find_if(widgets.begin(),widgets.end(),[kind](auto& z){return z->kind==kind;});
  HWND target=it==widgets.end()?nullptr:it->get()->h;
  MONITORINFO mi{sizeof mi};
  auto monitor=target?MonitorFromWindow(target,MONITOR_DEFAULTTONEAREST):MonitorFromWindow(hwnd,MONITOR_DEFAULTTOPRIMARY);
  if(!monitor||!GetMonitorInfoW(monitor,&mi))return;
  const double dpi=target?GetDpiForWindow(target)/96.:scale();
  int width=static_cast<int>(std::lround(wn(kind,L"W",kind==0?560:270,180,1200)*dpi));
  int height=static_cast<int>(std::lround(wn(kind,L"H",150,80,600)*dpi));
  if(target){RECT current{};GetWindowRect(target,&current);width=current.right-current.left;height=current.bottom-current.top;}
  const auto position=di::widgetPresetPosition(preset,
   {mi.rcWork.left,mi.rcWork.top,mi.rcWork.right,mi.rcWork.bottom},std::max(1,width),std::max(1,height),
   std::max(4,static_cast<int>(std::lround(8*dpi))));
  hideSnapGuides();
  cfg.put(wk(kind,L"X").c_str(),position.left);cfg.put(wk(kind,L"Y").c_str(),position.top);
  if(target)SetWindowPos(target,nullptr,position.left,position.top,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
  dirty=true;
 }

 static LRESULT CALLBACK widgetProc(HWND h,UINT m,WPARAM w,LPARAM l){auto*a=(App*)GetWindowLongPtrW(h,GWLP_USERDATA);if(m==WM_NCCREATE){a=(App*)((CREATESTRUCTW*)l)->lpCreateParams;SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)a);}if(!a)return DefWindowProcW(h,m,w,l);auto it=std::find_if(a->widgets.begin(),a->widgets.end(),[h](auto&z){return z->h==h;});if(it!=a->widgets.end()){auto&z=**it;if(m==WM_MOVING){if(auto* proposed=reinterpret_cast<RECT*>(l)){const int width=proposed->right-proposed->left,height=proposed->bottom-proposed->top;MONITORINFO mi{sizeof mi};auto monitor=MonitorFromRect(proposed,MONITOR_DEFAULTTONEAREST);if(monitor&&GetMonitorInfoW(monitor,&mi)){std::vector<di::CaptureBounds> others;for(auto& other:a->widgets)if(other->h!=h&&IsWindowVisible(other->h)){RECT r{};if(GetWindowRect(other->h,&r))others.push_back({r.left,r.top,r.right,r.bottom});}const int threshold=std::max(4,static_cast<int>(std::lround(8.*GetDpiForWindow(h)/96.)));auto snapped=di::snapWidgetBounds({proposed->left,proposed->top,proposed->right,proposed->bottom},{mi.rcWork.left,mi.rcWork.top,mi.rcWork.right,mi.rcWork.bottom},others,threshold);proposed->left=snapped.left;proposed->top=snapped.top;proposed->right=proposed->left+width;proposed->bottom=proposed->top+height;a->showSnapGuides(mi.rcWork,std::move(snapped.vertical),std::move(snapped.horizontal));}}return TRUE;}if(m==WM_LBUTTONDOWN&&!a->wn(z.kind,L"Lock",0,0,1)){ReleaseCapture();SendMessageW(h,WM_NCLBUTTONDOWN,HTCAPTION,0);return 0;}if(m==WM_CANCELMODE){a->hideSnapGuides();return 0;}if(m==WM_EXITSIZEMOVE){a->hideSnapGuides();a->savePos(z);return 0;}if(m==WM_CONTEXTMENU){a->hideSnapGuides();a->widgetMenu(z);return 0;}if(m==WM_CLOSE){a->hideSnapGuides();PostMessageW(a->hwnd,WM_APP+4,z.kind,0);return 0;}if(m==WM_DESTROY){a->hideSnapGuides();return 0;}}if(m==WM_ERASEBKGND)return 1;return DefWindowProcW(h,m,w,l);}
 void syncWidgets(){for(auto it=widgets.begin();it!=widgets.end();){if(!widgetOn((*it)->kind)){auto h=(*it)->h;(*it)->c.reset();DestroyWindow(h);it=widgets.erase(it);}else ++it;}for(int i=0;i<typeCount;i++){if(!widgetOn(i)||std::any_of(widgets.begin(),widgets.end(),[i](auto&x){return x->kind==i;}))continue;auto a=std::make_unique<Widget>();a->kind=i;int x=wn(i,L"X",i==0?std::max(0,(GetSystemMetrics(SM_CXSCREEN)-560)/2):40+i*23,-50000,50000),y=wn(i,L"Y",i==0?180:100+i*35,-50000,50000);a->h=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOREDIRECTIONBITMAP,L"DIslandWidget",types[i],WS_POPUP,x,y,270,150,nullptr,nullptr,GetModuleHandleW(nullptr),this);if(!a->h)continue;try{a->c=std::make_unique<Canvas>(gfx,a->h);widgetSize(*a);widgets.push_back(std::move(a));}catch(...){DestroyWindow(a->h);}}}
 void drawWidget(Widget&a){auto&c=*a.c;c.begin();float w=c.W(),h=c.H(),alpha=wn(a.kind,L"Opacity",100,20,100)/100.f;int materialW=wn(a.kind,L"Material",a.kind==0?2:0,0,2);if(materialW!=2)c.fill(rect(1,1,w-2,h-2),rgb(colors().panel,alpha*(materialW==1?.55f:.93f)),22);auto txt=rgb(a.kind==0?clockColor:colors().text,alpha),acw=rgb((unsigned)(wn(a.kind,L"Accent",-1,-1,0xffffff)<0?accent:wn(a.kind,L"Accent",accent,0,0xffffff)),alpha);auto center=[&](const std::wstring&s,float y,float ht,float sz,Color col,bool bold=false){c.text(s,rect(10,y,w-20,ht),sz,col,bold,true);};switch(a.kind){case 0:{auto day=upper(datefmt(L"dddd"));auto f=gfx.font(dayfont)?dayfont:L"Segoe UI";float spacing=(float)cfg.num(L"clockSpacing",8,0,30);float sz=std::min((float)cfg.num(L"clockSize",48,20,120),(w-20)/std::max(1.f,(float)day.size()*.70f+spacing*day.size()/48));c.text(day,rect(4,4,w-8,h*.52f),sz,txt,false,true,f,spacing);auto tf=gfx.font(timefont)?timefont:L"Segoe UI";c.text(upper(datefmt(L"dd MMMM, yyyy"))+L".",rect(4,h*.53f,w-8,h*.20f),std::max(8.f,h*.09f*cfg.num(L"clockTimeScale",100,50,200)/100),txt,false,true,tf,1.8f);c.text(L"- "+upper(timefmt(cfg.num(L"24h",0,0,1)?L"HH:mm":L"hh:mm tt"))+L" -",rect(4,h*.75f,w-8,h*.20f),std::max(8.f,h*.085f*cfg.num(L"clockTimeScale",100,50,200)/100),txt,false,true,tf,1.8f);break;}case 1:center(timefmt(L"HH:mm"),10,h*.6f,std::min(62.f,h*.44f),acw,true);center(datefmt(L"ddd, dd MMMM"),h*.68f,h*.22f,14,txt);break;case 2:{center(L"SYSTEM",5,22,12,acw,true);MEMORYSTATUSEX m{sizeof m};GlobalMemoryStatusEx(&m);center(ram(),32,26,13,txt);c.fill(rect(18,62,w-36,7),rgb(accent,.2f),3);c.fill(rect(18,62,(w-36)*m.dwMemoryLoad/100,7),acw,3);center(cpu(),78,25,12,txt);center(L"CPU load · "+std::to_wstring(cpuLoad)+L"%",105,25,13,txt);break;}case 3:{SYSTEMTIME st;GetLocalTime(&st);std::tm tm{};tm.tm_year=st.wYear-1900;tm.tm_mon=st.wMonth-1;tm.tm_mday=1;tm.tm_isdst=-1;mktime(&tm);int start=tm.tm_wday;std::tm n=tm;n.tm_mon++;n.tm_mday=0;mktime(&n);int count=n.tm_mday;center(datefmt(L"MMMM yyyy"),3,22,14,acw,true);float cw=(w-20)/7,ch=(h-35)/7;const wchar_t* days[]={L"S",L"M",L"T",L"W",L"T",L"F",L"S"};for(int i=0;i<7;i++)c.text(days[i],rect(10+i*cw,26,cw,ch),10,txt,false,true);for(int i=1;i<=count;i++){int k=start+i-1;auto r=rect(10+(k%7)*cw,26+ch*(1+k/7),cw,ch);if(i==st.wDay)c.fill(r,acw,6);c.text(std::to_wstring(i),r,11,i==st.wDay?rgb(0x13221a):txt,false,true);}break;}case 4:center(L"BATTERY",5,30,12,acw,true);center(battery(),35,h-40,26,txt,true);break;case 5:{auto m=media.get();center(m.title.empty()?L"Nothing playing":m.title,5,h*.35f,17,acw,true);center(m.artist,h*.36f,24,12,txt);float f=m.duration?(float)(m.now()/m.duration):0;c.fill(rect(12,h-25,w-24,5),rgb(accent,.2f),2);if(f)c.fill(rect(12,h-25,(w-24)*f,5),acw,2);break;}case 6:if(!c.picture(photo,rect(0,0,w,h),22))center(L"Choose a photo",0,h,16,txt);break;case 7:center(L"FOCUS",5,28,12,acw,true);center(focus(),30,h-36,42,txt,true);break;case 8:center(L"TO-DO · "+std::to_wstring(tasks.size()),4,24,12,acw,true);for(size_t i=0;i<tasks.size()&&i<4;i++)c.text(L"• "+tasks[i],rect(14,static_cast<float>(30+24*i),w-28,24),13,txt);break;case 9:{auto v=weather.get();center(v.city.empty()?L"WEATHER":v.city,4,28,12,acw,true);center(v.temperature,32,h*.48f,36,txt,true);center(v.description,h*.76f,h*.18f,12,txt);break;}}c.end();}
 int cpuLoad=0;unsigned long long oldIdle=0,oldTotal=0;void sampleCpu(){FILETIME idle,kernel,userT;if(!GetSystemTimes(&idle,&kernel,&userT))return;auto v=[](FILETIME t){return (static_cast<unsigned long long>(t.dwHighDateTime)<<32)|t.dwLowDateTime;};auto i=v(idle),t=v(kernel)+v(userT);if(oldTotal&&t>oldTotal)cpuLoad=(int)std::clamp(100.*(1.-double(i-oldIdle)/double(t-oldTotal)),0.,100.);oldIdle=i;oldTotal=t;}
 di::FrameCadence cadence;
 const std::chrono::steady_clock::time_point cadenceStart=std::chrono::steady_clock::now();
 uint64_t lastPowerBucket=0,lastIdleBucket=0;
 unsigned widgetMinute=~0u;
 bool mediaAnimating=false;
 static constexpr UINT_PTR modalAlarmTimer=2;
 void checkTimerCompletion(){
  const auto now=clockNow();
  const bool focusDone=focusClock.complete(now,focusMinutes*60.);
  const bool timerDone=timerClock.complete(now,timerMinutes*60.);
  if(focusDone||timerDone){MessageBeep(MB_OK);dirty=true;}
 }
 unsigned nextFrameDelay(){
  if(hidden||manualHidden||hideForFileTransfer)return di::frameDelayMs(true,false,false);
  const bool visible=IsWindowVisible(hwnd)!=FALSE;
  const bool active=reveal.active||drag||pendingTransfer||fileMarquee||morphElapsed<1||finishMorph||
   (visible&&(dirty||mediaAnimating||std::abs(carouselShift)>.01f||std::abs(scroll-wantedScroll)>.15f));
  return di::frameDelayMs(!visible,expanded||navOnly,active);
 }
 void timer(){
  const auto now=std::chrono::steady_clock::now();
  cadence.advance(static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(now-cadenceStart).count()));
  recorder.poll();
  if(recordingLast!=recorder.running()){
   recordingLast=recorder.running();if(recordingLast)recordingStart=clockNow();
   NOTIFYICONDATAW n{sizeof n};n.hWnd=hwnd;n.uID=1;n.uFlags=NIF_TIP;
   wcscpy_s(n.szTip,recordingLast?L"DIsland · recording display":L"DIsland · desktop shell");
   Shell_NotifyIconW(NIM_MODIFY,&n);dirty=true;
  }
  bool down=(GetAsyncKeyState(VK_LBUTTON)&0x8000)||(GetAsyncKeyState(VK_RBUTTON)&0x8000);
  if(down&&!lastOutsideDown&&closeOutside&&(expanded||navOnly)&&!dialogOpen&&!drag&&!pendingTransfer&&!draggingTransfer&&!fileMarquee){
   POINT p;GetCursorPos(&p);RECT r;GetWindowRect(hwnd,&r);
    const auto v=viewport();r={r.left+v.left,r.top+v.top,r.left+v.right,r.top+v.bottom};
   if(!PtInRect(&r,p))collapse();
  }
  lastOutsideDown=down;
  double dt=std::clamp(std::chrono::duration<double>(now-lastFrame).count(),0.,.1);lastFrame=now;
  if(fileMarquee&&fileMarquee->moved)scrollFileMarquee(dt);
  checkTimerCompletion();
  if(expanded&&(page==7||(page==0&&dashboardFace==di::DashboardTimers))&&cadence.crossed(4))dirty=true;
  const bool widgetPass=cadence.first||cadence.crossed(6);
  const bool second=cadence.first||cadence.crossed(60);
  bool minuteChanged=false;
  if(second){
   SYSTEMTIME local{};GetLocalTime(&local);
   const unsigned stamp=(local.wDay*24u+local.wHour)*60u+local.wMinute;
   minuteChanged=stamp!=widgetMinute;widgetMinute=stamp;
  }
  if(widgetPass)updateActivities();
  if(!expanded&&!navOnly&&activities.primary(clockNow())==di::Charging&&clockNow()<activities.until)dirty=true;
  if(expanded&&page==8&&cadence.crossed(15))dirty=true;
  if(expanded&&page==8&&cadence.crossed(120))controlService.refreshBrightness();
  if(expanded&&page==8&&cadence.crossed(600)){controlService.scanWifi(false);if(controlView==2)controlService.scanBt();}
  reveal.update(hwnd);
  if(second){
   const bool hadCpuSample=oldTotal!=0;sampleCpu();if(hadCpuSample&&oldTotal){dashboardCpuHistory.push_back(cpuLoad);if(dashboardCpuHistory.size()>60)dashboardCpuHistory.erase(dashboardCpuHistory.begin());}
   if(colorSource==2||musicPrefs.adaptive){
    auto m=media.get();if(lastPalette!=m.art){lastPalette=m.art;palette(m.art);}
   }
   if(expanded||navOnly||minuteChanged)dirty=true;
  }
  if(widgetPass||second){
   const bool full=fullscreen();hidden=!karaokeOpen&&autoHide&&!paletteFullscreenOverride&&!recorder.running()&&!selection.window&&full;
   const auto fullscreenMonitor=widgets.empty()?nullptr:widgetFullscreenMonitor(GetForegroundWindow());
   for(auto& a:widgets){
    const bool show=!fullscreenMonitor||MonitorFromWindow(a->h,MONITOR_DEFAULTTONEAREST)!=fullscreenMonitor;
    const bool was=IsWindowVisible(a->h)!=FALSE;
    if(show&&!was){
     const auto anchor=a->placed?nullptr:desktopWidgetAnchor(a->h);
     const UINT flags=SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW|(a->placed?SWP_NOZORDER:0);
     bool shown=SetWindowPos(a->h,anchor,0,0,0,0,flags)!=FALSE;
     if(!shown&&!a->placed&&anchor!=HWND_NOTOPMOST)
      shown=SetWindowPos(a->h,HWND_NOTOPMOST,0,0,0,0,flags)!=FALSE;
     a->placed|=shown;
     drawWidget(*a);
    }else if(!show&&was)ShowWindow(a->h,SW_HIDE);
    else if(show&&second&&(a->kind>1||minuteChanged||(expanded&&(page==4||page==6))))drawWidget(*a);
   }
  }
  bool visible=updateVisibility();
  if(videoPosters.harvest()&&expanded&&page==3)dirty=true;
    if(cadence.crossed(180)&&(colorSource==1||colorSource==3||material==4)){
    auto old=glassPath;refreshGlass();
    if(old!=glassPath){if(colorSource==1||colorSource==3)wallpaperSeed=samplePalette(glassPath);dirty=true;}
   }
   bool mediaVisible=visible&&expanded&&(page==1||(page==0&&!dashboardPower&&dashboardFace==di::DashboardHome))&&!quickOpen;
   bool compactVisible=visible&&!expanded&&!navOnly&&di::musicActivity(activities.idlePrimary(clockNow()));bool playing=(mediaVisible||compactVisible)&&media.get().playing;
   bool gifVisible=mediaVisible&&page==1&&!hoverPlayer&&!karaokeOpen;
   if(gifVisible){auto m=media.get();gifChoice.update(gifPath,m.title+L"\n"+m.artist+L"\n"+m.album,[this](size_t n){return std::uniform_int_distribution<size_t>(0,n-1)(gifRng);});}
   gif.setRunning(gifVisible&&playing&&lyricMotion());
   bool animateCover=(mediaVisible||compactVisible)&&musicPrefs.audioReactive&&!musicPrefs.reducedMotion;
   mediaAnimating=playing&&(lyricMotion()||animateCover);if(mediaAnimating)dirty=true;
   musicTick(visible,compactVisible);
   bool avatarVisible=visible&&expanded&&page==0&&!quickOpen&&!profileEditing&&dashboardFace!=di::DashboardTimers&&!dashboardPower&&(dashboardFace!=2||dashboardSystemStyle==0);
   avatarGif.setRunning(avatarVisible&&animations&&!musicPrefs.reducedMotion);
   if(avatarVisible&&avatarGif.due())dirty=true;
   if(visible&&expanded&&page==0){tickDashboardFlip();if(cadence.crossed(12))dirty=true;}
  coverAudio.setEnabled(playing&&animateCover);
  if(hidden||manualHidden)return;
  if(buttonMotionPending&&expanded)dirty=true;
  if(recorderMenuOpen()&&clockNow()-recorderMenuSince<.22)dirty=true;
  if(std::abs(carouselShift)>.01f){carouselShift=animations?carouselShift*(float)std::exp(-dt*19):0;dirty=true;}else if(carouselShift!=0){carouselShift=0;dirty=true;}
  if(morphElapsed<1){if(sceneReady)morphElapsed=animations?std::min(1.,morphElapsed+dt/((pageResizing?.35:.50)*100/motion)):1.;if(morphElapsed>=1){curW=restW;curH=restH;outgoingScene.Reset();pageResizing=false;finishMorph=true;}dirty=true;}
  if(morphElapsed>=1&&pendingNav){auto run=std::move(pendingNav);pendingNav={};run();}
  if(morphElapsed>=1&&sceneReady&&pendingKeyboardPage){
   const int next=*pendingKeyboardPage;pendingKeyboardPage.reset();
   if(expanded&&next!=page)navigate(next);
  }
 if(pageMotion<1)pageMotion=animations?std::min(1.f,pageMotion+(float)(dt/.16)):1.f;if(std::abs(wantedScroll-scroll)>.15f){scroll=animations?scroll+(wantedScroll-scroll)*(float)(1-std::exp(-dt*18)):wantedScroll;dirty=true;}else if(scroll!=wantedScroll){scroll=wantedScroll;dirty=true;}
  if(gifVisible&&gif.due())dirty=true;
   if(!expanded&&!navOnly&&cadence.crossed(12)&&media.get().playing)dirty=true;
  if(animateCover){
   auto samples=playing?coverAudio.bands():di::SpectrumBands{};
   for(size_t i=0;i<coverBands.size();++i){
    float& bar=coverBands[i];float target=samples[i],prior=bar;
    bar+=static_cast<float>(1-std::exp(-dt*(target>bar?30.:13.)))*(target-bar);
    if(prior>=.012f||bar>=.012f)dirty|=std::abs(prior-bar)>.001f||((prior>=.012f)!=(bar>=.012f));
   }
   if(playing&&animations){constexpr float tau=2.f*std::numbers::pi_v<float>;coverRotation=std::fmod(coverRotation+static_cast<float>(dt)*tau/23.5f,tau);dirty=true;}
  }else coverBands.fill(0);
   if(animations&&playing){phase=std::fmod(phase+(float)(speed*dt*.045),6.2831853f);dirty=true;}
   if(dirty&&(visible||morphElapsed<1||finishMorph)){dirty=false;draw();}}
 
 void tray(bool add){NOTIFYICONDATAW n{sizeof n};n.hWnd=hwnd;n.uID=1;n.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;n.uCallbackMessage=TRAY;n.hIcon=LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(101));if(!n.hIcon)n.hIcon=LoadIconW(nullptr,IDI_APPLICATION);wcscpy_s(n.szTip,L"DIsland · desktop shell");Shell_NotifyIconW(add?NIM_ADD:NIM_DELETE,&n);}
 void trayMenu(){HMENU m=CreatePopupMenu();AppendMenuW(m,MF_STRING,1,L"Open DIsland");AppendMenuW(m,MF_STRING,2,L"Wallpapers");AppendMenuW(m,MF_STRING,3,L"Widgets");AppendMenuW(m,MF_STRING,4,L"Settings");AppendMenuW(m,MF_STRING,7,L"Timers");AppendMenuW(m,MF_STRING,8,L"Controls");AppendMenuW(m,MF_STRING,6,recorder.running()?L"Stop recording":L"Start screen recording");AppendMenuW(m,MF_SEPARATOR,0,nullptr);AppendMenuW(m,MF_STRING,5,L"Exit");POINT p;GetCursorPos(&p);desktopVisible();SetForegroundWindow(hwnd);dialogOpen=true;int cmd=TrackPopupMenu(m,TPM_RETURNCMD|TPM_NONOTIFY,p.x,p.y,0,hwnd,nullptr);dialogOpen=false;DestroyMenu(m);if(cmd==1)openDefault();if(cmd==2)navigate(3);if(cmd==3)navigate(4);if(cmd==4)navigate(6);if(cmd==6)toggleRecording();if(cmd==7)navigate(7);if(cmd==8)navigate(8);if(cmd==5)DestroyWindow(hwnd);}
  void wheel(int delta,POINT pt){
   ScreenToClient(hwnd,&pt);
   if(!sceneReady||!di::insideBounds(viewport(),pt.x,pt.y))return;
   pt.x-=originX();pt.y-=originY();float x=pt.x/scale(),y=pt.y/scale();
   if(drag||quickOpen||recorderMenuOpen())return;if(expanded&&page==0&&!profileEditing&&(dashboardPower||dashboardFace==2)){wantedScroll=std::clamp(wantedScroll-delta/120.f*48.f,0.f,maxScroll);dirty=true;return;}if((karaokeOpen||(expanded&&page==1))&&insideFileRect(lyricArea,x,y)){
    auto m=media.get();const auto& lines=manualLyrics&&localTrack==m.title+L"\n"+m.artist?localLyrics:m.lines();if(!lines.empty()){if(clockNow()>=browseUntil)browseLine=std::max(0,di::lyricIndex(lines,m.now()));browseLine=std::clamp(browseLine+(delta>0?-1:1),0,int(lines.size())-1);browseUntil=clockNow()+3.;dirty=true;}return;}if(karaokeOpen)return;
   if(!expanded&&!navOnly){idleWheel+=delta;int n=idleWheel/WHEEL_DELTA;idleWheel%=WHEEL_DELTA;if(n){activities.cycle(n,clockNow());hoverSince=0;refreshIdleGeometry();dirty=true;}return;}if(navOnly||hoverPlayer)return;
  if(morphElapsed<1)return;
  auto contains=[&](D2D1_RECT_F r){return r.right>r.left&&r.bottom>r.top&&x>=r.left&&x<=r.right&&y>=r.top&&y<=r.bottom;};
   // Month scrolling belongs to the calendar card; everything else on the
   // Dashboard still scrolls the page.
   if(page==0&&expanded&&dashboardCalendar&&dashboardFace==di::DashboardHome&&contains(dashboardCalendarBounds)){
    const int steps=delta/WHEEL_DELTA;if(steps){dashboardMonth=std::clamp(dashboardMonth+steps,-240,240);dirty=true;}return;
   }
  SlideHit* hovered=nullptr;for(auto it=sliders.rbegin();it!=sliders.rend();++it)if(it->wheel&&contains(it->r)){hovered=&*it;break;}
   const bool navArea=footerNavigation()?y>=targetH/scale()-footerHeight-2:x<(navLabels?119.f:60.f);
   const bool browse=page==3&&!navArea&&(maxScroll<=1.f||contains(wallpaperPreviewBounds));
   int route=di::wheelTarget(hovered!=nullptr,browse,!navArea&&maxScroll>1.f);
  if(route!=wheelRoute){wheelRemainder=0;wheelRoute=route;}wheelRemainder+=delta;int steps=wheelRemainder/WHEEL_DELTA;wheelRemainder%=WHEEL_DELTA;if(!steps)return;
  if(route==0){hovered->wheel(steps);}
  else if(route==1){for(int i=0;i<std::abs(steps);++i)step(steps>0?-1:1);}
  else if(route==2)wantedScroll=std::clamp(wantedScroll-steps*72.f,0.f,maxScroll);
   else navigate(di::relativePanel(navOrder,page,-steps));
  dirty=true;
 }
 LRESULT hitTest(POINT p){
   ScreenToClient(hwnd,&p);
   if(morphElapsed<1)return di::insideBounds(viewport(),p.x,p.y)?HTCLIENT:HTTRANSPARENT;
   float w=targetW/scale(),h=targetH/scale(),x=(p.x-originX())/scale(),y=(p.y-originY())/scale();
  auto bodyHit=[&](float localX,float width){
   if(localX<0||localX>=width||y<0||y>=h)return false;
   float r=std::min(static_cast<float>(radius),std::min(h,width)/2);
    if(targetAttached&&(targetBottom?y>=h-r:y<=r))return true;
   float dx=std::max({r-localX,0.f,localX-(width-r)}),dy=std::max({r-y,0.f,y-(h-r)});
   return dx*dx+dy*dy<=r*r;
  };
  if(expanded||navOnly)return bodyHit(x,w)?HTCLIENT:HTTRANSPARENT;
  float main=std::min(idleMainW,w),left=(w-main)/2;
  if(bodyHit(x-left,main))return HTCLIENT;
  const auto list=activities.idleBadges(clockNow());
  for(size_t i=0;i<list.size();++i){float cx=di::badgeCenter(i,main,left),cy=h/2;if(cx>=14.9f&&cx+14.9f<=w&&(x-cx)*(x-cx)+(y-cy)*(y-cy)<=225)return HTCLIENT;}
  return HTTRANSPARENT;
 }
  void transitionNavClick(int px,int py){
   if(!pageResizing||!outgoingScene||!cv)return;
   if(sceneFooter&&sceneReady){
    const auto v=viewport();const float s=scale();
    if(!di::insideBounds(v,px,py))return;
    const auto panel=rect(v.left/s,v.top/s,(v.right-v.left)/s,(v.bottom-v.top)/s);
    if(panel.bottom-panel.top>=footerHeight&&panel.right-panel.left>=36.f){
     const auto f=footerLayout(panel);const float x=px/s,y=py/s;
     if(insideFileRect(f.next,x,y)){pendingNav=[this]{navigate(di::relativePanel(navOrder,page,1));};return;}
     if(insideFileRect(f.strip,x,y)){
      const float shift=outgoingFooter?footerShift():0.f;
      const auto slot=static_cast<int>(std::floor((x-(f.strip.left+f.strip.right)/2)/f.cell-shift+.5f));
      if(insideFileRect(f.tab(slot+shift),x,y)){
       const int id=di::relativePanel(navOrder,page,slot);
       pendingNav=[this,id]{if(id!=page)navigate(id);};
      }
      return;
     }
    }
   }
   bool old=di::outgoingNavAt(morphElapsed,sceneReady&&cv->scene);auto* bitmap=old?outgoingScene.Get():cv->scene.Get();
   if(old?outgoingFooter:sceneFooter)return;
   auto size=bitmap->GetPixelSize();
   int sx=xOffset(static_cast<int>(size.width));
   int sy=sceneOffsetY(viewport(),static_cast<int>(size.height),old?outgoingCentered:targetCentered,old?outgoingBottom:targetBottom);
  auto slide=di::panelSlide(morphElapsed,transitionDirection);
  float x=(px-sx)/scale()-(old?slide.outgoing:slide.incoming),y=(py-sy)/scale();
  auto& source=old?oldNavHits:hits;size_t count=old?source.size():std::min(navHitCount,source.size());
  for(size_t i=count;i-->0;){auto r=source[i].r;
   if(x>=r.left&&x<=r.right&&y>=r.top&&y<=r.bottom){pendingNav=source[i].action;return;}}
 }
 static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
  App*a=(App*)GetWindowLongPtrW(h,GWLP_USERDATA);
  if(m==WM_NCCREATE){a=(App*)((CREATESTRUCTW*)l)->lpCreateParams;SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)a);a->hwnd=h;a->navLabels=a->cfg.num(L"navLabels",1,0,1)!=0;}
  if(!a)return DefWindowProcW(h,m,w,l);
  try{switch(m){
   case WM_NCHITTEST:return a->hitTest({GET_X_LPARAM(l),GET_Y_LPARAM(l)});
    case WM_ACTIVATE:if(LOWORD(w)==WA_INACTIVE){a->cancelFileMarquee();a->closeRecorderMenu();if(a->closeOutside&&!a->dialogOpen&&!a->drag&&!a->pendingTransfer&&!a->draggingTransfer&&(a->expanded||a->navOnly))a->collapse();}break;
    case release_update::completed:a->updates.finish();a->dirty=true;return 0;
    case WM_TIMER:if(w==release_update::timerId)a->updates.check(a->cfg,false);else if(w==modalAlarmTimer)a->checkTimerCompletion();else a->timer();return 0;
   case WM_ERASEBKGND:return 1;
   case WM_PAINT:{PAINTSTRUCT ps;BeginPaint(h,&ps);EndPaint(h,&ps);a->dirty=true;return 0;}
     case WM_MOUSEMOVE:{
      if(a->fileMarquee){a->moveFileMarquee({GET_X_LPARAM(l),GET_Y_LPARAM(l)});return 0;}
     if(a->pendingTransfer&&(w&MK_LBUTTON)){
      POINT p{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ClientToScreen(h,&p);
      const UINT dpi=GetDpiForWindow(h);
      if(std::abs(p.x-a->transferStart.x)>=std::max(1,GetSystemMetricsForDpi(SM_CXDRAG,dpi))||
         std::abs(p.y-a->transferStart.y)>=std::max(1,GetSystemMetricsForDpi(SM_CYDRAG,dpi))){
       a->startOutboundDrag();return 0;
      }
     }
    if(a->drag){auto r=a->dragRect;float x=(GET_X_LPARAM(l)-a->originX())/a->scale(),width=r.right-r.left;
     if(!a->relativeDrag||a->dragMoved||std::abs(x-a->dragPressX)>=2.f){
      a->dragMoved=true;a->dragValue=a->relativeDrag?di::styledSliderValue(a->dragInitial,x-a->dragPressX,width):di::styledSliderValue(0,x-r.left,width);
      a->drag(a->dragValue);a->dirty=true;
     }}
    a->pointer={GET_X_LPARAM(l)-a->originX(),GET_Y_LPARAM(l)-a->originY()};a->pointerInside=true;TRACKMOUSEEVENT t{sizeof t,TME_LEAVE,h,0};TrackMouseEvent(&t);int hv=a->hoverId();if(a->drag||a->recorderMenuOpen()||hv!=a->lastHover){a->lastHover=hv;a->dirty=true;}return 0;}
   case WM_MOUSELEAVE:a->pointerInside=false;a->lastHover=-2;a->dirty=true;return 0;
     case WM_LBUTTONDOWN:{
      if(a->draggingTransfer)return 0;
      a->suppressTransferClick=false;a->dirty=true;
       if(!a->sceneReady||a->morphElapsed<1||a->recorderMenuOpen())return 0;
     float x=(GET_X_LPARAM(l)-a->originX())/a->scale(),y=(GET_Y_LPARAM(l)-a->originY())/a->scale();
     if(a->expanded&&a->page==12&&a->insideFileRect(a->fileViewport,x,y))a->activeFileClipboard=y>=a->fileSections[1].top;
     if(a->beginFileMarquee({GET_X_LPARAM(l),GET_Y_LPARAM(l)},x,y))return 0;
    for(auto it=a->sliders.rbegin();it!=a->sliders.rend();++it){auto r=it->r;if(a->validFocusRect(r)&&x>=r.left&&x<=r.right&&y>=r.top&&y<=r.bottom){
     a->endEdit(true);a->drag=it->change;a->dragRect=r;a->relativeDrag=it->relativeValue>=0;a->dragMoved=false;a->dragPressX=x;
     a->dragInitial=a->dragValue=a->relativeDrag?it->relativeValue:di::styledSliderValue(0,x-r.left,r.right-r.left);
      SetCapture(h);if(!a->relativeDrag)a->drag(a->dragValue);a->dirty=true;return 0;}}
     for(auto it=a->hits.rbegin();it!=a->hits.rend();++it){
      const auto r=it->r;
      if(x<r.left||x>r.right||y<r.top||y>r.bottom)continue;
       if((it->transfer||it->pressBound)&&a->validFocusRect(r)){
        if(it->transfer)a->pendingTransfer=it->transfer();
        if(a->pendingTransfer||it->pressBound){
          a->pendingClipboard=it->clipboard;
         a->pendingTransferHit=r;a->pendingTransferClick=it->action;
         a->transferStart={GET_X_LPARAM(l),GET_Y_LPARAM(l)};ClientToScreen(h,&a->transferStart);SetCapture(h);
        }else a->suppressTransferClick=true;
      }
      break;
     }
     return 0;}
     case WM_CAPTURECHANGED:a->cancelFileMarquee();if(a->pendingTransfer||a->pendingTransferClick)a->suppressTransferClick=true;a->pendingTransfer.reset();a->pendingTransferClick={};a->drag={};a->relativeDrag=false;a->pendingSeek=-1;a->dirty=true;return 0;
     case WM_LBUTTONDBLCLK:{float x=(GET_X_LPARAM(l)-a->originX())/a->scale(),y=(GET_Y_LPARAM(l)-a->originY())/a->scale();
     if(a->expanded&&a->page==12&&a->insideFileRect(a->fileViewport,x,y)){for(const auto& row:a->fileRows)if(a->insideFileRect(row.body,x,y)&&!a->insideFileRect(row.check,x,y)&&x<row.body.right-136.f){a->openTransferRow(row.clipboard,row.index);a->suppressTransferClick=true;return 0;}}
     if(a->expanded&&a->page==1&&a->insideFileRect(a->lyricArea,x,y)){a->seekAt=0;a->skipLyricUp=true;a->openKaraoke();return 0;}return SendMessageW(h,WM_LBUTTONDOWN,w,l);}
     case WM_LBUTTONUP:{
      a->dirty=true;if(a->skipLyricUp){a->skipLyricUp=false;return 0;}
      if(a->draggingTransfer)return 0;
      if(a->fileMarquee){a->finishFileMarquee({GET_X_LPARAM(l),GET_Y_LPARAM(l)});return 0;}
     if(a->suppressTransferClick){a->suppressTransferClick=false;return 0;}
      if(a->pendingTransfer||a->pendingTransferClick){
       auto click=std::move(a->pendingTransferClick);auto pressed=a->pendingTransferHit;
       a->pendingTransfer.reset();ReleaseCapture();
       const float x=(GET_X_LPARAM(l)-a->originX())/a->scale(),y=(GET_Y_LPARAM(l)-a->originY())/a->scale();
       a->focusIndex=-1;
       if(click&&a->expanded&&a->morphElapsed>=1&&a->insideFileRect(pressed,x,y))click();
       a->dirty=true;return 0;
      }
    if(a->drag){if(a->relativeDrag&&!a->dragMoved){auto r=a->dragRect;float x=(GET_X_LPARAM(l)-a->originX())/a->scale();a->drag(di::styledSliderValue(0,x-r.left,r.right-r.left));}
     if(a->pendingSeek>=0){auto m=a->media.get();a->media.command(3,m.duration*a->pendingSeek);a->pendingSeek=-1;}a->drag={};a->relativeDrag=false;ReleaseCapture();a->dirty=true;return 0;}
    a->focusIndex=-1;
     if(a->morphElapsed<1){a->transitionNavClick(GET_X_LPARAM(l),GET_Y_LPARAM(l));return 0;}
     if(!a->sceneReady)return 0;
    float x=(GET_X_LPARAM(l)-a->originX())/a->scale(),y=(GET_Y_LPARAM(l)-a->originY())/a->scale();
    if(a->expanded&&a->page==1&&a->insideFileRect(a->lyricArea,x,y)){for(auto& row:a->lyricRows)if(a->insideFileRect(row.first,x,y)){auto m=a->media.get();a->pendingTrack=m.title+L"\n"+m.artist;a->seekTime=row.second;a->seekAt=a->clockNow()+GetDoubleClickTime()/1000.;break;}return 0;}
    if(a->recorderMenuOpen()){a->recorderMenuClick(x,y);return 0;}
    for(auto it=a->hits.rbegin();it!=a->hits.rend();++it)if(x>=it->r.left&&x<=it->r.right&&y>=it->r.top&&y<=it->r.bottom){auto f=it->action;f();a->dirty=true;break;}
    return 0;}
    case WM_MBUTTONUP:if(!a->draggingTransfer&&!a->fileMarquee&&!a->expanded&&!a->navOnly)a->showNavigation();return 0;
    case WM_RBUTTONUP:if(!a->draggingTransfer){if(a->expanded&&a->page==0&&!a->quickOpen&&!a->hoverPlayer&&!a->navOnly){if(a->dashboardPower||a->dashboardFace==2)a->dashboardReturn();else a->dashboardContextMenu();}else a->hideManual();}return 0;
    case WM_MOUSEWHEEL:if(!a->fileMarquee&&!a->draggingTransfer)a->wheel(GET_WHEEL_DELTA_WPARAM(w),POINT{GET_X_LPARAM(l),GET_Y_LPARAM(l)});return 0;
    case WM_CHAR:
     if(a->quickOpen){a->actionChar(w);return 0;}
     if(a->editingTransferSearch){a->transferSearchChar(w);return 0;}
    if(a->commitEdit){if(w==13){a->endEdit(true,true);}else if(w==8){if(a->editAll)a->editBuffer.clear();else if(!a->editBuffer.empty())a->editBuffer.pop_back();a->editAll=false;}else if(w==22){if(OpenClipboard(h)){auto hh=GetClipboardData(CF_UNICODETEXT);if(hh){auto p=(const wchar_t*)GlobalLock(hh);if(p){if(a->editAll)a->editBuffer.clear();a->editBuffer.append(p, std::min<size_t>(wcsnlen_s(p,GlobalSize(hh)/sizeof(wchar_t)),1024));GlobalUnlock(hh);}}CloseClipboard();}a->editAll=false;}else if(w>=32&&a->editBuffer.size()<1024){if(a->editAll)a->editBuffer.clear();a->editAll=false;a->editBuffer+=(wchar_t)w;}a->dirty=true;return 0;}
    break;
      case WM_KEYDOWN:{
      if(a->karaokeOpen){if(w==VK_ESCAPE)a->closeKaraoke();return 0;}
      if(a->fileMarquee){if(w==VK_ESCAPE)a->cancelFileMarquee();return 0;}
      if(a->draggingTransfer)return 0;
       if(a->editingTransferSearch){
        if(w=='K'&&GetKeyState(VK_CONTROL)<0){a->startQuickActions();return 0;}
        if(w=='A'&&GetKeyState(VK_CONTROL)<0){a->selectTransferSearch=true;a->dirty=true;return 0;}
        if(w==VK_ESCAPE||w==VK_RETURN||w==VK_TAB){a->editingTransferSearch.reset();a->dirty=true;return 0;}
        return 0;
      }
      if(w==VK_ESCAPE&&(a->pendingTransfer||a->pendingTransferClick)){a->cancelPendingTransfer();return 0;}
    if(a->recorderMenuOpen()){a->recorderMenuKey(w,(static_cast<ULONG_PTR>(l)&(1u<<30))!=0);return 0;}
    if(a->commitEdit){if(w==VK_ESCAPE)a->endEdit(false);else if(w=='A'&&GetKeyState(VK_CONTROL)<0)a->editAll=true;return 0;}
    if(w=='K'&&GetKeyState(VK_CONTROL)<0){a->startQuickActions();return 0;}
    if(a->quickOpen){a->actionKey(w);a->dirty=true;return 0;}
    if(a->expanded&&a->page==12&&a->sceneReady&&a->morphElapsed>=1){
     const bool clipboard=a->activeFileClipboard;
     if(w=='A'&&GetKeyState(VK_CONTROL)<0){a->filePanel(clipboard).selection.replace(a->visibleFilePaths(clipboard));a->dirty=true;return 0;}
     if(w=='C'&&GetKeyState(VK_CONTROL)<0){auto paths=a->checkedFilePaths(clipboard);if(!paths.empty())a->transferStatus=copyClip(h,di::ClipItem::fromFiles(std::move(paths)))?L"Copied selected files.":L"Could not copy selected files.";a->dirty=true;return 0;}
     if(w==VK_DELETE){a->removeSelectedFiles(clipboard);a->dirty=true;return 0;}
     if(w==VK_ESCAPE&&!a->filePanel(clipboard).selection.empty()){a->filePanel(clipboard).selection.clear();a->dirty=true;return 0;}
    }
     if(w==VK_ESCAPE){if(a->expanded&&a->page==0&&!a->profileEditing&&(a->dashboardPower||a->dashboardFace==2)){a->dashboardReturn();return 0;}if(a->page==3&&a->expanded)a->backWalls();else a->collapse();return 0;}
     if(a->dialogOpen||a->drag)return 0;
     if(w==VK_SPACE&&a->page==1&&a->expanded){
      if(!(static_cast<ULONG_PTR>(l)&(1u<<30))&&GetKeyState(VK_CONTROL)>=0&&
        GetKeyState(VK_SHIFT)>=0&&GetKeyState(VK_MENU)>=0)a->media.command(0);
      return 0;
     }
     const bool gallery=a->page==3&&a->expanded;
     if(w==VK_LEFT||w==VK_RIGHT){
      if(a->expanded&&a->page==0&&!a->profileEditing&&(a->dashboardPower||a->dashboardFace==2)){a->focusStep(w==VK_LEFT?-1:1);a->dirty=true;return 0;}
      const int direction=w==VK_LEFT?-1:1;
      if(a->navOnly){if(a->sceneReady&&a->morphElapsed>=1)a->focusStep(direction);}
      else if(GetKeyState(VK_CONTROL)<0){
       if(a->sceneReady&&a->morphElapsed>=1)a->adjustFocusedSlider(direction);
      }else if(gallery)a->step(direction);
      else if(a->expanded){
       const int next=di::relativePanel(a->navOrder,a->pendingKeyboardPage.value_or(a->page),direction);
       if(a->morphElapsed<1||!a->sceneReady)a->pendingKeyboardPage=next;
       else a->navigate(next);
      }
      a->dirty=true;return 0;
     }
     if(gallery&&w==VK_TAB){a->moveFolder(GetKeyState(VK_SHIFT)<0?-1:1);a->dirty=true;return 0;}
     if(gallery&&w==VK_RETURN&&a->focusIndex==-1){a->apply();a->dirty=true;return 0;}
     if(!a->sceneReady||a->morphElapsed<1)return 0;
     if((a->expanded||a->navOnly)&&(w==VK_TAB||w==VK_UP||w==VK_DOWN))
      a->focusStep(w==VK_UP||(w==VK_TAB&&GetKeyState(VK_SHIFT)<0)?-1:1);
     else if(a->expanded&&(w==VK_PRIOR||w==VK_NEXT)&&a->maxScroll>0){
      a->focusIndex=-1;
      a->wantedScroll=std::clamp(a->wantedScroll+(w==VK_PRIOR?-1.f:1.f)*a->targetH/a->scale()*.65f,0.f,a->maxScroll);
     }
     else if((w==VK_RETURN||w==VK_SPACE)&&a->focusIndex>=0&&a->focusIndex<static_cast<int>(a->hits.size())){
     auto& hit=a->hits[a->focusIndex];if(a->validFocusRect(hit.r)){auto action=hit.action;action();}
    }
     a->dirty=true;return 0;}
    case WM_HOTKEY:if(a->karaokeOpen)return 0;
     if(a->draggingTransfer||a->fileMarquee)return 0;
     if(w>=10&&w<=12&&static_cast<int>(w)-10==a->registeredPalette){
      if(a->quickOpen)a->finishQuickActions();else a->startQuickActions(true);return 0;
     }
    if(w==1){if(a->manualHidden)a->openDefault();else if(a->expanded||a->navOnly)a->collapse();else a->openDefault();}
    else if(w==2)a->navigate(3);else if(w==3)a->toggleRecording();return 0;
   case WM_DPICHANGED:a->sceneReady=false;a->geometry();a->dirty=true;return 0;
     case WM_DISPLAYCHANGE:a->hideSnapGuides();a->geometry();a->dirty=true;return 0;
     case WM_SETTINGCHANGE:if(w==SPI_SETDESKWALLPAPER)a->wallpaperChanged();else if(w==SPI_SETWORKAREA){a->geometry();a->dirty=true;}break;
    case WM_DROPFILES:a->dropFiles(reinterpret_cast<HDROP>(w));return 0;
   case WM_CLIPBOARDUPDATE:a->clipboard();return 0;
   case WM_APP+4:a->toggleWidget((int)w);return 0;
   case TRAY:if(l==WM_RBUTTONUP)a->trayMenu();else if(l==WM_LBUTTONUP)a->openDefault();return 0;
   case WM_CLOSE:DestroyWindow(h);return 0;
    case WM_DESTROY:a->recorder.stop();a->destroySnapGuides();KillTimer(h,1);UnregisterHotKey(h,1);UnregisterHotKey(h,2);UnregisterHotKey(h,3);if(a->registeredPalette>=0)UnregisterHotKey(h,10+a->registeredPalette);RemoveClipboardFormatListener(h);a->tray(false);PostQuitMessage(0);return 0;
  }}catch(const std::exception& e){a->status=utf8(e.what());a->dirty=false;OutputDebugStringW(a->status.c_str());}
  return DefWindowProcW(h,m,w,l);
 }
 int run(){HINSTANCE h=GetModuleHandleW(nullptr);WNDCLASSW w{};w.style=CS_DBLCLKS;w.hInstance=h;w.hCursor=LoadCursorW(nullptr,IDC_ARROW);w.hIcon=LoadIconW(h,MAKEINTRESOURCEW(101));w.lpfnWndProc=proc;w.lpszClassName=L"DIslandMain";RegisterClassW(&w);w.lpfnWndProc=widgetProc;w.lpszClassName=L"DIslandWidget";RegisterClassW(&w);hwnd=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_NOREDIRECTIONBITMAP,L"DIslandMain",L"DIsland",WS_POPUP,0,0,300,52,nullptr,nullptr,h,this);if(!hwnd)throw std::runtime_error("Failed to create island window");geometry();cv=std::make_unique<Canvas>(gfx,hwnd);desktopVisible();syncWidgets();tray(true);DragAcceptFiles(hwnd,TRUE);AddClipboardFormatListener(hwnd);if(!RegisterHotKey(hwnd,1,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,VK_SPACE))status=L"Ctrl+Alt+Space already in use";if(!RegisterHotKey(hwnd,2,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'W'))status=L"Ctrl+Alt+W already in use";if(!RegisterHotKey(hwnd,3,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'R'))status=L"Ctrl+Alt+R already in use";
   paletteChoice=cfg.num(L"paletteShortcut",0,0,3);registerPaletteShortcut(paletteChoice,false);
   hidden=autoHide&&fullscreen();updateVisibility();
   updates.init(hwnd,cfg);
  // Pump input first. Use near deadlines for animation and slower deadlines
  // for static panels, without tying service polling to rendered frames.
 HANDLE frameTimer=CreateWaitableTimerExW(nullptr,nullptr,CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,TIMER_ALL_ACCESS);
  using clk=std::chrono::steady_clock;auto next=clk::now();MSG msg{};bool running=true;
 while(running){
   while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){if(msg.message==WM_QUIT){running=false;break;}if(updates.handleDialog(msg))continue;TranslateMessage(&msg);DispatchMessageW(&msg);}
  if(!running)break;
  auto now=clk::now();
   const auto requested=std::chrono::milliseconds(nextFrameDelay());
   next=std::min(next,now+requested); // Input that needs motion can preempt a quiet deadline.
   if(now>=next){SendMessageW(hwnd,WM_TIMER,1,0);now=clk::now();next=now+std::chrono::milliseconds(nextFrameDelay());}
  auto remain=std::chrono::duration_cast<std::chrono::microseconds>(next-clk::now()).count();if(remain<0)remain=0;
  if(frameTimer){LARGE_INTEGER due;due.QuadPart=-(remain*10)-1;SetWaitableTimer(frameTimer,&due,0,nullptr,nullptr,FALSE);MsgWaitForMultipleObjectsEx(1,&frameTimer,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);}
  else MsgWaitForMultipleObjectsEx(0,nullptr,(DWORD)((remain+999)/1000),QS_ALLINPUT,MWMO_INPUTAVAILABLE);
 }
 if(frameTimer)CloseHandle(frameTimer);for(auto& a:widgets){a->c.reset();DestroyWindow(a->h);}widgets.clear();cv.reset();return (int)msg.wParam;}
};
}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int){
 HANDLE mutex=CreateMutexW(nullptr,FALSE,L"Local\\DIsland-single-instance");
 if(!mutex||GetLastError()==ERROR_ALREADY_EXISTS){if(mutex)CloseHandle(mutex);return 0;}
 SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
 HRESULT h=OleInitialize(nullptr);int result=1;
 if(SUCCEEDED(h)){
  try{App app;app.loadReleaseSettings();result=app.run();}
  catch(const std::exception& e){MessageBoxW(nullptr,utf8(e.what()).c_str(),L"DIsland startup failure",MB_OK|MB_ICONERROR);}
  OleUninitialize();
 }
 CloseHandle(mutex);return result;
}
