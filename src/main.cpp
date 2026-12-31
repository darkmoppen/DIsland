#include "render.hpp"
#include "launcher_pins.hpp"
#include "media.hpp"
#include <winrt/Windows.UI.h>
#include <winrt/Windows.UI.ViewManagement.h>
#include "music_words.hpp"
#include "calculator.hpp"
#include "weather.hpp"
#include "audio.hpp"
#include "controls.hpp"
#include "wallpaper.hpp"
#include "lively_library.hpp"
#include <future>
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
#include "task_list.hpp"
#include "productivity.hpp"
#include <ctime>
#include <unordered_map>
#include <iomanip>
#include <sstream>
#include <utility>
#include <set>
#include <propsys.h>
#include "release-update.hpp"
#include "components.hpp"
#include "recordings.hpp"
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
constexpr const wchar_t* types[]={L"Clock",L"Clock",L"System",L"Calendar",L"Battery",nullptr,L"Photo",L"Focus",L"To-do",L"Weather",L"Visualizer"};
// ID 5 is retired. Preserve IDs used by existing widget configurations.
constexpr int widgetIds[]={0,1,2,3,4,6,7,8,9,10};
constexpr int typeCount=int(std::size(types));
struct Hit{D2D1_RECT_F r;std::function<void()> action;std::function<std::optional<di::ClipItem>()> transfer{};bool pressBound=false;bool clipboard=false;std::wstring hint;};
struct SlideHit{D2D1_RECT_F r;std::function<void(float)> change;std::function<void(int)> wheel;float relativeValue=-1.f;};
struct Widget{int kind;HWND h{};std::unique_ptr<Canvas> c;bool placed=false;};
struct App{
 di::CtrlTap tap;
 bool held[256]{};
 void keyboard(LPARAM input){
  RAWINPUT raw{};UINT size=sizeof raw;
  const UINT bytes=GetRawInputData((HRAWINPUT)input,RID_INPUT,&raw,&size,sizeof(RAWINPUTHEADER));
  if(bytes==UINT(-1)||bytes<sizeof(RAWINPUTHEADER)+sizeof(RAWKEYBOARD)||raw.header.dwType!=RIM_TYPEKEYBOARD)return;
  auto k=raw.data.keyboard;
  unsigned key=k.VKey;
  if(key>=255){tap={};return;}
  bool ctrl=key==VK_CONTROL||key==VK_LCONTROL||key==VK_RCONTROL;
  if(key==VK_CONTROL)key=k.Flags&RI_KEY_E0?VK_RCONTROL:VK_LCONTROL;
  bool down=!(k.Flags&RI_KEY_BREAK);
  bool alone=ctrl&&down&&std::none_of(std::begin(held),std::end(held),[](bool x){return x;});
  held[key]=down;
  if(tap.event(key,ctrl,down,alone,GetMessageTime())&&!setupBusy&&!dialogOpen&&!di::Popup::active&&!immersiveMusic()){
   if(!manualHidden&&(expanded||navOnly))collapse();else navigate(0);
  }
 }
 release_update::Service updates;
 di::MusicPreferences musicPrefs;
 RegionPicker selection;VideoPosters videoPosters;
 Config cfg;Graphics gfx;controls::Service controlService;int controlView=0,navBank=0,powerConfirm=-1;std::wstring powerStatus,wifiPasswordNetwork;Media media;Weather weather;Preview preview;HWND hwnd{};std::unique_ptr<Canvas> cv;std::vector<std::unique_ptr<Widget>> widgets;std::vector<Hit> hits;bool expanded=false,quit=false,dirty=true,hidden=false,manualLyrics=false,dragSeek=false;int page=0;float scroll=0,phase=0;int targetW=0,targetH=0,curW=0,curH=0;RECT monitor{};std::wstring status=L"Ready",videoStatus=L"Choose a local video to begin",wallRoot,folder;di::Library lib;std::map<std::wstring,size_t> indices;size_t folderStart=0;std::wstring username,greeting,profile,photo;di::TaskList tasks;std::vector<std::wstring> shelf,clip;std::vector<di::Line> localLyrics;std::wstring localTrack,artKey,lastPalette;int focusMinutes=25;unsigned accent=ACC,clockColor=0xB11B21;int layout=0,material=di::DefaultMaterial,style=1,wallMode=4;int amp=5,wavelength=25,speed=80,stroke=4,radius=26,opacity=96;bool animations=true,autoHide=true,lyricOpt=false,clipOpt=false;int motion=100;float maxScroll=0; float wantedScroll=0, pageMotion=1; int settingsGroup=0; bool desktopLast=false, opening=false; bool pointerInside=false; POINT pointer{}; int startW=0,startH=0; double morphElapsed=1; std::chrono::steady_clock::time_point lastFrame=std::chrono::steady_clock::now();std::wstring lively,weatherCity,glassPath;
 std::vector<SlideHit> sliders;std::function<void(float)> drag;D2D1_RECT_F dragRect{};bool navOnly=false,dialogOpen=false,lastOutsideDown=false,profileEditing=false;int widgetSelected=0;bool navTop=true,navLabels=false,showGreeting=false,closeOutside=true;std::wstring gifPath,editKey,editBuffer;bool editAll=false;std::function<void(std::wstring)> commitEdit;GifPlayer gif;Recorder recorder;std::wstring recordingExe,recordingDir;int recordingFps=30;float carouselShift=0; int wheelRemainder=0; int wheelRoute=-1; bool pageResizing=false; bool manualHidden=false,widgetEditing=false; int wallReturn=0,toolPage=0,timerMode=0,timerMinutes=10; di::ClockRun focusClock,timerClock,stopwatchClock; std::vector<double> laps; wallpaper::Engine wallEngine;bool recordingLast=false;
 int dashboardSystemStyle=0; float dashboardReturnScroll=0; std::vector<int> dashboardCpuHistory;
 int dashboardFace=0,dashboardLayout=0;bool dashboardPopover=false,dashboardPower=false,dashboardWeatherEdit=false,dashboardEditing=false;di::DashboardWidgets dashboardWidgets;GifPlayer avatarGif;
 di::Activities activities;di::Activity lastPrimary=di::Idle;unsigned lastBadgeMask=0;int batteryPct=-1;bool plugged=false,chargeDismissedForPlug=false;double recordingStart=0;float idleMainW=72;int idleWheel=0;AudioSpectrum coverAudio;di::SpectrumBands coverBands{};float coverRotation=0;
 ComPtr<ID2D1PathGeometry> coverPath;ComPtr<ID2D1StrokeStyle> coverStroke;
 ComPtr<ID2D1Bitmap1> outgoingScene;bool sceneReady=false,scenePanel=false,outgoingPanel=false,finishMorph=false;
 int targetGap=0,startTop=0,restW=0,restH=0,transitionDirection=1,footerDelta=0;
 bool targetCentered=false,targetBottom=false,targetAttached=false;
 bool outgoingCentered=false,outgoingBottom=false,outgoingAttached=false;
 bool fullscreenGeometry=false;
 bool sceneFooter=false,outgoingFooter=false;
 D2D1_RECT_F navMarker{},oldNavMarker{};
 D2D1_RECT_F wallpaperPreviewBounds{};
 di::HoverReveal hoverRevealState;
 bool revealOnHover=false;
 bool centerPanels=false;
 bool relativeDrag=false,dragMoved=false;
 int activeRecordingMode=0;
 float dragValue=0,dragInitial=0,dragPressX=0;
 void readLayout(){
  BOOL sysMotion=TRUE;
  SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&sysMotion,0);
  layout=di::normalizeLayout(cfg.num(L"layout",0,0,4));
  navTop=cfg.num(L"navTop",1,0,1);
  navLabels=cfg.num(L"navLabels",0,0,1);
  showGreeting=cfg.num(L"showGreeting",0,0,1);
  closeOutside=cfg.num(L"closeOutside",1,0,1);
  animations=cfg.num(L"animations",sysMotion?1:0,0,1);
  motion=cfg.num(L"motion",100,25,200);
  autoHide=cfg.num(L"autoHide",1,0,1);
  centerPanels=cfg.num(L"centeredPanels",0,0,1);
  revealOnHover=cfg.num(L"revealOnHover",0,0,1);
 }
 void readAppearance(){
  radius=cfg.num(L"radius",26,8,38);
  opacity=cfg.num(L"opacity",96,35,100);
 }
 void readPlayback(){
  style=di::normalizeStyle(cfg.num(L"style",0,0,4));
  amp=cfg.num(L"amp",5,0,14);
  wavelength=cfg.num(L"wavelength",25,12,80);
  speed=cfg.num(L"speed",80,0,250);
  stroke=cfg.num(L"stroke",4,1,12);
  gifPath=cfg.get(L"musicGif");
 }
 void readLyrics(){
  lyricOpt=cfg.num(L"lyrics",1,0,1);
  media.lyrics(lyricOpt);
 }
 void readWallpaper(){
  wallMode=cfg.num(L"wallMode",4,0,5);
  wallRoot=cfg.get(L"wallRoot");
  lively=cfg.get(L"lively");
 }
 void readDay(){
  clockColor=(unsigned)cfg.num(L"clockColor",0xb11b21,0,0xffffff);
 }
 App(){if(cfg.num(L"visualizerStyle",1,0,4)==3)cfg.put(L"visualizerStyle",1);visualFade=0;media.filterMusic(cfg.num(L"musicOnly",0,0,1)!=0);username=cfg.get(L"username",user().c_str());greeting=cfg.get(L"greeting",L"Hello!");profile=cfg.get(L"profile");photo=cfg.get(L"photo");recordingExe=cfg.get(L"recordingExe");recordingDir=cfg.get(L"recordingDir");recordingFps=cfg.num(L"recordingFps",30,15,60);clipOpt=cfg.num(L"clipboard",0,0,1);focusMinutes=cfg.num(L"focusMinutes",25,1,180);timerMinutes=cfg.num(L"timerMinutes",10,1,180);weatherCity=cfg.get(L"weatherCity");if(!weatherCity.empty())weather.set(weatherCity);readLayout();readAppearance();readPlayback();readLyrics();readWallpaper();readDay();loadTasks();loadAlarms();refreshWall();refreshGlass();loadDashboard();}
 void refreshGlass(){
  wchar_t path[MAX_PATH]{};
  SystemParametersInfoW(SPI_GETDESKWALLPAPER,MAX_PATH,path,0);
  std::wstring next=path;
  if(next.empty()||next.size()==MAX_PATH-1||GetFileAttributesW(next.c_str())==INVALID_FILE_ATTRIBUTES){
   ComPtr<IDesktopWallpaper> desktop;
   if(SUCCEEDED(CoCreateInstance(CLSID_DesktopWallpaper,nullptr,CLSCTX_ALL,IID_PPV_ARGS(&desktop)))){
    PWSTR file=nullptr;
    HRESULT result=desktop->GetWallpaper(nullptr,&file);
    if(result==S_FALSE){
     CoTaskMemFree(file);file=nullptr;
     PWSTR monitorId=nullptr;
     if(SUCCEEDED(desktop->GetMonitorDevicePathAt(0,&monitorId))&&monitorId)
      result=desktop->GetWallpaper(monitorId,&file);
     CoTaskMemFree(monitorId);
    }
    if(SUCCEEDED(result)&&file)next=file;
    CoTaskMemFree(file);
   }
  }
  if(next!=glassPath){
   for(auto* canvas:{cv.get(),settingsCanvas.get(),notificationCanvas.get()})
    if(canvas)canvas->images.erase(glassPath);
   for(auto& widget:widgets)if(widget->c)widget->c->images.erase(glassPath);
   glassPath=std::move(next);
  }
 }
 std::filesystem::file_time_type currentWallpaperStamp()const{
  if(glassPath.empty())return {};
  std::error_code ec;
  return std::filesystem::last_write_time(glassPath,ec);
 }
 static bool windowsLightMode(){
  try{
   using namespace winrt::Windows::UI::ViewManagement;
   const auto foreground=UISettings{}.GetColorValue(UIColorType::Foreground);
   return 5*foreground.G+2*foreground.R+foreground.B<=8*128;
  }catch(const winrt::hresult_error&){
   DWORD value=1,size=sizeof(value);
   if(RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
      L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&value,&size)==ERROR_SUCCESS)return value!=0;
   return GetGValue(GetSysColor(COLOR_WINDOW))>127;
  }
 }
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
 bool activeFileClipboard=false;
 std::vector<ShelfEntry> shelfUndo;
 std::vector<std::wstring> clipboardUndo;
 std::optional<bool> editingTransferSearch;
 bool selectTransferSearch=false;
 struct FileRowHit{size_t index,revision;D2D1_RECT_F body,check;bool clipboard;};
 std::vector<FileRowHit> fileRows;
 struct FileSectionLayout{float top=0,listTop=0,bottom=0;size_t revision=0;};
 FileSectionLayout fileSections[2]{};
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
 bool brightWallpaper=false,systemLight=true;
 di::ColorMode colorMode=di::WallpaperMode;
 std::filesystem::file_time_type wallpaperStamp{};
 bool wallpaperReadFailed=false;
 std::optional<unsigned> wallpaperSeed,artworkSeed;
 std::vector<di::Snippet> snippets;
 di::Snippet snippetDraft,snippetUndo;
 size_t snippetUndoAt=0;
 bool snippetEditing=false,snippetUndoAvailable=false,snippetsLoaded=false;
 std::wstring snippetStatus;
 HWND snapGuides{};
 RECT snapArea{};
 std::vector<int> snapVertical,snapHorizontal;
 std::filesystem::path taskFile()const{
  return std::filesystem::path(cfg.path).parent_path()/L"tasks.txt";
 }
 void loadTasks(){
  std::ifstream in(taskFile(),std::ios::binary);
  if(!in){tasks=di::TaskList::deserialize(cfg.get(L"tasks"));return;}
  const std::string data((std::istreambuf_iterator<char>(in)),{});
  tasks=di::TaskList::deserialize(utf8(data));
 }
 void saveTasks(){
  const auto path=taskFile();
  auto temp=path;
  temp+=L".tmp";
  std::ofstream out(temp,std::ios::binary|std::ios::trunc);
  if(out){
   const auto data=utf8(tasks.serialize());
   out.write(data.data(),static_cast<std::streamsize>(data.size()));
   out.close();
   if(out&&MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return;
  }
  std::error_code error;
  std::filesystem::remove(temp,error);
  status=L"Could not save tasks to disk.";
  dirty=true;
 }
 void refreshWall(){if(cv)cv->images.clear();videoPosters.reset();lib=di::scan(wallRoot);if(!lib.contains(folder))folder=lib.empty()?L"":lib.begin()->first;folderStart=0;dirty=true;}
 void moveFolder(int delta){if(lib.empty())return;std::vector<std::wstring> f;for(auto& [k,v]:lib)f.push_back(k);int i=(int)(std::find(f.begin(),f.end(),folder)-f.begin());i=(i+delta+(int)f.size())%(int)f.size();folder=f[i];folderStart=std::min((size_t)i,f.size()>4?f.size()-4:0);carouselShift=0;dirty=true;}
 std::vector<int> navOrder=configuredFavorites();
 std::vector<int> contentNavigation()const{
  auto order=navOrder;std::erase(order,6);return order;
 }
 int relativeContentPanel(int current,int offset)const{return di::relativePanel(contentNavigation(),current,offset);}
 int defaultPage(){return media.get().playing?1:cfg.num(L"startToday",0,0,1)?9:0;}
 void endEdit(bool save,bool explicitSubmit=false){if(!commitEdit)return;auto f=std::move(commitEdit);bool secret=editKey==L"wifiPassword";auto v=editBuffer;if(secret&&!editBuffer.empty())SecureZeroMemory(editBuffer.data(),editBuffer.size()*sizeof(wchar_t));for(auto& ch:v)if(ch==L'\r'||ch==L'\n')ch=L' ';commitEdit={};editKey.clear();editBuffer.clear();editAll=false;if(save&&(!secret||explicitSubmit))f(v);if(secret&&!v.empty())SecureZeroMemory(v.data(),v.size()*sizeof(wchar_t));dirty=true;}
 void navigate(int i,bool mini=false){
  if(immersiveMusic())return;if(i==2)i=1;hoverPlayer=mini;
  if(draggingTransfer)return;
  pendingKeyboardPage.reset();
  cancelFileMarquee();cancelPendingTransfer();
  editingTransferSearch.reset();
  if(hwnd&&GetForegroundWindow()!=hwnd)desktopVisible();endEdit(true);closeRecorderMenu();
  const int requested=(i+pageCount)%pageCount;
  const int next=di::canonicalPanel(requested);
  if(next==6){openSettingsWindow();return;}
  // The legacy Clipboard route opens the shared Shelf with its file actions selected.
  if(next==12){
   activeFileClipboard=requested==11;
   if(requested==11)scroll=wantedScroll=0;
  }
  if(next==0){dashboardRoute(requested);powerConfirm=-1;powerStatus.clear();}
  pageResizing=expanded&&next!=page;
  oldNavMarker=navMarker;
  const auto panels=contentNavigation();
  const int panelCount=static_cast<int>(panels.size());
  footerDelta=static_cast<int>(std::find(panels.begin(),panels.end(),next)-std::find(panels.begin(),panels.end(),page));
  if(footerDelta>panelCount/2)footerDelta-=panelCount;
  if(footerDelta<-(panelCount/2))footerDelta+=panelCount;
  transitionDirection=footerDelta<0?-1:1;
  oldNavHits.clear();
  if(pageResizing&&sceneReady)oldNavHits.assign(hits.begin(),hits.begin()+std::min(navHitCount,hits.size()));
  quickOpen=false;focusIndex=-1;
  if(next==3&&page!=3)wallReturn=page;
  if(next==8&&page!=8){controlView=0;controlService.refreshSystem();controlService.scanWifi(false);controlService.scanBt();}
  if(next==14){powerConfirm=-1;powerStatus.clear();}
  navBank=static_cast<int>(std::find(panels.begin(),panels.end(),next)-panels.begin())/5;
  if(next==4&&page!=4)widgetEditing=false;
  manualHidden=false;
  transitionMenu=false;opening=!expanded;navOnly=false;profileEditing=false;carouselShift=0;
  if(!expanded||next!=page){sceneReady=false;pageMotion=animations?0.f:1.f;scroll=wantedScroll=maxScroll=0;wheelRemainder=0;wheelRoute=-1;}
  page=next;expanded=true;dirty=true;geometry();
  if(hwnd&&updateVisibility()){
   SetForegroundWindow(hwnd);
  }
 }
 void openDefault(){navigate(defaultPage());}
 void backWalls(){navigate(wallReturn==3?0:wallReturn);}
 void hideManual(){if(immersiveMusic())return;collapse();manualHidden=true;ShowWindow(hwnd,SW_HIDE);}
 void showNavigation(){endEdit(true);cancelPendingTransfer();cancelFileMarquee();editingTransferSearch.reset();quickOpen=false;focusIndex=-1;navOnly=true;expanded=false;geometry();dirty=true;SetForegroundWindow(hwnd);}
 void collapse(bool immediate=false){
  if(immersiveMusic())return;hoverPlayer=false;hoverSince=0;
  cancelFileMarquee();cancelPendingTransfer();
  editingTransferSearch.reset();
  paletteFullscreenOverride=false;palettePreviousWindow=nullptr;
  transitionMenu=false;closeRecorderMenu();pageResizing=false;sceneReady=false;endEdit(true);quickOpen=false;focusIndex=-1;pendingNav={};pendingKeyboardPage.reset();oldNavHits.clear();opening=false;expanded=false;navOnly=false;profileEditing=false;scroll=wantedScroll=maxScroll=0;wheelRemainder=0;wheelRoute=-1;
  if(immediate&&cv)cv->scene.Reset();
  geometry();
  if(immediate){outgoingScene.Reset();morphElapsed=1;curW=restW;curH=restH;}
  dirty=true;
 }

 mutable std::optional<unsigned> wallpaperSecondary;
 mutable std::array<unsigned,6> colorKey{~0u,0,0};
 mutable di::AppearancePalette cachedColors{};
 std::wstring colorKeyFor(int id)const{return L"colorized"+std::to_wstring(id);}
 bool colorized(int id)const{return cfg.num(colorKeyFor(id).c_str(),id==di::BrutalMaterial,0,1)!=0;}
 bool reduceTone()const{return cfg.num(L"reduceTone",0,0,1)!=0;}
 static constexpr const wchar_t* customKeys[]={L"customPanel",L"customCard",L"customAccent",L"customText"};
 static constexpr unsigned customDefaults[]={0x191c29,0x30354a,0x97cfff,0xf5f6ff};
 int customPart=0;
 unsigned customValue=0;
 unsigned customColor(int i)const{return cfg.num(customKeys[i],customDefaults[i],0,0xffffff);}
 di::AppearancePalette previewPalette(int id)const{
  if(colorMode==di::CustomMode){
   auto panel=customColor(0),cardColor=customColor(1),primary=customColor(2),foreground=customColor(3);
   auto hover=di::mixColor(cardColor,foreground,.09);
   auto secondary=di::tonalColor(primary^0xffffffu,light()?70:190,126);
   return {panel,cardColor,hover,foreground,di::mixColor(foreground,panel,.22),primary,
    di::contrastInk(primary),primary,secondary,false};
  }
  return di::appearancePalette(id,wallpaperSeed,light(),colorized(id),reduceTone(),wallpaperSecondary);
 }
 const di::AppearancePalette& colors()const{
  const auto key=std::array{unsigned(material),wallpaperSeed.value_or(~0u),unsigned(light()),unsigned(cfg.revision),wallpaperSecondary.value_or(~0u),unsigned(cfg.revision>>32)};
  if(key!=colorKey){
   cachedColors=previewPalette(material);
   colorKey=key;
  }
  return cachedColors;
 }
 bool light()const{return colorMode==di::CustomMode?di::contrastInk(customColor(0))==0:di::resolveLight(colorMode,systemLight,brightWallpaper);}
 float surfaceAlpha(){return static_cast<float>(di::appearanceSurfaceAlpha(material,opacity,expanded));}
 void repaintTheme(){
  di::Popup::background=colors().panel;di::Popup::foreground=colors().text;
  di::Popup::accent=colors().accent;di::Popup::ink=colors().ink;
  accent=colors().accent;buttonVisuals.clear();sceneReady=false;dirty=true;
  if(morphElapsed<1){outgoingScene.Reset();pageResizing=false;morphElapsed=1;curW=restW;curH=restH;}
  for(auto& widget:widgets)if(widget->c&&IsWindowVisible(widget->h))drawWidget(*widget);
  for(HWND window:{settingsWindow,notificationSide,calcWindow,noteWindow})
   if(window)InvalidateRect(window,nullptr,FALSE);
  if(noteEdit)InvalidateRect(noteEdit,nullptr,TRUE);
  if(noteSearch)InvalidateRect(noteSearch,nullptr,TRUE);
  if(calcEdit)InvalidateRect(calcEdit,nullptr,TRUE);
  if(calcInfo)InvalidateRect(calcInfo,nullptr,FALSE);
 }
 void refreshSystemMode(){
  if(colorMode!=di::SystemMode)return;
  const bool next=windowsLightMode();
  if(next!=systemLight){systemLight=next;repaintTheme();}
 }
 void selectColorMode(di::ColorMode mode){
  if(!cfg.put(L"colorMode",mode))return;
  colorMode=mode;
  if(mode==di::SystemMode)systemLight=windowsLightMode();
  if(mode==di::WallpaperMode)wallpaperChanged();
  else repaintTheme();
 }
 void selectMaterial(int value){
  const auto choice=di::materialForSaved(value);
  // Save the effective mode first so a legacy Light/Dark installation
  // keeps its choice when changing style for the first time.
  if(cfg.put(L"colorMode",colorMode)&&cfg.put(L"material",choice)){
   material=choice;repaintTheme();
  }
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
 int xOffset(int width)const{return fullscreenGeometry?0:di::centeredPixelOffset(monitor.right-monitor.left,curW,width);}
 int panelTop(int height)const{
  if(fullscreenGeometry)return 0;
  di::CaptureBounds work{0,0,monitor.right-monitor.left,monitor.bottom-monitor.top};
  return (targetCentered?di::centeredPanelBounds(work,1,height):di::anchoredBounds(work,1,height,targetGap,targetBottom)).top;
 }
 int hostTop()const{
  if(centerPanels||fullscreenGeometry)return 0;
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
  if(fullMusic){
   const auto bounds=musicMonitor();
   const int width=bounds.right-bounds.left,height=bounds.bottom-bounds.top;
   if(!fullscreenGeometry||width!=targetW||height!=targetH)sceneReady=false;
   fullscreenGeometry=true;startTop=0;morphElapsed=1;finishMorph=false;pageResizing=false;
   targetAttached=targetCentered=targetBottom=false;outgoingScene.Reset();
   startW=curW=restW=targetW=width;startH=curH=restH=targetH=height;
   return;
  }
  const bool leavingFullscreen=std::exchange(fullscreenGeometry,false);
  MONITORINFO m{sizeof m};if(!GetMonitorInfoW(MonitorFromWindow(hwnd,MONITOR_DEFAULTTOPRIMARY),&m))return;
  const bool workChanged=!EqualRect(&monitor,&m.rcWork);
  monitor=m.rcWork;
  const bool centered=expanded&&!navOnly&&centerPanels&&(!hoverPlayer||karaokeOpen),bottom=configuredBottom(),attach=attached();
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
    z.h=std::min(dashboardSystemStyle?std::max(319,262+drives*30):std::max(259,221+drives*24),std::max(1,ah-2*gap));}
  }
  if(expanded&&hoverPlayer&&!karaokeOpen){z.w=std::min(420,std::max(1,aw-2*gap));z.h=std::min(152,std::max(1,ah-2*gap));}
  if(!expanded&&!navOnly){
   auto now=clockNow();const int extra=2*di::badgeSideWidth(activities.idleBadges(now).size());
   const int available=std::max(1,aw-2*gap);
   const int custom=cfg.num(L"idleWidth",0,0,240);int base=std::max(66,custom?custom:72);
   auto kind=activities.idlePrimary(now);
   if(clockNow()<shellAlertUntil)base=300;
   else if(kind==di::Idle&&showGreeting)base=std::min(360,std::max(base,22+(int)(greeting.size()+username.size())*8));
   if(di::musicActivity(kind)&&now>=shellAlertUntil){base=di::compactMusicWidth;z.h=di::compactMusicHeight(z.h);}
   if(kind==di::Recording||kind==di::Charging)base=std::max(base,136);
   if(kind==di::Focus||kind==di::Countdown||kind==di::Stopwatch)base=std::max(base,96);
   idleMainW=(float)std::max(1,std::min(base,std::max(1,available-extra)));z.w=std::min(available,(int)idleMainW+extra);
  }
  const auto pixels=[&](int n){return std::max(1,(int)std::lround(n*dpi));};
  const int nw=pixels(z.w),nh=pixels(z.h),ng=static_cast<int>(std::lround(gap*dpi));
  if(restW==0||leavingFullscreen||workChanged||nw!=targetW||nh!=targetH||ng!=targetGap||centered!=targetCentered||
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
   if(animations&&!leavingFullscreen&&!workChanged&&cv&&cv->scene&&!drag&&curW){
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
  return di::anchoredBounds({monitor.left,monitor.top,monitor.right,monitor.bottom},width,height,gap,configuredBottom());
 }
 void position(){
  const auto bounds=fullMusic?musicMonitor():
   di::centeredPanelBounds({monitor.left,monitor.top,monitor.right,monitor.bottom},curW,curH);
  const int x=bounds.left,y=fullscreenGeometry?bounds.top:monitor.top+hostTop();
  RECT old{};GetWindowRect(hwnd,&old);
  if(old.left!=x||old.top!=y||old.right!=x+curW||old.bottom!=y+curH)
   SetWindowPos(hwnd,HWND_TOPMOST,x,y,curW,curH,SWP_NOACTIVATE|SWP_NOOWNERZORDER);
 }
 // Outside the settled shape, other processes must receive clicks and OLE drops.
 // Open up the region only while animating; repeat draws do not recreate it.
 RECT appliedInputBounds{};bool hasInputBounds=false;
 void syncInputBounds(bool settled){
  const bool limit=centerPanels&&settled&&!fullscreenGeometry;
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
 bool panelOnlyArmed=true;
 double shellAlertUntil=0.;
 std::wstring shellAlert;
 bool panelOnly() {return cfg.num(L"panelOnly",0,0,1)!=0;}
 bool updateVisibility(){
   bool blocked=hidden||manualHidden||hideForFileTransfer;
  bool keepOpen=expanded||navOnly||dialogOpen||selection.window||recorder.running()||static_cast<bool>(drag);
  if(panelOnly()&&!expanded&&!navOnly&&!blocked){
   POINT cursor{};GetCursorPos(&cursor);
   const bool overEdge=di::insideBounds(anchored(int(218*scale()),std::max(4,int(9*scale())),0),cursor.x,cursor.y);
   if(!overEdge)panelOnlyArmed=true;
   else if(panelOnlyArmed&&!dialogOpen&&(!settingsWindow||GetForegroundWindow()!=settingsWindow)){
    panelOnlyArmed=false;navigate(0);return true;
   }
   if(clockNow()>=shellAlertUntil){if(IsWindowVisible(hwnd))ShowWindow(hwnd,SW_HIDE);return false;}
  }
  bool over=false;
  if(revealOnHover&&!blocked&&!keepOpen){
   POINT pointer{};
   over=GetCursorPos(&pointer)&&di::insideBounds(anchored(targetW,targetH,targetGap),pointer.x,pointer.y);
  }
  bool show=hoverRevealState.update(revealOnHover,keepOpen,blocked,over,clockNow());
  if(!blocked&&clockNow()<shellAlertUntil)show=true;
  if(show!=(IsWindowVisible(hwnd)!=FALSE)){
   if(show){
    // Present the current scene before exposing the window after a hidden layout change.
    if(cv){sceneReady=false;draw();dirty=false;}
    ShowWindow(hwnd,SW_SHOWNOACTIVATE);
   }else{
    pointerInside=false;lastHover=-2;
    ShowWindow(hwnd,SW_HIDE);
   }
   dirty=true;
  }
  return show;
 }

 struct ButtonVisual {float radius=0;Color color{};double at=0;float velocity=0;bool active=false;};
 std::map<std::tuple<HWND,int,int,int,int,int>,ButtonVisual> buttonVisuals;
 bool buttonMotionPending=false;
 // Shared independent Caelestia-style control surface: primary/tonal roles and expressive pressed geometry.
 #include "surfaces.inl"
 void buttonSurface(Canvas& c,D2D1_RECT_F r,bool active=false,bool session=false){
  const bool over=hover(r),pressed=over&&GetKeyState(VK_LBUTTON)<0;
  const float half=std::max(0.f,std::min(r.right-r.left,r.bottom-r.top)/2);
  const float rad=std::min(half,pressed?7.f:session?(over?half:18.f):active?half:over?half:14.f);
  Color target=active?ac():over?hoverCard():card();
  if(pressed&&!active){const Color overlay=ac();target.r=std::lerp(target.r,overlay.r,.08f);target.g=std::lerp(target.g,overlay.g,.08f);target.b=std::lerp(target.b,overlay.b,.08f);}
  if(!animations||musicPrefs.reducedMotion||morphElapsed<1){styledSurface(c,r,target,rad,pressed);return;}
  const auto key=std::make_tuple(c.hwnd,page,int(std::round(r.left)),int(std::round(r.top)),int(std::round(r.right-r.left)),int(std::round(r.bottom-r.top)));
  const double now=clockNow();
  if(buttonVisuals.size()>1024)std::erase_if(buttonVisuals,[now](const auto& entry){return now-entry.second.at>1.;});
  auto& v=buttonVisuals.try_emplace(key,ButtonVisual{.radius=rad,.color=target,.at=now,.active=active}).first->second;
  if(active||v.active!=active){v.active=active;v.color=target;}
  const float dt=static_cast<float>(std::clamp(now-v.at,0.,.2));v.at=now;
  const float q=1.f-std::exp(-dt*24.f);
  constexpr float decay=19.f,frequency=20.f;
  const float displacement=v.radius-rad,oscillation=(v.velocity+decay*displacement)/frequency;
  const float cosine=std::cos(frequency*dt),sine=std::sin(frequency*dt),envelope=std::exp(-decay*dt);
  const float offset=displacement*cosine+oscillation*sine;
  v.radius=rad+envelope*offset;
  v.velocity=envelope*(frequency*(oscillation*cosine-displacement*sine)-decay*offset);
  v.color.r=std::lerp(v.color.r,target.r,q);v.color.g=std::lerp(v.color.g,target.g,q);v.color.b=std::lerp(v.color.b,target.b,q);v.color.a=std::lerp(v.color.a,target.a,q);
  const bool moving=std::abs(v.radius-rad)>.12f||std::abs(v.velocity)>1.f||
   std::abs(v.color.r-target.r)+std::abs(v.color.g-target.g)+std::abs(v.color.b-target.b)+std::abs(v.color.a-target.a)>.005f;
  if(!moving){v.radius=rad;v.color=target;v.velocity=0;}buttonMotionPending|=moving;
  styledSurface(c,r,v.color,std::clamp(v.radius,0.f,half),pressed);
 }
 void button(Canvas&c,float x,float y,float w,float h,const std::wstring& s,std::function<void()> fn,bool active=false){if(w<=0||h<=0)return;auto r=rect(x,y,w,h);buttonSurface(c,r,active);c.text(s,rect(x+4,y,w-8,h),13,active?buttonInk():text(),active,true);hits.push_back({r,std::move(fn)});}
 void svgButton(Canvas& c,D2D1_RECT_F bounds,UiGlyph glyph,const wchar_t* hint,std::function<void()> action,bool active=false){
  if(bounds.right<=bounds.left||bounds.bottom<=bounds.top)return;
  const bool enabled=static_cast<bool>(action);
  if(enabled)buttonSurface(c,bounds,active);else c.fill(bounds,card(),10.f);
  c.svgIcon(glyph,bounds,enabled?(active?buttonInk():ac()):rgb(di::mixColor(colors().muted,colors().card,.52)),
   std::clamp((bounds.bottom-bounds.top)*.58f,13.f,22.f));
  hits.push_back({bounds,enabled?std::move(action):std::function<void()>{[]{}},{},false,false,hint});
 }
 void drawActionHint(Canvas& c,float x,float y,float w,float h){
  if(drag||pendingTransfer||dialogOpen)return;
  const int hoverTarget=hoverId();
  const int index=hoverTarget>=0&&hoverTarget<static_cast<int>(hits.size())?hoverTarget:focusIndex;
  if(index<0||index>=static_cast<int>(hits.size()))return;
  const auto& hit=hits[index];
  if(hit.hint.empty()||!validFocusRect(hit.r))return;
  const float width=std::min(w-16.f,20.f+7.f*static_cast<float>(hit.hint.size()));
  const float left=std::clamp((hit.r.left+hit.r.right-width)/2,8.f,w-8.f-width);
  const float top=hit.r.top>37?hit.r.top-31:std::min(h-30.f,hit.r.bottom+5);
  const auto bounds=rect(x+left,y+top,width,25);
  c.fill(bounds,rgb(colors().panel),7);c.outline(bounds,ac(),7,1);
  c.text(hit.hint,rect(bounds.left+5,bounds.top,width-10,25),11,text(),false,true);
 }
 void title(Canvas&c,float x,float y,float w,const std::wstring& t,const std::wstring& sub=L""){c.text(t,rect(x,y,w,33),25,text(),true);if(!sub.empty())c.text(sub,rect(x,y+34,w,23),12,muted());}
 void row(Canvas&c,float x,float y,float w,const std::wstring& k,const std::wstring& v){c.fill(rect(x,y,w,32),card(),8);c.text(k,rect(x+12,y,w*.34f-12,32),12,muted());c.text(v,rect(x+w*.34f,y,w*.66f-12,32),13,text());}
 void setting(Canvas&c,float x,float&y,float w,const std::wstring& k,const std::wstring& v,std::function<void()> f){auto r=rect(x,y,w,40);buttonSurface(c,r);c.text(k,rect(x+12,y,w*.52f-12,40),13,text());c.text(v,rect(x+w*.52f,y,w*.48f-27,40),12,muted());c.text(L"›",rect(x+w-25,y,20,40),18,muted(),false,true);hits.push_back({r,std::move(f)});y+=46;}
 
 void icon(Canvas& c,int id,D2D1_RECT_F r,Color col){float x=(r.left+r.right)/2,y=(r.top+r.bottom)/2;auto l=[&](float a,float b,float u,float v){c.line(x+a,y+b,x+u,y+v,col,1.8f);};auto box=[&](float a,float b,float w,float h){c.outline(rect(x+a,y+b,w,h),col,2,1.6f);};switch(id){case 0:c.outline(rect(x-4,y-9,8,8),col,4,1.7f);c.outline(rect(x-8,y+1,16,8),col,4,1.7f);break;case 1:l(-2,-7,-2,6);l(-2,-7,6,-9);l(6,-9,6,2);c.dot(x-5,y+6,3,col);c.dot(x+3,y+2,3,col);break;case 2:for(int i=-6;i<=6;i+=6)l(-8,static_cast<float>(i),i==0?3.f:8.f,static_cast<float>(i));break;case 3:box(-9,-7,18,14);c.dot(x+4,y-3,2,col);l(-8,5,-2,-1);l(-2,-1,3,5);break;case 4:for(int i=0;i<4;i++)box(static_cast<float>(-8+(i%2)*9),static_cast<float>(-8+(i/2)*9),7,7);break;case 5:l(-8,-5,8,-5);l(-8,5,8,5);c.dot(x-3,y-5,3,col);c.dot(x+4,y+5,3,col);break;case 6:c.outline(rect(x-7,y-7,14,14),col,7,2);for(int i=0;i<8;i++){float a=i*3.14159f/4;l(7*cos(a),7*sin(a),10*cos(a),10*sin(a));}break;case 7:{D2D1_MATRIX_3X2_F old;c.d->GetTransform(&old);c.d->SetTransform(D2D1::Matrix3x2F::Rotation(45,{x,y})*old);c.outline(rect(x-8,y-8,16,16),col,4,1.3f);c.fill(rect(x-2.3f,y-5.6f,4.6f,8.5f),col,1.8f);l(-2,3,0,6);l(0,6,2,3);c.d->SetTransform(old);break;}case 8:l(-6,-7,-6,7);l(6,-7,-3,0);l(-3,0,6,7);break;case 9:l(-4,-7,-4,7);l(-4,-7,7,0);l(7,0,-4,7);break;case 10:l(-5,-7,-5,7);l(5,-7,5,7);break;case 11:l(6,-7,6,7);l(-6,-7,3,0);l(3,0,-6,7);break;case 12:l(-6,-6,6,6);l(6,-6,-6,6);break;case 13:c.dot(x,y,6,col);break;case 14:box(-6,-6,12,12);break;case 15:l(-8,0,7,0);l(1,-6,7,0);l(7,0,1,6);break;case 16:c.outline(rect(x-8,y-8,16,16),col,8,1.7f);l(0,-5,0,0);l(0,0,4,2);break;case 18:l(7,0,-7,0);l(-7,0,-1,-6);l(-7,0,-1,6);break;case 19:box(-8,-7,16,15);l(-8,-2,8,-2);l(-4,-9,-4,-5);l(4,-9,4,-5);break;case 20:l(-8,7,-8,-1);l(-2,7,-2,-6);l(4,7,4,-3);l(9,7,9,-9);break;case 21:box(-7,-6,14,15);box(-3,-9,6,4);l(-4,0,4,0);l(-4,4,3,4);break;case 22:box(-9,-5,18,12);l(-9,-5,-9,-8);l(-9,-8,-2,-8);l(-2,-8,0,-5);break;case 24:for(int i=0;i<3;i++){float a=static_cast<float>(8-i*3), yy=static_cast<float>(-6+i*3);l(-a,yy,0,yy-2);l(0,yy-2,a,yy);}c.dot(x,y+6,1.8f,col);break;case 25:l(0,-9,0,9);l(0,-9,6,-4);l(6,-4,-6,5);l(-6,-5,6,4);l(6,4,0,9);break;case 26:l(-7,4,-7,-4);l(-7,-4,-3,-4);l(-3,-4,2,-8);l(2,-8,2,8);l(2,8,-3,4);l(-3,4,-7,4);l(5,-4,8,0);l(8,0,5,4);break;case 27:box(-3,-8,6,11);l(-7,0,-7,4);l(-7,4,0,7);l(0,7,7,4);l(7,4,7,0);l(0,7,0,10);break;case 29:l(-8,-3,-8,-8);l(-8,-8,-3,-8);l(3,-8,8,-8);l(8,-8,8,-3);l(-8,3,-8,8);l(-8,8,-3,8);l(3,8,8,8);l(8,8,8,3);break;
 case 30:l(-7,7,4,-4);l(-6,3,1,-4);l(-3,7,4,0);l(-1,-6,6,1);l(2,-4,7,-9);l(7,-9,9,-7);l(9,-7,5,-2);break;
 case 31:box(-9,-6,18,12);l(-7,0,-3,0);l(-5,-2,-5,2);c.dot(x+4,y+1,1.2f,col);c.dot(x+6,y-2,1.2f,col);break;
 case 32:l(1,-9,-6,1);l(-6,1,0,1);l(0,1,-1,9);l(-1,9,7,-2);l(7,-2,1,-2);l(1,-2,1,-9);break;
 case 33:box(-8,-7,16,12);l(-4,5,-4,9);l(-4,9,1,5);l(-4,-3,4,-3);l(-4,1,1,1);break;
 case 35:c.outline(rect(x-8,y-3,12,10),col,3,1.6f);c.outline(rect(x+4,y-2,5,6),col,2,1.6f);l(-9,9,7,9);l(-5,-6,-5,-9);l(0,-6,0,-9);break;
 case 36:c.outline(rect(x-7,y-8,14,16),col,3,1.6f);l(-3,-3,3,-3);l(-3,1,3,1);l(-3,5,0,5);break;
 case 34:c.outline(rect(x-8,y-8,16,16),col,8,1.6f);c.dot(x,y,4,col);break;
 case 28:c.outline(rect(x-6,y-6,12,12),col,6,1.6f);l(0,-8,0,-5);l(0,5,0,8);l(-8,0,-5,0);l(5,0,8,0);break;case 23:c.outline(rect(x-8,y-7,16,16),col,8,1.7f);l(0,-10,0,0);break;default:c.dot(x,y,3,col);}}
 void iconButton(Canvas&c,float x,float y,float w,float h,int id,std::function<void()> f,bool active=false,const std::wstring& label=L""){auto r=rect(x,y,w,h);auto col=active?buttonInk():ac();buttonSurface(c,r,active);icon(c,id,label.empty()?r:rect(x+5,y,29,h),col);if(!label.empty())c.text(label,rect(x+33,y,w-38,h),12,active?buttonInk():text());hits.push_back({r,std::move(f)});}
 void section(Canvas& c,float x,float& y,float w,const std::wstring& t){c.text(upper(t),rect(x+2,y,w-4,23),11,ac(),true);y+=26;}
 void slider(Canvas& c,float x,float& y,float w,const std::wstring& label,int val,int lo,int hi,std::function<void(int)> f){c.text(label,rect(x+2,y,w-64,22),13,text());c.text(std::to_wstring(val),rect(x+w-60,y,58,22),12,ac(),true,true);auto r=rect(x+6,y+26,w-12,18);float q=(float)di::clamp((val-lo)/double(hi-lo),0,1);auto color=rgb(colors().control(label));
  c.outline(rect(r.left,r.top+5,r.right-r.left,8),muted(),4,1.2f);
  if(q>0)c.fill(rect(r.left,r.top+5,(r.right-r.left)*q,8),color,4);
  c.dot(r.left+(r.right-r.left)*q,r.top+9,7,color);sliders.push_back({r,[=](float v){f(di::sliderValue(v,lo,hi));},[=](int n)mutable{val=di::wheelValue(val,lo,hi,n);f(val);}});y+=49;}
 void cfgSlider(Canvas& c,float x,float&y,float w,const wchar_t* key,const std::wstring& label,int def,int lo,int hi,bool resize=false){
  slider(c,x,y,w,label,cfg.num(key,def,lo,hi),lo,hi,[this,key=std::wstring(key),resize](int v){
   cfg.put(key.c_str(),v);if(resize)geometry();dirty=true;
  });
 }
 void refSlider(Canvas& c,float x,float&y,float w,const wchar_t* key,const std::wstring&label,int&val,int lo,int hi,bool resize=false){auto ptr=&val;slider(c,x,y,w,label,val,lo,hi,[this,key,ptr,resize](int v){*ptr=v;cfg.put(key,v);if(resize)geometry();dirty=true;});}
 void toggle(Canvas& c,float x,float& y,float w,const std::wstring& label,bool on,std::function<void()> f){auto r=rect(x,y,w,36);c.text(label,rect(x+2,y,w-55,36),13,text());auto track=rect(x+w-44,y+8,40,21);auto color=colors().control(label);
  c.fill(track,on?rgb(color):card(),11);if(!on)c.outline(track,muted(),11,1.5f);
  c.dot(x+w-(on?15:33),y+18.5f,8,on?rgb(di::contrastInk(color)):muted());hits.push_back({r,std::move(f)});y+=40;}
 void field(Canvas&c,float x,float& y,float w,const std::wstring& key,const std::wstring&label,const std::wstring&val,std::function<void(std::wstring)> save){c.text(label+(commitEdit&&editKey==key?L"  ·  Enter to save / Esc to cancel":L""),rect(x+2,y,w,21),12,muted());y+=23;auto r=rect(x,y,w,35);bool active=commitEdit&&editKey==key;c.fill(r,card(),10);if(active)c.outline(r,ac(),10,1.5f);c.text(active?(key==L"wifiPassword"?std::wstring(editBuffer.size(),L'•'):editBuffer)+L" │":val.empty()?L"Click to enter":val,rect(x+10,y,w-20,35),14,active?ac():text());hits.push_back({r,[this,key,val,save]{endEdit(true);editKey=key;editBuffer=val;editAll=true;commitEdit=save;SetFocus(hwnd);}});y+=43;}
 void strField(Canvas&c,float x,float&y,float w,const wchar_t* key,const std::wstring&label,std::wstring&value,std::function<void()> changed={}){auto ptr=&value;field(c,x,y,w,key,label,value,[this,key,ptr,changed](std::wstring v){*ptr=v;cfg.put(key,v);if(changed)changed();});}
 void colorPicker(Canvas& c,float x,float&y,float w,const wchar_t* key,unsigned& value){auto ptr=&value;wchar_t hex[16];swprintf(hex,16,L"#%06X",value);c.fill(rect(x,y,34,24),rgb(value),8);c.text(hex,rect(x+44,y,w-44,24),13,text(),true,false,L"Consolas");y+=32;const unsigned sw[]={0xB9E5CC,0xB4C8FF,0xE9B5D4,0xE5CB95,0xB11B21,0xFFFFFF};float cw=w/6;for(int i=0;i<6;i++){auto r=rect(x+i*cw,y,cw-5,25);c.fill(r,rgb(sw[i]),12);if(value==sw[i])c.outline(r,text(),12,2);hits.push_back({r,[this,key,ptr,v=sw[i]]{*ptr=v;if(cfg.put(key,(int)v)&&ptr==&customValue)repaintTheme();}});}y+=31;for(int ch=0;ch<3;ch++){int shift=16-8*ch;slider(c,x,y,w,ch==0?L"Red":ch==1?L"Green":L"Blue",(value>>shift)&255,0,255,[this,key,ptr,shift](int v){*ptr=(*ptr&~(255u<<shift))|((unsigned)v<<shift);if(cfg.put(key,(int)*ptr)&&ptr==&customValue)repaintTheme();});}}
 std::wstring choose(bool folder=false){
  const HWND owner=settingsWindow&&GetForegroundWindow()==settingsWindow?settingsWindow:hwnd;
  dialogOpen=true;auto p=pick(owner,folder);dialogOpen=false;SetForegroundWindow(owner);return p;
 }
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
   if(report)di::notice(hwnd,L"This image could not be opened. Your previous selection was kept.",L"DIsland",MB_OK|MB_ICONWARNING);
   return false;
  }
  auto saved=di::importPersonalAsset(path,folder,kind);
  if(!saved||!cfg.put(key,saved->wstring())){
   if(saved&&*saved!=path){std::error_code e;std::filesystem::remove(*saved,e);}
   if(report)di::notice(hwnd,L"The image could not be saved. Your previous selection was kept.",L"DIsland",MB_OK|MB_ICONWARNING);
   return false;
  }
  if(kind==di::PersonalAsset::MusicGif)gif.reset();
  selection=saved->wstring();dirty=true;return true;
 }
 void file(const wchar_t* k,std::wstring& s){
  auto p=choose();if(p.empty())return;
  if(!wcscmp(k,L"profile"))importAsset(k,s,p,di::PersonalAsset::Profile,true);
  else if(!wcscmp(k,L"musicGif"))importAsset(k,s,p,di::PersonalAsset::MusicGif,true);
  else if(cfg.put(k,p)){
   s=p;dirty=true;
   if(!wcscmp(k,L"lively")){volumeReadAfter=0;volumeMessage.clear();syncWallpaperVolume();}
  }
 }
 void root(){auto p=choose(true);if(!p.empty()){wallRoot=p;cfg.put(L"wallRoot",p);refreshWall();}}

 std::wstring selected(){if(!lib.contains(folder)||lib[folder].empty())return {};auto&v=lib[folder];auto&i=indices[folder];i%=v.size();return v[i].wstring();}
 void step(int d){if(!lib.contains(folder))return;auto n=lib[folder].size();if(n){indices[folder]=(indices[folder]+(d>0?1:n-1))%n;if(n>1)carouselShift=animations?(d>0?1.f:-1.f):0.f;}dirty=true;}
#include "optional_components.inl"
#include "lively_player.inl"
 void randomWall(){
  if(!lib.contains(folder))return;
  auto& files=lib[folder];auto& index=indices[folder];
  size_t choice=index,seen=0;
  for(size_t i=0;i<files.size();++i)
   if(i!=index&&di::image(files[i])&&std::uniform_int_distribution<size_t>(1,++seen)(wallRandom)==1)choice=i;
  if(choice>=files.size()||!di::image(files[choice])){status=L"No static wallpapers in this folder";dirty=true;return;}
  index=choice;apply();
 }
 void scheduleWallpaper(){
  KillTimer(hwnd,117);
  int minutes=cfg.num(L"wallMinutes",0,0,1440);
  if(minutes&&!SetTimer(hwnd,117,minutes*60000,nullptr))status=L"Wallpaper timer unavailable";
 }

 std::optional<unsigned> samplePalette(const std::wstring& p,di::WallpaperTone* tone=nullptr){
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
   if(bytes[i+3]<200)continue;
   if(tone){tone->add(r,g,b);continue;}
   if(hi<25)continue;
   const unsigned weight=12+(hi-lo)*2;auto& q=bins[(r/32)*64+(g/32)*8+b/32];
   q.weight+=weight;q.r+=r*weight;q.g+=g*weight;q.b+=b*weight;
  }
  if(tone)return tone->seed();
  const auto q=*std::max_element(bins.begin(),bins.end(),[](auto a,auto b){return a.weight<b.weight;});
  if(!q.weight)return {};
  return ((q.r/q.weight)<<16)|((q.g/q.weight)<<8)|(q.b/q.weight);
 }
 void wallpaperChanged(const std::wstring& applied={}){
  refreshGlass();
  wallpaperStamp=currentWallpaperStamp();
  for(auto* canvas:{cv.get(),settingsCanvas.get(),notificationCanvas.get()})
   if(canvas&&!glassPath.empty()){canvas->images.erase(glassPath);canvas->invalidateGlass();}
  for(auto& widget:widgets)if(widget->c){widget->c->images.erase(glassPath);widget->c->invalidateGlass();}
  di::WallpaperTone tone;
  wallpaperSeed=samplePalette(applied.empty()?glassPath:applied,&tone);
  if(!tone.count&&!applied.empty()&&glassPath!=applied)wallpaperSeed=samplePalette(glassPath,&tone);
  wallpaperReadFailed=!tone.count&&!glassPath.empty();
  if(!tone.count){
   const COLORREF desk=GetSysColor(COLOR_DESKTOP);
   tone.add(GetRValue(desk),GetGValue(desk),GetBValue(desk));
   wallpaperSeed=tone.seed();
  }
  wallpaperSecondary=tone.secondary();brightWallpaper=tone.light();repaintTheme();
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
  wallpaperVolume.muted=cfg.num(L"livelyMuted",0,0,1)!=0;
  wallpaperVolume.audible=cfg.num(L"livelyRestoreVolume",50,1,100);
  const int savedMaterial=cfg.num(L"material",di::DefaultMaterial,-1,8);
  material=di::materialForSaved(savedMaterial);
  colorMode=di::colorModeForSaved(cfg.num(L"colorMode",-1,-1,4),savedMaterial);
  systemLight=windowsLightMode();
  wallpaperChanged();
  clipHistory.setEnabled(clipOpt);clipHistory.setRichEnabled(cfg.num(L"clipboardRich",0,0,1)!=0);
  signInFolder=di::startupFolder();signInExecutable=di::executablePath();
  signIn=di::startupState(signInFolder,signInExecutable);
  importAsset(L"profile",profile,profile,di::PersonalAsset::Profile,false);
  {std::error_code ec;if(!std::filesystem::is_directory(gifPath,ec))importAsset(L"musicGif",gifPath,gifPath,di::PersonalAsset::MusicGif,false);}
  loadSnippets();
 }
 void palette(const std::wstring& artwork){artworkSeed=samplePalette(artwork);dirty=true;}

 std::wstring os(){auto b=reg(HKEY_LOCAL_MACHINE,L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",L"CurrentBuildNumber");return (b!=L"Unknown"&&b.size()==5&&b>=L"22000"?L"Windows 11":L"Windows 10")+std::wstring(L" · build ")+b;}
 std::wstring cpu(){return reg(HKEY_LOCAL_MACHINE,L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",L"ProcessorNameString");}
 std::wstring ram(){MEMORYSTATUSEX m{sizeof m};GlobalMemoryStatusEx(&m);return di::bytes(m.ullTotalPhys)+L" · "+std::to_wstring(m.dwMemoryLoad)+L"% used";}
 std::wstring battery(){SYSTEM_POWER_STATUS s{};if(!GetSystemPowerStatus(&s)||s.BatteryLifePercent==255)return L"AC / unavailable";return std::to_wstring(s.BatteryLifePercent)+L"%"+(s.ACLineStatus==1?L" · plugged in":L"");}
 std::wstring focus(){return mm(std::max(0.,configuredDuration(0)-focusClock.elapsed(clockNow())));}

 void toggleFocus(){focusClock.toggle(clockNow(),configuredDuration(0));dirty=true;}
 double clockNow(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
 void timerPanel(Canvas&c,float x,float&y,float w){const wchar_t* modes[]={L"Focus",L"Countdown",L"Stopwatch"};for(int i=0;i<3;i++)button(c,x+i*w/3,y,w/3-4,34,modes[i],[this,i]{timerMode=i;},timerMode==i);y+=48;auto* t=timerMode==0?&focusClock:timerMode==1?&timerClock:&stopwatchClock;double duration=timerMode==0?configuredDuration(0):timerMode==1?configuredDuration(1):0.;double now=clockNow(),elapsed=t->elapsed(now),remaining=duration?std::max(0.,duration-elapsed):elapsed;float r=52,mid=x+w/2,cy=y+61;c.outline(rect(mid-r,cy-r,r*2,r*2),rgb(accent,.16f),r,5);double q=duration?remaining/duration:std::fmod(elapsed,60.)/60.;for(int i=0;i<100*q;i++){float a=(float)(i*6.2831853/100-1.5707963);c.dot(mid+r*std::cos(a),cy+r*std::sin(a),2.5f,ac());}timerDigits(c,rect(mid-r-20,cy-17,2*r+40,34),timerMode,remaining,true,ac());y+=126;button(c,x,y,w/2-4,36,t->running?L"Pause":elapsed>0?L"Resume":L"Start",[this,t,duration]{t->toggle(clockNow(),duration);},true);button(c,x+w/2,y,w/2,36,L"Reset",[this,t]{t->reset();if(t==&stopwatchClock)laps.clear();});y+=44;if(timerMode==0)slider(c,x,y,w,L"Focus minutes",(configuredDuration(0)+59)/60,1,180,[this](int v){focusMinutes=v;cfg.put(L"focusMinutes",v);setTimerDuration(0,60*v);});else if(timerMode==1)slider(c,x,y,w,L"Countdown minutes",(configuredDuration(1)+59)/60,1,180,[this](int v){timerMinutes=v;cfg.put(L"timerMinutes",v);setTimerDuration(1,60*v);});else{button(c,x,y,w,30,L"Lap",[this]{if(stopwatchClock.running&&laps.size()<100)laps.push_back(stopwatchClock.elapsed(clockNow()));});y+=38;for(size_t i=laps.size();i>0;i--){row(c,x,y,w,L"Lap "+std::to_wstring(i),mm(laps[i-1]));y+=36;}}}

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
#include "fullscreen_music.inl"
#include "compact_music.inl"
 std::wstring playerFeedback;
 double feedbackUntil=0;
 void musicTransport(Canvas& c,float x,float bottom,float w,const MediaState& m){
  const float top=bottom-92;
  const float timeWidth=42.f,travel=std::max(1.f,std::min(444.f,w-2*timeWidth-16));
  const float start=x+(w-travel)/2;
  c.text(mm(m.now()),rect(start-timeWidth-7,top+6,timeWidth,28),11,muted(),false,true);
  c.text(mm(m.duration),rect(start+travel+7,top+6,timeWidth,28),11,muted(),false,true);
  seekBounds={};
  if(travel>=24.f)bar(c,start,top+20,travel,
   pendingSeek>=0?pendingSeek:m.duration?m.now()/m.duration:0,true,m);

  const float gap=8,side=std::min(40.f,w*.13f),skip=std::min(40.f,w*.13f),play=std::min(60.f,w*.19f);
  const float y=bottom-47,base=x+(w-2*side-2*skip-play-4*gap)/2;
  std::function<void()> shuffle,repeat;
  if(m.shuffleSupported||!m.source.empty())shuffle=[this,on=m.shuffle]{media.command(4,on?0:1);};
  if(m.repeatSupported||!m.source.empty())repeat=[this,current=m.repeatMode]{media.command(5,(current+1)%3);};
  const auto shuffleLabel=!shuffle?L"No active player":!m.shuffleSupported?L"Try shuffle in player":m.shuffle?L"Shuffle on":L"Shuffle off";
  svgButton(c,rect(base,y+2,side,38),UiGlyph::Shuffle,shuffleLabel,std::move(shuffle),m.shuffle);
  float left=base+side+gap;
  iconButton(c,left,y+2,skip,38,8,[this]{media.command(1);});
  left+=skip+gap;
  iconButton(c,left,y,play,42,m.playing?10:9,[this]{media.command(0);},true);
  left+=play+gap;
  iconButton(c,left,y+2,skip,38,11,[this]{media.command(2);});
  const auto repeatLabel=!repeat?L"No active player":!m.repeatSupported?L"Try repeat in player":m.repeatMode==1?L"Repeat one":m.repeatMode==2?L"Repeat all":L"Repeat off";
  svgButton(c,rect(left+skip+gap,y+2,side,38),m.repeatMode==1?UiGlyph::RepeatOne:UiGlyph::Repeat,
   repeatLabel,std::move(repeat),m.repeatMode!=0);
  if(clockNow()<feedbackUntil){
   auto msg=rect(x,top-25,w,26);c.fill(msg,rgb(colors().panel),8);
   c.text(playerFeedback,msg,12,text(),true,true);
  }
 }
 void musicPage(Canvas& c,float x,float y,float w,float bottom){
  const auto m=media.get();const auto current=m.title+L"\n"+m.artist;
  if(current!=artKey){
   artKey=current;
   std::erase_if(c.images,[](const auto& image){return image.first.find(L"\\art-")!=std::wstring::npos;});
  }
  if(localTrack!=current){manualLyrics=false;localLyrics.clear();}
  const auto& lines=manualLyrics?localLyrics:m.lines();
  const auto gifFile=gifSource();
  const bool visualizer=cfg.num(L"visualizer",1,0,1)!=0;
  const auto layout=di::mediaLayout(w,!gifFile.empty(),visualizer);
  const float bodyBottom=bottom-99;
  const float available=std::max(1.f,bodyBottom-y);
  c.d->PushAxisAlignedClip(rect(x,y,w,available),D2D1_ANTIALIAS_MODE_ALIASED);
  const size_t first=hits.size();
  const float pad=visualizer?22.f:0.f;
  const float display=std::max(24.f,available-(layout.wide?12.f:68.f)-2*pad);
  const float art=std::min(layout.art,display);
  const float artX=layout.wide?x+(layout.section-art)/2:x+pad;
  const float artY=layout.wide?y+(available-art)/2:y+pad;
  const float titleX=layout.wide?x+layout.section+16:x+art+13+2*pad;
  const float titleW=std::max(20.f,x+w-titleX-(layout.gif>0?layout.gif+10:0));
  const float heading=layout.wide?10.f:1.f;
  drawAlbumCover(c,rect(artX,artY,art,art),m.art,visualizer);
  c.text(m.title.empty()?L"Nothing playing":m.title,rect(titleX,y+heading,titleW,26),layout.wide?21.f:16.f,text(),true);
  c.text(m.artist,rect(titleX,y+heading+27,titleW,19),12,muted());
  const float actionW=std::clamp((titleW-8)/3,23.f,32.f);
  iconButton(c,titleX,y+heading+49,actionW,28,2,[this]{openKaraoke();});
  hits.back().hint=L"Karaoke";
  iconButton(c,titleX+actionW+4,y+heading+49,actionW,28,29,[this]{setFullMusic(true);});
  hits.back().hint=L"Fullscreen music · F11";
  if(layout.gif>0){
   const float size=std::min(layout.gif,display);
   const auto bounds=rect(x+w-size-4,artY,size,size);
   if(!gif.draw(c,gifFile,bounds))c.picture(gifFile,bounds,16);
   iconButton(c,bounds.right-27,bounds.bottom-27,25,25,7,[this]{chooseMusicGif();});
  }else iconButton(c,titleX+2*actionW+8,y+heading+49,actionW,28,3,[this]{chooseMusicGif();});
  hits.back().hint=L"Choose GIF";
  const float lyricsY=y+(layout.wide?93.f:std::max(82.f,art+pad+5));
  const auto lyrics=rect(layout.wide?titleX:x,lyricsY,layout.wide?titleW:w,std::min(86.f,bodyBottom-lyricsY));
  lyricArea={};lyricRows.clear();
  if(lyrics.bottom-lyrics.top>=20)lyricViewport(c,lyrics,m,lines);
  c.d->PopAxisAlignedClip();
  for(size_t i=first;i<hits.size();++i)hits[i].r.bottom=std::min(hits[i].r.bottom,bodyBottom);
  musicTransport(c,x,bottom,w,m);
 }
 void walls(Canvas&c,float x,float&y,float w,float viewportHeight){iconButton(c,x,y,32,30,18,[this]{backWalls();});iconButton(c,x+38,y,32,30,3,[this]{root();});button(c,x+76,y,62,30,L"Refresh",[this]{refreshWall();});transitionAnchor=rect(x+w-166,y,78,30);
 button(c,x+w-166,y,78,30,di::transitionShortNames[transition()],[this]{selectTransition(di::nextTransition(transition()));});button(c,x+w-82,y,78,30,L"Shuffle",[this]{randomWall();});y+=39;if(lib.empty()){c.text(L"Choose a wallpaper folder to start",rect(x,y,w,75),15,muted(),false,true);y+=80;return;}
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
 std::vector<std::wstring> fs;for(auto&[a,z]:lib)fs.push_back(a);size_t n=std::min<size_t>(4,fs.size());float fw=(w-60)/n;button(c,x,y,25,28,L"‹",[this]{if(folderStart)folderStart--;});for(size_t j=0;j<n&&j+folderStart<fs.size();j++){auto f=fs[j+folderStart];button(c,x+30+j*fw,y,fw-4,28,f,[this,f]{folder=f;carouselShift=0;},f==folder);}button(c,x+w-25,y,25,28,L"›",[this,fs]{if(folderStart+4<fs.size())folderStart++;});y+=34;auto p=selected();c.text(std::filesystem::path(p).filename().wstring(),rect(x,y,w-110,28),12,muted());button(c,x+w-98,y,98,28,L"Apply",[this]{apply();},true);y+=30;c.text(di::video(p)?videoStatus:status,rect(x,y,w,20),11,muted(),false,true);y+=22;
 if(di::video(p)){
  playerPicker(c,x,y,w);
  if(playerChoice==1)frameControls(c,x,y,w);
  else if(playerChoice==2&&!lively.empty())wallpaperPlaybackControls(c,x,y,w);
 if(playerChoice==2&&p==unresolvedSource){button(c,x,y,w,30,L"Retry missing import…",[this,p]{
  dialogOpen=true;const int answer=di::notice(hwnd,L"Only retry if you removed the project or the import failed. Lively may create another copy.",L"Retry Lively import?",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION);dialogOpen=false;
  if(answer==IDYES)requestVideo(p,true);
 });y+=36;}
 }}


 bool widgetOn(int i){return i>=0&&i<typeCount&&types[i]&&cfg.num((L"widget"+std::to_wstring(i)).c_str(),0,0,1)!=0;}
 void toggleWidget(int i){if(i==9&&!weatherCity.empty())weather.set(weatherCity);cfg.put((L"widget"+std::to_wstring(i)).c_str(),widgetOn(i)?0:1);syncWidgets();dirty=true;}
 void widgetsPage(Canvas&c,float x,float&y,float w){resetButton(c,x,y,w,WidgetSettings);if(!widgetEditing){section(c,x,y,w,L"Desktop widgets");float ww=(w-8)/2;int slot=0;for(int id:widgetIds){if(id==1)continue;int i=id==0&&!widgetOn(0)&&widgetOn(1)?1:id;float xx=x+(slot%2)*(ww+8),yy=y+(slot/2)*112;++slot;auto r=rect(xx,yy,ww,104);bool on=widgetOn(i);styledSurface(c,r,card(),17);c.text(types[i],rect(xx+10,yy+5,ww-52,22),12,muted(),true);iconButton(c,xx+ww-34,yy+4,29,27,7,[this,i]{widgetSelected=i;widgetEditing=true;scroll=wantedScroll=0;});auto area=rect(xx+8,yy+29,ww-16,44);std::wstring a;switch(i){case 0:case 1:a=timefmt(L"HH:mm");break;case 2:a=L"CPU "+std::to_wstring(cpuLoad)+L"%";break;case 3:a=datefmt(L"dd MMM yyyy");break;case 4:a=battery();break;case 6:a=L"Photo preview";break;case 7:a=focus();break;case 8:a=std::to_wstring(tasks.size())+L" tasks";break;case 9:a=weather.get().temperature;break;case 10:a=L"Live audio · optional lyrics";break;}if(i<2&&clockVariant(i)==1)drawSplitClock(c,area,1.f,light());else if(i==6&&!photo.empty())c.picture(photo,area,8);else if(i<2&&clockVariant(i)>=2){c.fittedLine(upper(datefmt(L"dddd")),rect(xx+8,yy+27,ww-16,24),17,rgb(clockColor),clockFamily(clockVariant(i)),2);c.text(upper(datefmt(L"dd MMM yyyy"))+L" · "+timefmt(L"HH:mm"),rect(xx+8,yy+50,ww-16,18),9,rgb(clockColor),false,true);}else if(i==2||i==4){c.text(a,rect(xx+8,yy+29,ww-16,27),17,ac(),true,true);int q=cpuLoad;if(i==4){SYSTEM_POWER_STATUS st{};q=GetSystemPowerStatus(&st)&&st.BatteryLifePercent<=100?st.BatteryLifePercent:0;}c.fill(rect(xx+16,yy+61,ww-32,5),rgb(accent,.18f),2.5f);c.fill(rect(xx+16,yy+61,(ww-32)*std::clamp(q,0,100)/100,5),ac(),2.5f);}else c.text(a,area,19,ac(),true,true);button(c,xx+8,yy+76,ww-16,23,on?L"Enabled · remove":L"Add widget",[this,i]{toggleWidget(i);},on);}y+=((std::size(widgetIds))/2)*112;return;}iconButton(c,x,y,32,30,18,[this]{endEdit(true);widgetEditing=false;scroll=wantedScroll=0;});c.text(types[widgetSelected],rect(x+40,y,w-44,30),18,ac(),true);y+=40;int i=widgetSelected;
  toggle(c,x,y,w,L"Show on desktop",widgetOn(i),[this,i]{toggleWidget(i);});
  auto option=[&](const wchar_t* key,const wchar_t* label,int def=1){
   toggle(c,x,y,w,label,cfg.num(key,def,0,1)!=0,[this,key,def]{cfg.put(key,1-cfg.num(key,def,0,1));dirty=true;});
  };
  if(i<2){
   if(widgetOn(1-i)){
    button(c,x,y,w,32,L"Edit other clock",[this,i]{widgetSelected=1-i;scroll=wantedScroll=0;});y+=39;
   }
   const wchar_t* names[]={L"Classic",L"Split date",L"Anurati",L"Amanojaku",L"Onsen Japan",L"Brush date"};
   section(c,x,y,w,L"Clock variant");
   const float step=(w+6)/2;
   for(int f=0;f<6;f++)button(c,x+f%2*step,y+39*(f/2),step-6,32,names[f],[this,i,f]{chooseClockFace(i,f);},clockVariant(i)==f);
   y+=117;
   if(clockVariant(i)>=2){
    auto family=clockFamily(clockVariant(i));
    c.text(L"Display font: "+family,rect(x,y,w,25),12,muted());y+=28;
   }
  }
  if(i<2&&clockVariant(i)<2){
   const bool split=clockVariant(i)==1;
   option(split?L"splitClock24":L"clock24",L"24-hour time",split?0:1);
   option(split?L"splitClockDate":L"clockDate",L"Show date");
  }
  if(i==2)option(L"systemStorage",L"Include storage usage");
  if(i==3)option(L"calendarMonday",L"Start week on Monday",0);
  if(i==4)option(L"chargeMotion",L"Pulse while charging");
  if(i==8)option(L"taskPending",L"Hide completed tasks",0);
  if(i==9)option(L"weatherDetail",L"Show conditions");
  if(i==6){button(c,x,y,w,32,L"Choose photo",[this]{file(L"photo",photo);
  });
  y+=38;}
  if(i==9)strField(c,x,y,w,L"weatherCity",L"Weather city",weatherCity,[this]{weather.set(weatherCity);
  });
  if(i==10){section(c,x,y,w,L"Visualizer");
  const wchar_t* vs[]={L"String",L"Bars",L"Audio spectrum",L"Bars",L"Multi String"};setting(c,x,y,w,L"Style",vs[cfg.num(L"visualizerStyle",1,0,4)],[this]{int id=di::visualStyleId(cfg.num(L"visualizerStyle",1,0,4));cfg.put(L"visualizerStyle",id==2?4:(id+1)%5);repaintVisualizer();
  });
  visualPlacementSettings(c,x,y,w);
  section(c,x,y,w,L"Lyrics");
  visualLyricSettings(c,x,y,w);
  if(cfg.num(L"visualizerLyrics",0,0,1)){
   auto track=media.get();
   const auto& timed=desktopLyrics(track);
   c.text(track.title.empty()?L"Play a track to load timed lyrics":!timed.empty()?L"Timed lyrics ready":
     !track.plain.empty()?L"Plain lyrics · scroll the widget to browse":lyricOpt?track.status:L"Load an .lrc file or enable online lyrics",
     rect(x,y,w,22),12,muted());y+=27;
   if(!track.title.empty()){
    button(c,x,y,w,32,L"Load .lrc for current track",[this]{loadMusicLrc();repaintVisualizer();});y+=38;
    if(lyricOpt&&timed.empty()){button(c,x,y,w,32,L"Retry lyric lookup",[this]{media.refresh();});y+=38;}
   }
   toggle(c,x,y,w,L"Online synchronized lyrics",lyricOpt,[this]{lyricOpt=!lyricOpt;cfg.put(L"lyrics",lyricOpt);media.lyrics(lyricOpt);});
  }
  }
  if(i==7){section(c,x,y,w,L"Focus clock");
  const wchar_t* fs[]={L"Flip clock",L"Digital clock",L"Circular progress ring"};setting(c,x,y,w,L"Style",fs[cfg.num(L"focusWidgetStyle",0,0,2)],[this]{cfg.put(L"focusWidgetStyle",(cfg.num(L"focusWidgetStyle",0,0,2)+1)%3);
  });
  }
  if(i<2&&clockVariant(i)>=2&&clockVariant(i)!=5){
  cfgSlider(c,x,y,w,L"dayClockSpacing",L"Gap between day and time",10,0,35);
  cfgSlider(c,x,y,w,L"clockTimeScale",L"Date / time scale",100,50,200);
  cfgSlider(c,x,y,w,L"clockSize",L"Day text size",48,20,120);
  cfgSlider(c,x,y,w,L"clockSpacing",L"Letter spacing",8,0,30);
  toggle(c,x,y,w,L"24-hour time",cfg.num(L"24h",0,0,1),[this]{cfg.put(L"24h",1-cfg.num(L"24h",0,0,1));
  });
  section(c,x,y,w,L"Clock text color");
  colorPicker(c,x,y,w,L"clockColor",clockColor);
  }
  const bool showLayout=widgetLayoutOpen==i;
  button(c,x,y,w,32,showLayout?L"Hide size and position":L"Size and position…",[this,i,showLayout]{
   widgetLayoutOpen=showLayout?-1:i;dirty=true;
  });y+=40;
  if(!showLayout)return;
  auto resizeWidget=[this,i](const wchar_t* suffix,int val){cfg.put(wk(i,suffix).c_str(),val);
  for(auto& a:widgets)if(a->kind==i)widgetSize(*a);
  };
  const bool docked=edgeWidget(i);
  if(i!=10||!cfg.num(L"visualCircle",0,0,1)){
  if(!docked)slider(c,x,y,w,i==10?L"Width":L"Width",wn(i,L"W",defaultWidgetWidth(i),180,1200),180,1200,[resizeWidget](int v){resizeWidget(L"W",v);
  });
  slider(c,x,y,w,i==10?L"Height":L"Height",wn(i,L"H",defaultWidgetHeight(i),80,600),80,600,[resizeWidget](int v){resizeWidget(L"H",v);
  });
  }
  if(!docked){
  section(c,x,y,w,L"Position presets");
  const wchar_t* positionNames[]={L"Top left",L"Top",L"Top right",L"Left",L"Center",L"Right",L"Bottom left",L"Bottom",L"Bottom right"};const float positionWidth=w/3;for(int p=0;p<9;++p)button(c,x+(p%3)*positionWidth,y+(p/3)*32,positionWidth-4,29,positionNames[p],[this,i,p]{applyWidgetPreset(i,p);
  });
  y+=102;c.text(L"Dragging snaps to work-area edges, centers, and other widgets.",rect(x+2,y,w-4,22),11,muted(),false,true);
  y+=26;}
  slider(c,x,y,w,L"Opacity",wn(i,L"Opacity",100,20,100),20,100,[this,i](int v){cfg.put(wk(i,L"Opacity").c_str(),v);
  });
  if(docked)return;
  toggle(c,x,y,w,L"Lock position",wn(i,L"Lock",0,0,1),[this,i]{cfg.put(wk(i,L"Lock").c_str(),1-wn(i,L"Lock",0,0,1));
  });
  if(i<2&&clockVariant(i)!=0)return;
  const wchar_t* mat[]={L"Follow theme",L"Translucent",L"Transparent"};if(i!=6)setting(c,x,y,w,L"Widget material",mat[wn(i,L"Material",2,0,2)],[this,i]{cfg.put(wk(i,L"Material").c_str(),(wn(i,L"Material",2,0,2)+1)%3);
  });
  if(i==6||wn(i,L"Material",2,0,2)!=2)cfgSlider(c,x,y,w,wk(i,L"Radius").c_str(),L"Corner radius",22,4,48);
 }
 int widgetLayoutOpen=-1;

 #include "capture_controls.inl"
 #include "shell_actions.inl"
 void tools(Canvas&c,float x,float&y,float w){if(page==12){combinedShelf(c,x,y,w);return;}
 int toolPage=page==5?2:0;section(c,x,y,w,tabs[page]);
 if(page==13){button(c,x,y,w,34,L"Search Quick Actions  ·  Ctrl+K",[this]{startQuickActions();},true);y+=42;pinnedApps(c,x,y,w);savedSnippets(c,x,y,w);return;}
 if(toolPage==2){section(c,x,y,w,L"Screen recording");iconButton(c,x,y,44,36,recorder.running()?14:13,[this]{toggleRecording();},recorder.running());c.text(recorder.stopping?L"Finalizing…":recorder.running()?L"Recording · click to stop":L"Record display (FFmpeg)",rect(x+52,y,w-52,36),13,text());y+=42;c.text(recorder.message,rect(x,y,w,24),11,muted());y+=28;button(c,x,y,w,32,L"Choose FFmpeg executable",[this]{file(L"recordingExe",recordingExe);});y+=39;button(c,x,y,w,32,L"Recording folder",[this]{auto p=choose(true);if(!p.empty()){recordingDir=p;cfg.put(L"recordingDir",p);}});y+=39;refSlider(c,x,y,w,L"recordingFps",L"Frames per second",recordingFps,15,60);if(!recorder.output.empty()){button(c,x,y,w,32,L"Open recording location",[this]{auto p=std::filesystem::path(recorder.output).parent_path();ShellExecuteW(hwnd,L"open",p.c_str(),nullptr,nullptr,SW_SHOWNORMAL);});y+=39;}}


}

#include "control_panels.inl"
 #include "dashboard.inl"
 #include "transfer_panels.inl"
 #include "settings.inl"
 #include "settings_window.inl"
 #include "calculator_window.inl"
 #include "awake.inl"
 #include "scratchpad.inl"
 #include "desktop_actions.inl"
 #include "widget_interactions.inl"
 // Explorer broadcasts this after restarting. Re-add our notification icon.
 UINT shellRestarted=RegisterWindowMessageW(L"TaskbarCreated");
 bool configuredBottom(){return cfg.num(L"bottom",0,0,1)!=0;}
 #include "notification_side.inl"

 // Activity state is updated even when the island is manually hidden.
 void refreshIdleGeometry(){auto now=clockNow();auto p=activities.idlePrimary(now);unsigned mask=0;for(auto a:activities.idleBadges(now))mask|=di::activityBit(a);lastPrimary=p;lastBadgeMask=mask;if(!expanded&&!navOnly){sceneReady=false;geometry();dirty=true;}}
 void updateActivities(){double now=clockNow();auto m=media.get();unsigned mask=di::activityBit(di::Idle);if(!m.title.empty()&&(m.playing||activities.has(di::Lyrics)||activities.has(di::Spectrum)))mask|=di::activityBit(di::Lyrics)|di::activityBit(di::Spectrum);if(focusClock.running)mask|=di::activityBit(di::Focus);if(timerClock.running)mask|=di::activityBit(di::Countdown);if(stopwatchClock.running)mask|=di::activityBit(di::Stopwatch);if(recorder.running())mask|=di::activityBit(di::Recording);
  if(cadence.crossed(15)||cadence.first||cadence.current/15!=lastPowerBucket){
   lastPowerBucket=cadence.current/15;SYSTEM_POWER_STATUS st{};
   if(GetSystemPowerStatus(&st)){batteryPct=st.BatteryLifePercent<=100?st.BatteryLifePercent:-1;if(st.ACLineStatus==0){plugged=false;chargeDismissedForPlug=false;}else if(st.ACLineStatus==1)plugged=true;}
  }
  if(plugged&&!chargeDismissedForPlug&&batteryPct>=0&&batteryPct<100)mask|=di::activityBit(di::Charging);activities.update(mask,now,musicPrefs.compactMode!=0);auto p=activities.idlePrimary(now);unsigned badges=0;for(auto a:activities.idleBadges(now))badges|=di::activityBit(a);if(p!=lastPrimary||badges!=lastBadgeMask)refreshIdleGeometry();if(!expanded&&!navOnly&&((p!=di::Idle&&cadence.current/12!=lastIdleBucket)||(plugged&&now<activities.until)))dirty=true;lastIdleBucket=cadence.current/12;}
 double activityRemaining(di::Activity a,double now){if(a==di::Focus)return std::max(0.,configuredDuration(0)-focusClock.elapsed(now));if(a==di::Countdown)return std::max(0.,configuredDuration(1)-timerClock.elapsed(now));if(a==di::Stopwatch)return stopwatchClock.elapsed(now);if(a==di::Recording)return std::max(0.,now-recordingStart);return 0;}
 float activityRing(di::Activity a,double now){switch(a){case di::Focus:return di::activityProgress(focusClock.elapsed(now),configuredDuration(0));case di::Countdown:return di::activityProgress(timerClock.elapsed(now),configuredDuration(1));case di::Stopwatch:return di::activityProgress(stopwatchClock.elapsed(now),0);case di::Charging:return std::clamp(batteryPct/100.f,0.f,1.f);default:return 1;}}
 Color activityColor(di::Activity a){return a==di::Recording?rgb(light()?0x862038:0xFFBBC4):a==di::Charging?rgb(light()?0x104F2A:0xB3F3BC):ac();}
 void ring(Canvas&c,float x,float y,float r,float q,Color col,float thickness=2){c.d->DrawEllipse(D2D1::Ellipse({x,y},r,r),c.brush(rgb(accent,.15f)),thickness);if(q<=0)return;if(q>=.999f){c.d->DrawEllipse(D2D1::Ellipse({x,y},r,r),c.brush(col),thickness);return;}ComPtr<ID2D1PathGeometry> g;ComPtr<ID2D1GeometrySink> sink;if(FAILED(static_cast<ID2D1Factory*>(gfx.f.Get())->CreatePathGeometry(&g))||FAILED(g->Open(&sink)))return;float angle=q*6.2831853f-1.5707963f;sink->BeginFigure({x,y-r},D2D1_FIGURE_BEGIN_HOLLOW);D2D1_ARC_SEGMENT arc{};arc.point={x+r*std::cos(angle),y+r*std::sin(angle)};arc.size={r,r};arc.rotationAngle=0;arc.sweepDirection=D2D1_SWEEP_DIRECTION_CLOCKWISE;arc.arcSize=q>.5f?D2D1_ARC_SIZE_LARGE:D2D1_ARC_SIZE_SMALL;sink->AddArc(arc);sink->EndFigure(D2D1_FIGURE_END_OPEN);if(SUCCEEDED(sink->Close()))c.d->DrawGeometry(g.Get(),c.brush(col),thickness);}
 void activityGlyph(Canvas&c,di::Activity a,float x,float y,Color col,double now){if(a==di::Charging){c.outline(rect(x-7,y-4,12,8),col,2,1.2f);c.fill(rect(x+5,y-2,2,4),col,1);float q=std::clamp(batteryPct/100.f,0.f,1.f);if(now<activities.until&&animations)q=std::max(q,(float)std::fmod(now*1.4,1.));if(q>0)c.fill(rect(x-5.5f,y-2.5f,9*q,5),col,1);}else if(a==di::Recording){c.dot(x,y,4,col);}else{c.line(x,y-4,x,y,col,1.4f);c.line(x,y,x+3,y+2,col,1.4f);if(a==di::Focus)c.dot(x,y-6,1.2f,col);if(a==di::Stopwatch)c.line(x-2,y-6,x+2,y-6,col,1.4f);}}
 void openActivity(di::Activity a){if(a==di::Focus||a==di::Countdown||a==di::Stopwatch){timerMode=a==di::Focus?0:a==di::Countdown?1:2;navigate(7);}else if(a==di::Recording)navigate(8);else if(a==di::Charging){chargeDismissedForPlug=true;activities.dismiss(a);refreshIdleGeometry();}else openDefault();}
 // Notch and satellite badges have separate silhouettes; the transparent gap stays transparent.
 void drawIdle(Canvas&c,float w,float h){double now=clockNow();auto p=activities.idlePrimary(now);auto list=activities.idleBadges(now);float main=std::min(idleMainW,w),left=(w-main)/2,rr=std::min((float)radius,std::min(h,main)/2);auto body=rect(left,0,main,h);panelBackground(c,body,rr,attached(),configuredBottom());
 std::wstring line=showGreeting?greeting+L" "+username:timefmt(L"HH:mm");bool glyph=false;auto col=text();if(p==di::Recording){line=(recorder.stopping?L"Saving ":L"REC ")+mm(activityRemaining(p,now));glyph=true;col=activityColor(p);}else if(p==di::Charging){line=L"Charging "+std::to_wstring(std::max(0,batteryPct))+L"%";glyph=true;col=activityColor(p);}else if(p!=di::Idle){line=mm(activityRemaining(p,now));glyph=true;col=activityColor(p);}
 if(now<shellAlertUntil){c.text(shellAlert,body,13,ac(),true,true);hits.push_back({body,[this]{navigate(0);}});return;}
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
  float rotation=lyricMotion()?coverRotation:0.f,degrees=rotation*(360.f/tau);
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
  if(material==di::BrutalMaterial)rad=std::min(rad,5.f);
  if(material==di::GlassMaterial&&rad>3.f){
   // Keep a single backdrop underneath both scenes for the whole morph.
   if(attach){
    auto mask=panelShape(bounds,rad,attach,bottom);
    if(mask)c.d->PushLayer(D2D1::LayerParameters1(bounds,mask.Get()),nullptr);
    bool ready=c.glass(glassPath,bounds,0,float(cfg.num(L"blur",14,1,30)));
    c.fill(bounds,rgb(colors().panel,ready?surfaceAlpha():1.f),0);
    if(mask)c.d->PopLayer();
   }else glassIsland(c,bounds,rad);
   return;
  }
  auto color=bg();color.a*=alpha;auto shape=panelShape(bounds,rad,attach,bottom);
  if(shape)c.d->FillGeometry(shape.Get(),c.brush(color));else c.fill(bounds,color,rad);
  if(material==di::BrutalMaterial&&shape)c.d->DrawGeometry(shape.Get(),c.brush(text()),3);
 }
 void draw(){if(!cv)return;accent=colors().accent;bool morph=morphElapsed<1;if((!morph&&!finishMorph)||!sceneReady||!cv->scene){if(morph)pointerInside=false;renderScene();sceneReady=true;if(morph)lastFrame=std::chrono::steady_clock::now();}
 if(morph)syncInputBounds(false);
 position();auto&c=*cv;c.begin();float unit=96.f/c.dpi;auto image=c.scene.Get();if(!image){ck(c.d->EndDraw());sceneReady=false;dirty=true;return;}auto dest=image->GetPixelSize();
 auto xfor=[&](int pixels){return xOffset(pixels)*unit;};
  auto translated=[](D2D1_RECT_F r,float x,float y){r.left+=x;r.right+=x;r.top+=y;r.bottom+=y;return r;};
   if(!morph){float cx=originX()*unit,cy=originY()*unit,cw=dest.width*unit,ch=dest.height*unit;const auto panel=rect(cx,cy,cw,ch);if(scenePanel)panelBackground(c,panel,std::min({(float)radius,ch/2,cw/2}),targetAttached,targetBottom);c.blit(image,cx,cy);
    if(sceneFooter)drawFooter(c,panel,0,1.f,true);
   if(validFocusRect(navMarker))c.fill(translated(navMarker,cx,cy),rgb(colors().reduce?colors().secondary:colors().highlight),1.5f);
   if(scenePanel&&cw>24&&ch>40)drawActionHint(c,cx,cy,cw,ch);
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
    styledSurface(c,r,hover(r)?hoverCard():card(),12);float mid=(r.left+r.right)/2;
    drawTabGlyph(c,id,rect(mid-12,r.top+3,24,24),ac());
    c.text(tabs[id],rect(r.left+2,r.top+26,bw-8,std::max(12.f,bh-31)),11,text(),true,true);
    hits.push_back({r,[this,id]{navigate(id);}});
   }
  }
  if(pages>1){button(c,8,h-34,(w-20)/2,28,L"Previous",[this,pages]{pickerPage=(pickerPage+pages-1)%pages;focusIndex=-1;dirty=true;});
   button(c,w/2+2,h-34,(w-20)/2,28,L"Next",[this,pages]{pickerPage=(pickerPage+1)%pages;focusIndex=-1;dirty=true;});}
 }
 void renderScene(){if(!cv)return;buttonMotionPending=false;cv->beginScene(targetW,targetH);auto&c=*cv;profileEditBounds={};dashboardTaskTargets.clear();hits.clear();sliders.clear();navHitCount=0;navMarker={};fileRows.clear();fileViewport={};transferCopyButton[0]={};transferCopyButton[1]={};wallpaperPreviewBounds={};sceneFooter=false;
 float w=c.W(),h=c.H();scenePanel=expanded||navOnly;if(!scenePanel){drawIdle(c,w,h);c.endScene();return;}
 if(fullMusic){scenePanel=false;fullMusicScene(c,w,h);c.endScene();return;}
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
  size_t fixedHits=hits.size();float yy=head+5-scroll,y=yy;
  const float shelfFooter=page==12?41.f+(transferStatus.empty()?0.f:23.f):0.f;
  if(page==12)fileViewport={contentX,std::min(head+74.f,bottom-shelfFooter),contentX+contentW,bottom-shelfFooter};
 c.d->PushAxisAlignedClip(rect(contentX-2,head,std::max(1.f,w-contentX-6),std::max(1.f,bottom-head)),D2D1_ANTIALIAS_MODE_ALIASED);
 switch(page){
  case 0:dashboardPanel(c,contentX,y,contentW);break;
  case 1:musicPage(c,contentX,head+5,contentW,bottom);break;
  case 3:walls(c,contentX,y,contentW,bottom-head);break;
  case 4:widgetsPage(c,contentX,y,contentW);break;
  case 8:controlPanel(c,contentX,y,contentW);break;
  case 12:{
   const size_t headerHits=hits.size();
   shelfSearchBar(c,contentX,head+5,contentW);
   const size_t cardHits=hits.size();
   y+=fileViewport.top-(head+5);
   tools(c,contentX,y,contentW);
   for(size_t i=cardHits;i<hits.size();++i){
    hits[i].r.top=std::max(hits[i].r.top,fileViewport.top);
    hits[i].r.bottom=std::min(hits[i].r.bottom,fileViewport.bottom);
   }
   for(size_t i=headerHits;i<cardHits;++i)hits[i].pressBound=true;
   if(!transferStatus.empty())c.text(transferStatus,rect(contentX+2,bottom-shelfFooter,contentW-4,23),11,ac());
   float toolbar=bottom-35.f;
   c.line(contentX,toolbar-4,contentX+contentW,toolbar-4,rgb(accent,.22f));
   transferToolbar(c,contentX,toolbar,contentW,activeFileClipboard);
   break;
  }
  case 11:case 13:tools(c,contentX,y,contentW);break;
 }
  if(fileMarquee&&fileMarquee->moved&&page==12)drawFileMarquee(c);
  c.d->PopAxisAlignedClip();
 for(size_t i=fixedHits;i<hits.size();i++){hits[i].r.top=std::max(hits[i].r.top,head);hits[i].r.bottom=std::min(hits[i].r.bottom,bottom);}
 for(auto& a:sliders){a.r.top=std::max(a.r.top,head);a.r.bottom=std::min(a.r.bottom,bottom);}
 const float listH=std::max(1.f,bottom-head-shelfFooter);
  maxScroll=std::max(0.f,y-yy-(listH-6));wantedScroll=std::clamp(wantedScroll,0.f,maxScroll);
 if(scroll>maxScroll){scroll=maxScroll;dirty=true;}
 if(maxScroll>0){const float track=std::max(1.f,listH-2);float sh=std::min(track,std::max(16.f,track*track/(maxScroll+track)));c.fill(rect(w-6,head+scroll/maxScroll*(track-sh),3,sh),rgb(accent,.5f),2);}
 if(transitionMenu&&page==3)drawTransitions(c,w,bottom,head);
 else if(recorderMenuOpen()&&page==8&&!controlView)drawRecorderMenu(c,w,bottom+10,head);
 else if(!sceneFooter||focusIndex<0||static_cast<size_t>(focusIndex)>=navHitCount)drawKeyboardFocus(c);
 c.endScene();}

 double widgetRestackUntil=0;
 DWORD fgPid=0;std::wstring fgExe;
 // Raw "is the desktop (or a shell surface opened from it) in front" state; used by navigation/tray code.
 bool desktopVisible(){HWND f=GetForegroundWindow();if(!f)return desktopLast;wchar_t cl[128]{};GetClassNameW(f,cl,128);bool desktop=f==GetShellWindow()||!wcscmp(cl,L"Progman")||!wcscmp(cl,L"WorkerW");DWORD pid=0;GetWindowThreadProcessId(f,&pid);bool own=pid==GetCurrentProcessId();if(pid&&(pid!=fgPid||fgExe.empty())){fgPid=pid;fgExe=processImage(pid);}LONG_PTR ex=GetWindowLongPtrW(f,GWL_EXSTYLE);bool tool=(ex&WS_EX_TOOLWINDOW)&&!(ex&WS_EX_APPWINDOW);bool transient=own||tool||di::shellSurface(fgExe,cl);desktopLast=di::desktopContext(desktopLast,desktop,transient);return desktopLast;}

 
 int clockVariant(int i)const{
  return cfg.num(i?L"clockVariant1":L"clockVariant0",i?cfg.num(L"clockFace",0,0,1):2,0,5);
 }
 bool edgeWidget(int kind)const{return kind==10&&!cfg.num(L"visualCircle",0,0,1)&&cfg.num(L"visualFull",0,0,1)!=0;}
 bool verticalWidget(int kind)const{return kind==10&&cfg.num(L"visualEdge",0,0,3)>=2;}
 std::wstring wk(int i,const wchar_t* suffix){
  if(i<2){
   int face=clockVariant(i);
   if(i==1&&face==1)return std::wstring(L"splitClock")+suffix;
   if(face==5)return L"brushClock"+std::to_wstring(i)+suffix;
  }
  return L"widget"+std::to_wstring(i)+suffix;
 }
 int wn(int i,const wchar_t* suffix,int def,int lo,int hi){return cfg.num(wk(i,suffix).c_str(),def,lo,hi);}
 int defaultWidgetWidth(int kind)const{return kind<2?(clockVariant(kind)==5?188:clockVariant(kind)==1?352:clockVariant(kind)>=2?338:270):kind==4?210:kind==10?420:270;}
 int defaultWidgetHeight(int kind)const{return kind<2?(clockVariant(kind)==5?234:clockVariant(kind)==1?120:150):kind==4?105:kind==10?170:150;}
 void savePos(Widget& a){
  if(edgeWidget(a.kind))return;
  RECT r{};if(!GetWindowRect(a.h,&r))return;
  cfg.put(wk(a.kind,L"X").c_str(),r.left);cfg.put(wk(a.kind,L"Y").c_str(),r.top);
 }
 void widgetSize(Widget& a,bool restore=false){
  RECT r{};if(!GetWindowRect(a.h,&r))return;
  const int i=a.kind;
  POINT origin{r.left,r.top};
  if(restore&&!edgeWidget(i)){
   const auto fallback=initialWidgetPosition(i);
   origin={wn(i,L"X",fallback.x,-50000,50000),wn(i,L"Y",fallback.y,-50000,50000)};
  }
  MONITORINFO mi{sizeof mi};
  auto monitor=restore&&!edgeWidget(i)?MonitorFromPoint(origin,MONITOR_DEFAULTTONEAREST):MonitorFromWindow(a.h,MONITOR_DEFAULTTONEAREST);
  if(!GetMonitorInfoW(monitor,&mi))return;
  const auto work=mi.rcWork;
  const float dpi=GetDpiForWindow(a.h)/96.f;
  int length=wn(i,L"W",defaultWidgetWidth(i),180,1200);
  int depth=wn(i,L"H",defaultWidgetHeight(i),80,600);
  if(i==10){
   if(cfg.num(L"visualCircle",0,0,1))length=depth=std::min(2*cfg.num(L"visualRadius",180,96,600),int(std::min(work.right-work.left,work.bottom-work.top)/dpi));
   else if(!edgeWidget(i))std::tie(length,depth)=di::rotatedBounds(length,depth,cfg.num(L"visualAngle",0,0,360));
  }
  const auto bounds=di::widgetPlacement({int(work.left),int(work.top),int(work.right),int(work.bottom)},
   origin.x,origin.y,int(std::lround(length*dpi)),int(std::lround(depth*dpi)),
   i==10?cfg.num(L"visualEdge",0,0,3):0,edgeWidget(i));
  if(r.left!=bounds.left||r.top!=bounds.top||r.right!=bounds.right||r.bottom!=bounds.bottom)
   SetWindowPos(a.h,nullptr,bounds.left,bounds.top,bounds.right-bounds.left,bounds.bottom-bounds.top,SWP_NOZORDER|SWP_NOACTIVATE);
 }
 void updateVisualPlacement(){
  refreshVisualOptions();
  for(auto& a:widgets)if(a->kind==10)widgetSize(*a,true);
  repaintVisualizer();
 }
 void chooseClockFace(int i,int face){
  if(face==clockVariant(i)||!cfg.put(i?L"clockVariant1":L"clockVariant0",face))return;
  for(auto& a:widgets)if(a->kind==i){
   widgetSize(*a,true);drawWidget(*a);
  }
  dirty=true;
 }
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
  if(edgeWidget(kind))return;
  auto it=std::find_if(widgets.begin(),widgets.end(),[kind](auto& z){return z->kind==kind;});
  HWND target=it==widgets.end()?nullptr:it->get()->h;
  MONITORINFO mi{sizeof mi};
  auto monitor=target?MonitorFromWindow(target,MONITOR_DEFAULTTONEAREST):MonitorFromWindow(hwnd,MONITOR_DEFAULTTOPRIMARY);
  if(!monitor||!GetMonitorInfoW(monitor,&mi))return;
  const double dpi=target?GetDpiForWindow(target)/96.:scale();
  int width=static_cast<int>(std::lround(wn(kind,L"W",defaultWidgetWidth(kind),180,1200)*dpi));
  int height=static_cast<int>(std::lround(wn(kind,L"H",defaultWidgetHeight(kind),80,600)*dpi));
  if(verticalWidget(kind))std::swap(width,height);
  if(target){RECT current{};GetWindowRect(target,&current);width=current.right-current.left;height=current.bottom-current.top;}
  const auto position=di::widgetPresetPosition(preset,
   {mi.rcWork.left,mi.rcWork.top,mi.rcWork.right,mi.rcWork.bottom},std::max(1,width),std::max(1,height),
   std::max(4,static_cast<int>(std::lround(8*dpi))));
  hideSnapGuides();
  cfg.put(wk(kind,L"X").c_str(),position.left);cfg.put(wk(kind,L"Y").c_str(),position.top);
  if(target)SetWindowPos(target,nullptr,position.left,position.top,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
  dirty=true;
 }

 static LRESULT CALLBACK widgetProc(HWND h,UINT m,WPARAM w,LPARAM l){auto*a=(App*)GetWindowLongPtrW(h,GWLP_USERDATA);if(m==WM_NCCREATE){a=(App*)((CREATESTRUCTW*)l)->lpCreateParams;SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)a);}if(!a)return DefWindowProcW(h,m,w,l);auto it=std::find_if(a->widgets.begin(),a->widgets.end(),[h](auto&z){return z->h==h;});if(it!=a->widgets.end()){auto&z=**it;if(auto result=a->widgetInput(z,m,w,l))return *result;if(m==WM_MOVING){if(auto* proposed=reinterpret_cast<RECT*>(l)){const int width=proposed->right-proposed->left,height=proposed->bottom-proposed->top;MONITORINFO mi{sizeof mi};auto monitor=MonitorFromRect(proposed,MONITOR_DEFAULTTONEAREST);if(monitor&&GetMonitorInfoW(monitor,&mi)){std::vector<di::CaptureBounds> others;for(auto& other:a->widgets)if(other->h!=h&&IsWindowVisible(other->h)){RECT r{};if(GetWindowRect(other->h,&r))others.push_back({r.left,r.top,r.right,r.bottom});}const int threshold=std::max(4,static_cast<int>(std::lround(8.*GetDpiForWindow(h)/96.)));auto snapped=di::snapWidgetBounds({proposed->left,proposed->top,proposed->right,proposed->bottom},{mi.rcWork.left,mi.rcWork.top,mi.rcWork.right,mi.rcWork.bottom},others,threshold);proposed->left=snapped.left;proposed->top=snapped.top;proposed->right=proposed->left+width;proposed->bottom=proposed->top+height;a->showSnapGuides(mi.rcWork,std::move(snapped.vertical),std::move(snapped.horizontal));}}return TRUE;}if(m==WM_LBUTTONDOWN&&a->wnUnlocked(z.kind)){ReleaseCapture();SendMessageW(h,WM_NCLBUTTONDOWN,HTCAPTION,0);return 0;}if(m==WM_CANCELMODE){a->hideSnapGuides();return 0;}if(m==WM_EXITSIZEMOVE){a->hideSnapGuides();a->savePos(z);return 0;}if(m==WM_CONTEXTMENU){a->hideSnapGuides();a->widgetMenu(z);return 0;}if(m==WM_CLOSE){a->hideSnapGuides();PostMessageW(a->hwnd,WM_APP+4,z.kind,0);return 0;}if(m==WM_DESTROY){a->hideSnapGuides();return 0;}}if(m==WM_ERASEBKGND)return 1;return DefWindowProcW(h,m,w,l);}
 void syncWidgets(){for(auto it=widgets.begin();it!=widgets.end();){if(!widgetOn((*it)->kind)){auto h=(*it)->h;(*it)->c.reset();DestroyWindow(h);it=widgets.erase(it);}else ++it;}for(int i:widgetIds){if(!widgetOn(i)||std::any_of(widgets.begin(),widgets.end(),[i](auto&x){return x->kind==i;}))continue;auto a=std::make_unique<Widget>();a->kind=i;const auto initial=initialWidgetPosition(i);int x=wn(i,L"X",initial.x,-50000,50000),y=wn(i,L"Y",initial.y,-50000,50000);a->h=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOREDIRECTIONBITMAP|WS_EX_NOACTIVATE,L"DIslandWidget",types[i],WS_POPUP,x,y,270,150,nullptr,nullptr,GetModuleHandleW(nullptr),this);if(!a->h)continue;try{a->c=std::make_unique<Canvas>(gfx,a->h);widgetSize(*a);widgets.push_back(std::move(a));}catch(...){DestroyWindow(a->h);}}}
 void drawWidget(Widget& widget){
  switch(widget.kind){
   case 2:drawSystemWidget(widget);return;
   case 4:drawBatteryWidget(widget);return;
   case 7:drawDesktopFocus(widget);return;
   case 8:drawDesktopTasks(widget);return;
   case 10:drawVisualizerWidget(widget);return;
  }
  auto& c=*widget.c;
  float w,h,alpha;Color ink,tint;
  beginWidgetSurface(widget,c,w,h,alpha,ink,tint);
  if(widget.kind<2&&clockVariant(widget.kind)==5){
   drawBrushClock(c,w,h,alpha,datefmt(L"d"),upper(datefmt(L"MMMM")),upper(datefmt(L"dddd")),timefmt(L"HH:mm"),clockFamily(5));
  }else if(widget.kind<2&&clockVariant(widget.kind)>=2)drawDayClock(c,w,h,rgb(clockColor,alpha),clockVariant(widget.kind));
  else if(widget.kind<2&&clockVariant(widget.kind)==1){
   drawSplitClock(c,rect(0,0,w,h),alpha,brightWallpaper);
   c.end();return;
  }else if(widget.kind<2){
   const bool showDate=cfg.num(L"clockDate",1,0,1)!=0;
   const auto fmt=cfg.num(L"clock24",1,0,1)?L"HH:mm":L"h:mm tt";
   c.fittedLine(timefmt(fmt),rect(10,showDate?5.f:0.f,w-20,showDate?h*.63f:h),std::min(62.f,h*.44f),tint,L"Segoe UI Semibold");
   if(showDate)
   c.text(datefmt(L"ddd, dd MMMM"),rect(10,h*.65f,w-20,h*.22f),14,ink,false,true);
  }else if(widget.kind==3){
   SYSTEMTIME date{};GetLocalTime(&date);
   std::tm first{};first.tm_year=date.wYear-1900;first.tm_mon=date.wMonth-1;first.tm_mday=1;first.tm_isdst=-1;
   mktime(&first);
   const int days=di::dashboardDaysInMonth(date.wYear,date.wMonth);
   const float width=(w-20)/7,height=(h-29)/7;
   const wchar_t* headers[]={L"S",L"M",L"T",L"W",L"T",L"F",L"S"};
   c.text(datefmt(L"MMMM yyyy"),rect(10,3,w-20,22),14,tint,true,true);
   const int monday=cfg.num(L"calendarMonday",0,0,1);
   for(int i=0;i<7;++i)c.text(headers[(i+monday)%7],rect(10+i*width,26,width,height),10,ink,false,true);
   for(int day=1;day<=days;++day){
    const int index=(first.tm_wday+7-monday)%7+day-1;
    const auto bounds=rect(10+(index%7)*width,26+height*(1+index/7),width,height);
    if(day==date.wDay)c.fill(bounds,tint,6);
    c.text(std::to_wstring(day),bounds,11,day==date.wDay?buttonInk():ink,false,true);
   }
  }else if(widget.kind==6){
   auto layer=D2D1::LayerParameters1(rect(0,0,w,h));layer.opacity=alpha;
   c.d->PushLayer(layer,nullptr);
   bool displayed=c.picture(photo,rect(0,0,w,h),float(wn(widget.kind,L"Radius",22,4,48)));
   c.d->PopLayer();
   if(!displayed)
    c.text(L"Choose a photo",rect(10,0,w-20,h),16,ink,false,true);
  }else if(widget.kind==9){
   const auto weatherState=weather.get();
   c.text(weatherState.city.empty()?L"Weather":weatherState.city,rect(10,4,w-20,24),12,tint,true,true);
   c.text(weatherState.temperature,rect(10,h*.27f,w-20,h*.43f),std::min(36.f,h*.30f),ink,true,true);
   if(cfg.num(L"weatherDetail",1,0,1))c.text(weatherState.description,rect(10,h*.76f,w-20,h*.18f),12,ink,false,true);
  }
c.end();
 }
 int cpuLoad=0;unsigned long long oldIdle=0,oldTotal=0;void sampleCpu(){FILETIME idle,kernel,userT;if(!GetSystemTimes(&idle,&kernel,&userT))return;auto v=[](FILETIME t){return (static_cast<unsigned long long>(t.dwHighDateTime)<<32)|t.dwLowDateTime;};auto i=v(idle),t=v(kernel)+v(userT);if(oldTotal&&t>oldTotal)cpuLoad=(int)std::clamp(100.*(1.-double(i-oldIdle)/double(t-oldTotal)),0.,100.);oldIdle=i;oldTotal=t;}
 di::FrameCadence cadence;
 const std::chrono::steady_clock::time_point cadenceStart=std::chrono::steady_clock::now();
 uint64_t lastPowerBucket=0,lastIdleBucket=0;
 void beginWidgetSurface(Widget& a,Canvas& c,float& w,float& h,float& alpha,Color& ink,Color& accentInk){c.begin();if(a.kind==10)c.d->PushLayer(D2D1::LayerParameters1(D2D1::InfiniteRect(),nullptr,D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,D2D1::IdentityMatrix(),visualFade),nullptr);w=c.W();h=c.H();alpha=wn(a.kind,L"Opacity",100,20,100)/100.f;const float corner=(float)wn(a.kind,L"Radius",22,4,48);const int materialW=(edgeWidget(a.kind)||(a.kind<2&&clockVariant(a.kind)!=0))?2:wn(a.kind,L"Material",2,0,2);if(materialW!=2){
   const auto r=rect(3,3,w-6,h-6);
   if(material==di::GlassMaterial&&materialW==0)c.glass(glassPath,r,corner,14);
   styledSurface(c,r,rgb(colors().panel,alpha*(materialW==1?.55f:.93f)),corner);
  }ink=rgb(colors().text,alpha);accentInk=rgb(colors().accent,alpha);}
 #include "widget_faces.inl"
 #include "split_clock.inl"
 void repaintVisualizer(){
  dirty=true;
  if(settingsWindow&&IsWindowVisible(settingsWindow))InvalidateRect(settingsWindow,nullptr,FALSE);
  for(auto& widget:widgets)
   if(widget->kind==10&&widget->c&&IsWindowVisible(widget->h)&&!IsIconic(widget->h))drawVisualizerWidget(*widget);
 }
 #include "visualizer.inl"
 unsigned widgetMinute=~0u;
 bool mediaAnimating=false;
 bool desktopVisualizationActive=false;
 static constexpr UINT_PTR modalAlarmTimer=2;
 void checkTimerCompletion(){
  const auto now=clockNow();
  const bool focusDone=focusClock.complete(now,configuredDuration(0));
  const bool timerDone=timerClock.complete(now,configuredDuration(1));
  if(focusDone||timerDone)showShellAlert(focusDone&&timerDone?L"Focus and countdown finished":focusDone?L"Focus timer finished":L"Countdown finished");
  checkAlarms();
 }
 unsigned nextFrameDelay(){
  if(fullMusic&&mediaAnimating&&!drag)return 33;
  if(desktopVisualizationActive&&!mediaAnimating&&!drag&&morphElapsed>=1&&!dirty)return visualStyle==0||visualStyle==4?15:33;
  if(hidden||manualHidden||hideForFileTransfer)return di::frameDelayMs(true,false,false);
  const bool visible=IsWindowVisible(hwnd)!=FALSE;
  const bool active=drag||pendingTransfer||fileMarquee||morphElapsed<1||finishMorph||
   (visible&&(dirty||mediaAnimating||std::abs(carouselShift)>.01f||std::abs(scroll-wantedScroll)>.15f));
  return di::frameDelayMs(!visible,expanded||navOnly,active);
 }
 void timer(){
  const auto now=std::chrono::steady_clock::now();
  cadence.advance(static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(now-cadenceStart).count()));
  recorder.poll();
  if(handoffPending&&!recorder.running()){handoffPending=false;PostMessageW(hwnd,WM_CLOSE,0,0);return;}
  pollVideo();pollFrame();syncAwake();
  if((expanded&&page==3)||(settingsWindow&&settingsGroup==WallpaperSettings&&IsWindowVisible(settingsWindow)))
   syncWallpaperVolume();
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
  finishColorSample();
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
  if(shellAlertUntil>0&&clockNow()>=shellAlertUntil){shellAlertUntil=0;refreshIdleGeometry();dirty=true;}
  if(second){
   if(notificationSide&&IsWindowVisible(notificationSide))InvalidateRect(notificationSide,nullptr,FALSE);
   if(settingsWindow&&IsWindowVisible(settingsWindow)&&
      (settingsGroup==UpdateSettings||(settingsGroup==WidgetSettings&&widgetEditing&&widgetSelected==10)))
    InvalidateRect(settingsWindow,nullptr,FALSE);
  }
  if(!expanded&&!navOnly&&activities.primary(clockNow())==di::Charging&&clockNow()<activities.until)dirty=true;
  if(expanded&&page==8&&cadence.crossed(15))dirty=true;
  if(expanded&&page==8&&cadence.crossed(120))controlService.refreshBrightness();
  if(expanded&&page==8&&widgetPass)controlService.pollWifiChanges();
  if(expanded&&page==8&&cadence.crossed(180)){controlService.scanWifi(false);if(controlView==2)controlService.scanBt();}

  if(second){
   const bool hadCpuSample=oldTotal!=0;sampleCpu();if(hadCpuSample&&oldTotal){dashboardCpuHistory.push_back(cpuLoad);if(dashboardCpuHistory.size()>60)dashboardCpuHistory.erase(dashboardCpuHistory.begin());}
   if(musicPrefs.adaptive){
    auto m=media.get();if(lastPalette!=m.art){lastPalette=m.art;palette(m.art);}
   }
   if(expanded||navOnly||minuteChanged)dirty=true;
  }
  if(widgetPass||second){
   const bool desktop=desktopVisible();
   const bool restoreDesktop=desktop&&!desktopWidgetsWereFront;
   const bool leavingDesktop=!desktop&&desktopWidgetsWereFront;
   if(restoreDesktop)widgetRestackUntil=clockNow()+1.25;
   const bool verifyStack=!widgets.empty()&&(second||(desktop&&clockNow()<widgetRestackUntil));
   const HWND host=verifyStack?desktopIconHost():nullptr;
   desktopWidgetsWereFront=desktop;
   const bool full=fullscreen();hidden=!immersiveMusic()&&autoHide&&!paletteFullscreenOverride&&!recorder.running()&&!selection.window&&full;
   const auto fullscreenMonitor=widgets.empty()?nullptr:widgetFullscreenMonitor(GetForegroundWindow());
   const auto coveredMonitor=fullMusic?MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST):fullscreenMonitor;
   for(auto& a:widgets){
    const bool show=!coveredMonitor||MonitorFromWindow(a->h,MONITOR_DEFAULTTONEAREST)!=coveredMonitor;
    const bool was=IsWindowVisible(a->h)!=FALSE;
    const bool minimized=IsIconic(a->h)!=FALSE;
    const bool obscured=show&&host&&desktopAboveWidget(host,a->h);
    if(show&&(!was||minimized||restoreDesktop||leavingDesktop||obscured)){
     if(IsIconic(a->h)){
      WINDOWPLACEMENT placement{sizeof placement};
      if(GetWindowPlacement(a->h,&placement)){placement.showCmd=SW_SHOWNOACTIVATE;SetWindowPlacement(a->h,&placement);}
     }
     // HWND_TOP actually raises an ordinary window. HWND_NOTOPMOST on
     // an already ordinary window does not repair its Z order.
     const HWND anchor=desktop?HWND_TOP:desktopWidgetAnchor(a->h);
     const UINT flags=SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW|SWP_NOOWNERZORDER;
     drawWidget(*a);
    bool shown=SetWindowPos(a->h,anchor,0,0,0,0,flags)!=FALSE;
     if(!shown&&anchor!=HWND_NOTOPMOST)
      shown=SetWindowPos(a->h,HWND_NOTOPMOST,0,0,0,0,flags)!=FALSE;
     a->placed|=shown;
    }else if(!show&&was)ShowWindow(a->h,SW_HIDE);
    else if(show&&((a->kind==4&&plugged&&widgetPass&&animations&&!musicPrefs.reducedMotion)||
     (second&&a->kind!=10&&(a->kind>1||minuteChanged||(expanded&&page==4)||(settingsWindow&&IsWindowVisible(settingsWindow))))))
     drawWidget(*a);
   }
  }
  bool visible=updateVisibility();
  if(widgetPass&&notificationSide&&IsWindowVisible(notificationSide)){
   controlService.pollWifiChanges();
   if(cadence.crossed(180)){controlService.scanWifi(false);controlService.scanBt();}
  }
  if(videoPosters.harvest()&&expanded&&page==3)dirty=true;
    if(cadence.crossed(180)){
    auto old=glassPath;refreshGlass();
    if(old!=glassPath||wallpaperStamp!=currentWallpaperStamp()||wallpaperReadFailed)wallpaperChanged();
    refreshSystemMode();
   }
   bool mediaVisible=visible&&expanded&&(page==1||(page==0&&!dashboardPower&&dashboardFace==di::DashboardHome))&&!quickOpen;
   bool compactVisible=visible&&!expanded&&!navOnly&&di::musicActivity(activities.idlePrimary(clockNow()));bool playing=(mediaVisible||compactVisible)&&media.get().playing;
   bool gifVisible=mediaVisible&&page==1&&!hoverPlayer&&!immersiveMusic();
   if(gifVisible){auto m=media.get();gifChoice.update(gifPath,m.title+L"\n"+m.artist+L"\n"+m.album,[this](size_t n){return std::uniform_int_distribution<size_t>(0,n-1)(gifRng);});}
   gif.setRunning(gifVisible&&playing&&lyricMotion());
   bool animateCover=!musicPrefs.reducedMotion&&(fullMusic?lyricMotion()&&(edgeStyle||(fullBorder&&edgeGlow)||(!clockMusic&&!fullKaraoke&&!cdMusic&&musicPrefs.audioReactive)):(mediaVisible||compactVisible)&&musicPrefs.audioReactive);
   mediaAnimating=playing&&(lyricMotion()||animateCover);if(mediaAnimating)dirty=true;
   if(fullMusic&&hudPainted!=musicHudVisible())dirty=true;
   if(expanded&&page==1&&cadence.crossed(6)){
    auto notice=media.controlNotice();
    if(!notice.empty()){playerFeedback=std::move(notice);feedbackUntil=clockNow()+3.5;dirty=true;}
   }
   musicTick(visible,compactVisible);
   bool avatarVisible=visible&&expanded&&page==0&&!quickOpen&&!profileEditing&&dashboardFace!=di::DashboardTimers&&!dashboardPower&&(dashboardFace!=2||dashboardSystemStyle==0);
   avatarGif.setRunning(avatarVisible&&animations&&!musicPrefs.reducedMotion);
   if(avatarVisible&&avatarGif.due())dirty=true;
   if(visible&&expanded&&page==0){tickDashboardFlip();if(cadence.crossed(12))dirty=true;}
  const bool desktopVisualizer=std::any_of(widgets.begin(),widgets.end(),[](const auto& widget){
   return widget->kind==10&&IsWindowVisible(widget->h)&&!IsIconic(widget->h);
  });
  const bool activeAudio=desktopVisualizer&&media.get().playing;
  const bool editingVisual=widgetEditing&&widgetSelected==10&&((expanded&&page==4)||(settingsWindow&&IsWindowVisible(settingsWindow)&&settingsGroup==WidgetSettings));
  const bool spectrumWanted=(playing&&animateCover)||activeAudio;
  if(desktopVisualizer)refreshVisualOptions();
  const bool stringsActive=activeAudio&&(visualStyle==0||visualStyle==4);
  coverAudio.enableStrings(stringsActive);
  if(spectrumWanted&&cfg.num(L"musicOnly",0,0,1)){
   const auto track=media.get();
   coverAudio.setEnabled(track.playing&&!track.source.empty(),track.source);
  }else coverAudio.setEnabled(spectrumWanted);
  const float target=activeAudio||editingVisual?1.f:0.f;
  desktopVisualizationActive=desktopVisualizer&&(visualFade!=target||(activeAudio&&lyricMotion()));
  if(!desktopVisualizer){desktopBands.fill(0);lastSpectrumTick=0;visualFade=0;}
  else if(visualFade!=target||(target&&((activeAudio&&lyricMotion())||second||visualBrowseUntil>0))){
   const double tick=clockNow(),dt=lastSpectrumTick?std::clamp(tick-lastSpectrumTick,.001,.25):.015;
   const float step=lyricMotion()?float(dt*4):1.f;
   visualFade+=std::clamp(target-visualFade,-step,step);
   if(activeAudio){
    di::smoothBands(desktopBands,coverAudio.bands(),dt);
    if(stringsActive)stringMotion.advance(coverAudio.stringBands(),dt);
   }
   lastSpectrumTick=tick;
   for(auto& widget:widgets)if(widget->kind==10&&IsWindowVisible(widget->h))drawVisualizerWidget(*widget);
   if(!visualFade){lastSpectrumTick=0;desktopBands={};stringMotion={};}
  }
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
   if(playing&&lyricMotion()&&!fullMusic){constexpr float tau=2.f*std::numbers::pi_v<float>;coverRotation=std::fmod(coverRotation+static_cast<float>(dt)*tau/23.5f,tau);dirty=true;}
  }else coverBands.fill(0);
   if(lyricMotion()&&playing&&!fullMusic){phase=std::fmod(phase+(float)(speed*dt*.045),6.2831853f);dirty=true;}
   if(dirty&&(visible||morphElapsed<1||finishMorph)){dirty=false;draw();}}
 
 void tray(bool add){NOTIFYICONDATAW n{sizeof n};n.hWnd=hwnd;n.uID=1;n.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;n.uCallbackMessage=TRAY;n.hIcon=LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(101));if(!n.hIcon)n.hIcon=LoadIconW(nullptr,IDI_APPLICATION);wcscpy_s(n.szTip,L"DIsland · desktop shell");Shell_NotifyIconW(add?NIM_ADD:NIM_DELETE,&n);}
 void trayMenu(){HMENU m=CreatePopupMenu();AppendMenuW(m,MF_STRING,1,L"Open DIsland");AppendMenuW(m,MF_STRING,2,L"Wallpapers");AppendMenuW(m,MF_STRING,3,L"Widgets");AppendMenuW(m,MF_STRING,4,L"Settings");AppendMenuW(m,MF_STRING,7,L"Timers");AppendMenuW(m,MF_STRING,8,L"Controls");AppendMenuW(m,MF_STRING,6,recorder.running()?L"Stop recording":L"Start screen recording");AppendMenuW(m,MF_SEPARATOR,0,nullptr);AppendMenuW(m,MF_STRING,5,L"Exit");POINT p;GetCursorPos(&p);desktopVisible();SetForegroundWindow(hwnd);dialogOpen=true;int cmd=di::menuChoice(hwnd,m);dialogOpen=false;DestroyMenu(m);if(cmd==1)openDefault();if(cmd==2)navigate(3);if(cmd==3)navigate(4);if(cmd==4)navigate(6);if(cmd==6)toggleRecording();if(cmd==7)navigate(7);if(cmd==8)navigate(8);if(cmd==5)DestroyWindow(hwnd);}
  void wheel(int delta,POINT pt){
   ScreenToClient(hwnd,&pt);
   if(!sceneReady||!di::insideBounds(viewport(),pt.x,pt.y))return;
   pt.x-=originX();pt.y-=originY();float x=pt.x/scale(),y=pt.y/scale();
   if(fullMusic){revealMusicHud();if(!fullKaraoke)return;}
   if(drag||quickOpen||transitionMenu||recorderMenuOpen())return;if(expanded&&page==0&&!profileEditing&&(dashboardPower||dashboardFace==2)){wantedScroll=std::clamp(wantedScroll-delta/120.f*48.f,0.f,maxScroll);dirty=true;return;}if((karaokeOpen||(expanded&&page==1))&&insideFileRect(lyricArea,x,y)){
    auto m=media.get();const auto& lines=manualLyrics&&localTrack==m.title+L"\n"+m.artist?localLyrics:m.lines();if(!lines.empty()){if(clockNow()>=browseUntil)browseLine=std::max(0,di::lyricIndex(lines,m.now()));browseLine=std::clamp(browseLine+(delta>0?-1:1),0,int(lines.size())-1);browseUntil=clockNow()+3.;dirty=true;}return;}if(immersiveMusic())return;
   if(!expanded&&!navOnly){idleWheel+=delta;int n=idleWheel/WHEEL_DELTA;idleWheel%=WHEEL_DELTA;if(n){activities.cycle(n,clockNow());hoverSince=0;refreshIdleGeometry();dirty=true;}return;}if(navOnly||hoverPlayer)return;
  if(morphElapsed<1)return;
  auto contains=[&](D2D1_RECT_F r){return r.right>r.left&&r.bottom>r.top&&x>=r.left&&x<=r.right&&y>=r.top&&y<=r.bottom;};
   // Month scrolling belongs to the calendar card; everything else on the
   // Dashboard still scrolls the page.
  SlideHit* hovered=nullptr;for(auto it=sliders.rbegin();it!=sliders.rend();++it)if(it->wheel&&contains(it->r)){hovered=&*it;break;}
   const bool navArea=footerNavigation()?y>=targetH/scale()-footerHeight-2:x<(navLabels?119.f:60.f);
   const bool browse=page==3&&!navArea&&(maxScroll<=1.f||contains(wallpaperPreviewBounds));
   int route=di::wheelTarget(hovered!=nullptr,browse,!navArea&&maxScroll>1.f);
  if(route!=wheelRoute){wheelRemainder=0;wheelRoute=route;}wheelRemainder+=delta;int steps=wheelRemainder/WHEEL_DELTA;wheelRemainder%=WHEEL_DELTA;if(!steps)return;
  if(route==0){hovered->wheel(steps);}
  else if(route==1){for(int i=0;i<std::abs(steps);++i)step(steps>0?-1:1);}
  else if(route==2)wantedScroll=std::clamp(wantedScroll-steps*72.f,0.f,maxScroll);
   else navigate(relativeContentPanel(page,-steps));
  dirty=true;
 }
 LRESULT hitTest(POINT p){
   if(fullMusic)return HTCLIENT;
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
     if(insideFileRect(f.next,x,y)){pendingNav=[this]{navigate(relativeContentPanel(page,1));};return;}
     if(insideFileRect(f.strip,x,y)){
      const float shift=outgoingFooter?footerShift():0.f;
      const auto slot=static_cast<int>(std::floor((x-(f.strip.left+f.strip.right)/2)/f.cell-shift+.5f));
      if(insideFileRect(f.tab(slot+shift),x,y)){
       const int id=relativeContentPanel(page,slot);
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
 bool handoffPending=false;
 static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
  App*a=(App*)GetWindowLongPtrW(h,GWLP_USERDATA);
  if(m==WM_NCCREATE){a=(App*)((CREATESTRUCTW*)l)->lpCreateParams;SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)a);a->hwnd=h;a->navLabels=a->cfg.num(L"navLabels",1,0,1)!=0;}
  if(!a)return DefWindowProcW(h,m,w,l);
  try{
   if(m&&m==di::handoffMessage()){
    if(a->dialogOpen||a->setupBusy||a->noteDialog||!a->saveNote())return 2;
    if(a->fullMusic)a->setFullMusic(false);
    if(a->recorder.running())a->recorder.stop();
    a->handoffPending=true;
    return 1;
   }
   if(a->shellRestarted&&m==a->shellRestarted){
    if(a->playerChoice==1&&a->frame.child)a->startFrame(a->framePath);
    a->tray(true);return 0;
   }
   switch(m){
   case WM_NCHITTEST:return a->hitTest({GET_X_LPARAM(l),GET_Y_LPARAM(l)});
    case WM_ACTIVATE:if(LOWORD(w)==WA_INACTIVE){a->transitionMenu=false;if(a->fullMusic)a->setFullMusic(false);a->cancelFileMarquee();a->closeRecorderMenu();if(a->closeOutside&&!di::Popup::active&&!a->dialogOpen&&!a->drag&&!a->pendingTransfer&&!a->draggingTransfer&&(a->expanded||a->navOnly))a->collapse();}break;
    case release_update::completed:a->updates.finish();a->dirty=true;return 0;
    case WM_INPUT:a->keyboard(l);return DefWindowProcW(h,m,w,l);
    case WM_TIMER:if(w==117){if(a->cfg.num(L"wallMinutes",0,0,1440))a->randomWall();return 0;}if(w==release_update::timerId)a->updates.check(a->cfg,false);else if(w==modalAlarmTimer)a->checkTimerCompletion();else a->timer();return 0;
   case WM_ERASEBKGND:return 1;
   case WM_PAINT:{PAINTSTRUCT ps;BeginPaint(h,&ps);EndPaint(h,&ps);a->dirty=true;return 0;}
     case WM_MOUSEMOVE:{
      if(a->fullMusic&&(!a->pointerInside||a->pointer.x!=GET_X_LPARAM(l)||a->pointer.y!=GET_Y_LPARAM(l)))a->revealMusicHud();
      if(a->discSeeking){a->dragDisc((GET_X_LPARAM(l)-a->originX())/a->scale(),(GET_Y_LPARAM(l)-a->originY())/a->scale());return 0;}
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
      if(a->fullMusic)a->revealMusicHud();
      if(a->draggingTransfer)return 0;
      a->suppressTransferClick=false;a->dirty=true;
       if(a->transitionMenu||!a->sceneReady||a->morphElapsed<1||a->recorderMenuOpen())return 0;
     float x=(GET_X_LPARAM(l)-a->originX())/a->scale(),y=(GET_Y_LPARAM(l)-a->originY())/a->scale();
     if(a->dragDisc(x,y)){SetCapture(h);return 0;}
     if(a->beginFileMarquee({GET_X_LPARAM(l),GET_Y_LPARAM(l)},x,y))return 0;
    for(auto it=a->sliders.rbegin();it!=a->sliders.rend();++it){auto r=it->r;if(it->change&&a->validFocusRect(r)&&x>=r.left&&x<=r.right&&y>=r.top&&y<=r.bottom){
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
     case WM_CAPTURECHANGED:if(a->discSeeking){a->discSeeking=false;a->pendingSeek=-1;}a->cancelFileMarquee();if(a->pendingTransfer||a->pendingTransferClick)a->suppressTransferClick=true;a->pendingTransfer.reset();a->pendingTransferClick={};a->drag={};a->relativeDrag=false;a->pendingSeek=-1;a->dirty=true;return 0;
     case WM_LBUTTONDBLCLK:{float x=(GET_X_LPARAM(l)-a->originX())/a->scale(),y=(GET_Y_LPARAM(l)-a->originY())/a->scale();
     if(a->expanded&&a->page==12&&a->insideFileRect(a->fileViewport,x,y)){for(const auto& row:a->fileRows)if(a->insideFileRect(row.body,x,y)&&!a->insideFileRect(row.check,x,y)&&y<row.body.bottom-30.f){a->openTransferRow(row.clipboard,row.index);a->suppressTransferClick=true;return 0;}}
     if(!a->fullMusic&&a->expanded&&a->page==1&&a->insideFileRect(a->lyricArea,x,y)){a->seekAt=0;a->skipLyricUp=true;a->openKaraoke();return 0;}return SendMessageW(h,WM_LBUTTONDOWN,w,l);}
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
    if(a->discSeeking||a->drag){a->discSeeking=false;if(a->relativeDrag&&!a->dragMoved){auto r=a->dragRect;float x=(GET_X_LPARAM(l)-a->originX())/a->scale();a->drag(di::styledSliderValue(0,x-r.left,r.right-r.left));}
     if(a->pendingSeek>=0){auto m=a->media.get();a->media.command(3,m.duration*a->pendingSeek);a->pendingSeek=-1;}a->drag={};a->relativeDrag=false;ReleaseCapture();a->dirty=true;return 0;}
    a->focusIndex=-1;
     if(a->morphElapsed<1){a->transitionNavClick(GET_X_LPARAM(l),GET_Y_LPARAM(l));return 0;}
     if(!a->sceneReady)return 0;
    float x=(GET_X_LPARAM(l)-a->originX())/a->scale(),y=(GET_Y_LPARAM(l)-a->originY())/a->scale();
    if(a->expanded&&a->page==1&&a->insideFileRect(a->lyricArea,x,y)){for(auto& row:a->lyricRows)if(a->insideFileRect(row.first,x,y)){auto m=a->media.get();a->pendingTrack=m.title+L"\n"+m.artist;a->seekTime=row.second;a->seekAt=a->clockNow()+GetDoubleClickTime()/1000.;break;}return 0;}
    if(a->transitionMenu){
     auto r=a->transitionPopup;
     if(r.bottom>r.top&&a->insideFileRect(r,x,y))a->selectTransition(std::clamp(int(di::transitionCount*(y-r.top)/(r.bottom-r.top)),0,di::transitionCount-1));
     a->transitionMenu=false;a->dirty=true;return 0;
    }
    if(a->recorderMenuOpen()){a->recorderMenuClick(x,y);return 0;}
    for(auto it=a->hits.rbegin();it!=a->hits.rend();++it)if(x>=it->r.left&&x<=it->r.right&&y>=it->r.top&&y<=it->r.bottom){auto f=it->action;f();a->dirty=true;break;}
    return 0;}
    case WM_MBUTTONUP:if(!a->draggingTransfer&&!a->fileMarquee&&!a->expanded&&!a->navOnly)a->hideManual();return 0;
    case WM_RBUTTONUP:
     if(a->expanded&&a->page==3&&!a->quickOpen&&!a->draggingTransfer){
      bool over=a->insideFileRect(a->transitionAnchor,(GET_X_LPARAM(l)-a->originX())/a->scale(),(GET_Y_LPARAM(l)-a->originY())/a->scale());
      a->transitionMenu=over&&!a->transitionMenu;a->dirty=true;return 0;
     }
     if(a->awakeContext(GET_X_LPARAM(l),GET_Y_LPARAM(l)))return 0;if(!a->draggingTransfer){if(a->expanded&&a->page==0&&!a->quickOpen&&!a->hoverPlayer&&!a->navOnly){if(a->dashboardPower||a->dashboardFace==2)a->dashboardReturn();else if(!a->taskContextAt(GET_X_LPARAM(l),GET_Y_LPARAM(l)))a->dashboardContextMenu();}else if(!a->expanded&&!a->navOnly&&!a->fileMarquee)a->showNavigation();}return 0;
    case WM_MOUSEWHEEL:if(!a->fileMarquee&&!a->draggingTransfer)a->wheel(GET_WHEEL_DELTA_WPARAM(w),POINT{GET_X_LPARAM(l),GET_Y_LPARAM(l)});return 0;
    case WM_CHAR:
     if(a->quickOpen){a->actionChar(w);return 0;}
     if(a->editingTransferSearch){a->transferSearchChar(w);return 0;}
    if(a->commitEdit){if(w==13){a->endEdit(true,true);}else if(w==8){if(a->editAll)a->editBuffer.clear();else if(!a->editBuffer.empty())a->editBuffer.pop_back();a->editAll=false;}else if(w==22){if(OpenClipboard(h)){auto hh=GetClipboardData(CF_UNICODETEXT);if(hh){auto p=(const wchar_t*)GlobalLock(hh);if(p){if(a->editAll)a->editBuffer.clear();a->editBuffer.append(p, std::min<size_t>(wcsnlen_s(p,GlobalSize(hh)/sizeof(wchar_t)),1024));GlobalUnlock(hh);}}CloseClipboard();}a->editAll=false;}else if(w>=32&&a->editBuffer.size()<1024){if(a->editAll)a->editBuffer.clear();a->editAll=false;a->editBuffer+=(wchar_t)w;}a->dirty=true;return 0;}
    break;
      case WM_KEYDOWN:{
      if(a->transitionMenu){if(w==VK_ESCAPE){a->transitionMenu=false;a->dirty=true;}return 0;}
      if(a->fullMusic){a->fullMusicKey(w,(l&(1u<<30))!=0);return 0;}
      if(w==VK_F11&&a->page==1&&a->expanded&&!a->quickOpen&&!a->commitEdit){
       if(!(l&(1u<<30)))a->setFullMusic(true);return 0;
      }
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
       const int next=a->relativeContentPanel(a->pendingKeyboardPage.value_or(a->page),direction);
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
    case wallpaper::done:
     if(a->wallEngine.latest(w)){
      a->status=l==2?L"Transition preview complete":l?L"Wallpaper applied":L"Wallpaper or preview failed";
      if(l==1)a->wallpaperChanged();a->dirty=true;
     }
     return 0;
    case WM_HOTKEY:if(w==117){a->randomWall();return 0;}if(a->setupBusy||di::Popup::active)return 0;if(w==5){a->toggleNotes();return 0;}if(w==4){a->toggleCalculator();return 0;}if(a->immersiveMusic())return 0;
     if(a->draggingTransfer||a->fileMarquee)return 0;
     if(w>=10&&w<=12&&static_cast<int>(w)-10==a->registeredPalette){
      if(a->quickOpen)a->finishQuickActions();else a->startQuickActions(true);return 0;
     }
    if(w==1){if(a->manualHidden)a->openDefault();else if(a->expanded||a->navOnly)a->hideManual();else a->openDefault();}
    else if(w==2)a->navigate(3);else if(w==3)a->toggleRecording();return 0;
   case WM_DPICHANGED:a->sceneReady=false;a->geometry();a->dirty=true;return 0;
     case WM_DISPLAYCHANGE:a->wallEngine.displayChanged();a->hideSnapGuides();a->geometry();a->dirty=true;return 0;
     case WM_THEMECHANGED:a->refreshSystemMode();break;
     case WM_SYSCOLORCHANGE:a->refreshSystemMode();if(a->glassPath.empty())a->wallpaperChanged();break;
     case WM_SETTINGCHANGE:a->refreshSystemMode();if(w==SPI_SETDESKWALLPAPER)a->wallpaperChanged();else if(w==SPI_SETWORKAREA){a->geometry();a->dirty=true;}break;
    case WM_DROPFILES:a->dropFiles(reinterpret_cast<HDROP>(w));return 0;
   case WM_CLIPBOARDUPDATE:a->clipboard();return 0;
   case WM_APP+4:a->toggleWidget((int)w);return 0;
   case TRAY:if(l==WM_RBUTTONUP)a->trayMenu();else if(l==WM_LBUTTONUP)a->openDefault();return 0;
   case WM_CLOSE:if(a->setupBusy||di::Popup::active||!a->saveNote())return 0;if(a->fullMusic){a->setFullMusic(false);return 0;}DestroyWindow(h);return 0;
    case WM_DESTROY:a->wallEngine.cancel();KillTimer(h,117);UnregisterHotKey(h,117);SetThreadExecutionState(ES_CONTINUOUS);a->destroyNotes();if(a->calcRegistered)UnregisterHotKey(h,4);if(a->calcWindow)DestroyWindow(a->calcWindow);if(a->calcInputFont)DeleteObject(a->calcInputFont);a->recorder.stop();if(a->settingsWindow)DestroyWindow(a->settingsWindow);if(a->notificationSide)DestroyWindow(a->notificationSide);a->destroySnapGuides();KillTimer(h,1);UnregisterHotKey(h,1);UnregisterHotKey(h,2);UnregisterHotKey(h,3);if(a->registeredPalette>=0)UnregisterHotKey(h,10+a->registeredPalette);RemoveClipboardFormatListener(h);a->tray(false);PostQuitMessage(0);return 0;
  }}catch(const std::exception& e){a->status=utf8(e.what());a->dirty=false;OutputDebugStringW(a->status.c_str());}
  return DefWindowProcW(h,m,w,l);
 }
 int run(){HINSTANCE h=GetModuleHandleW(nullptr);WNDCLASSW w{};w.style=CS_DBLCLKS;w.hInstance=h;w.hCursor=LoadCursorW(nullptr,IDC_ARROW);w.hIcon=LoadIconW(h,MAKEINTRESOURCEW(101));w.lpfnWndProc=proc;w.lpszClassName=L"DIslandMain";RegisterClassW(&w);w.lpfnWndProc=widgetProc;w.lpszClassName=L"DIslandWidget";RegisterClassW(&w);hwnd=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_NOREDIRECTIONBITMAP,L"DIslandMain",L"DIsland",WS_POPUP,0,0,300,52,nullptr,nullptr,h,this);if(!hwnd)throw std::runtime_error("Failed to create island window");geometry();cv=std::make_unique<Canvas>(gfx,hwnd);desktopVisible();syncWidgets();tray(true);DragAcceptFiles(hwnd,TRUE);AddClipboardFormatListener(hwnd);RAWINPUTDEVICE keyboardDevice{1,6,RIDEV_INPUTSINK,hwnd};if(!RegisterRawInputDevices(&keyboardDevice,1,sizeof keyboardDevice))status=L"Ctrl tap unavailable";if(!RegisterHotKey(hwnd,1,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,VK_SPACE))status=L"Ctrl+Alt+Space already in use";if(!RegisterHotKey(hwnd,2,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'W'))status=L"Ctrl+Alt+W already in use";if(!RegisterHotKey(hwnd,3,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'R'))status=L"Ctrl+Alt+R already in use";
   registerCalculator();registerNotes();loadPlayers();
   scheduleWallpaper();
  if(!RegisterHotKey(hwnd,117,MOD_CONTROL|MOD_ALT|MOD_SHIFT|MOD_NOREPEAT,'W'))status=L"Ctrl+Alt+Shift+W already in use";
  paletteChoice=cfg.num(L"paletteShortcut",0,0,3);registerPaletteShortcut(paletteChoice,false);
   hidden=autoHide&&fullscreen();updateVisibility();
   if(signIn==di::StartupState::Conflict&&di::migrateStartup(signInFolder,signInExecutable)){
    signIn=di::startupState(signInFolder,signInExecutable);startupStatus=L"Startup shortcut updated";
   }
   updates.init(hwnd,cfg);
   offerFonts(true);
  // Pump input first. Use near deadlines for animation and slower deadlines
  // for static panels, without tying service polling to rendered frames.
 HANDLE frameTimer=CreateWaitableTimerExW(nullptr,nullptr,CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,TIMER_ALL_ACCESS);
  using clk=std::chrono::steady_clock;auto next=clk::now();MSG msg{};bool running=true;
 while(running){
   while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){if(msg.message==WM_QUIT){running=false;break;}if(noteInput(msg)||calculatorInput(msg))continue;TranslateMessage(&msg);DispatchMessageW(&msg);}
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
 HANDLE mutex=di::acquireLaunch(L"Local\\DIsland-single-instance",L"DIslandMain");
 if(!mutex)return 0;
 SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
 HRESULT h=OleInitialize(nullptr);int result=1;
 if(SUCCEEDED(h)){
  try{App app;app.loadReleaseSettings();result=app.run();}
  catch(const std::exception& e){di::notice(nullptr,utf8(e.what()).c_str(),L"DIsland startup failure",MB_OK|MB_ICONERROR);}
  OleUninitialize();
 }
 CloseHandle(mutex);return result;
}
