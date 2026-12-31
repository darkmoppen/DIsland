#pragma once
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>
#include <sstream>
#include <cwctype>
#include <optional>
namespace di {
inline constexpr int compactMusicWidth=265;
inline int compactMusicHeight(int units){return int(std::lround(units*.69));}
struct CtrlTap {
 unsigned candidate=0, started=0;
 bool event(unsigned key,bool ctrl,bool down,bool alone,unsigned now){
  bool fire=!down&&key==candidate&&candidate&&now-started<=300;
  candidate=down&&ctrl&&alone&&!candidate?key:0;
  started=now;
  return fire;
 }
};
namespace fs=std::filesystem;
inline double clamp(double v,double a,double b){return std::clamp(v,a,b);}
inline std::wstring lower(std::wstring s){for(auto &c:s)c=std::towlower(c);return s;}
inline bool image(const fs::path& p){auto e=lower(p.extension().wstring());return e==L".jpg"||e==L".jpeg"||e==L".png"||e==L".bmp"||e==L".webp"||e==L".tif"||e==L".tiff";}
inline bool video(const fs::path& p){auto e=lower(p.extension().wstring());return e==L".mp4"||e==L".mkv"||e==L".webm"||e==L".mov"||e==L".wmv";}
using Library=std::map<std::wstring,std::vector<fs::path>>;
inline Library scan(const fs::path& root){Library out;std::error_code ec;if(root.empty()||!fs::is_directory(root,ec))return out;fs::recursive_directory_iterator i(root,fs::directory_options::skip_permission_denied,ec),end;while(i!=end&&!ec){auto p=i->path();std::error_code st;if(i->is_symlink(st)&&i->is_directory(st))i.disable_recursion_pending();if(i->is_regular_file(st)&&(image(p)||video(p))){auto rel=p.parent_path().lexically_relative(root).wstring();out[rel==L"."||rel.empty()?L"(Root)":rel].push_back(p);}i.increment(ec);}for(auto& [k,v]:out)std::sort(v.begin(),v.end(),[](auto&a,auto&b){return lower(a.filename().wstring())<lower(b.filename().wstring());});return out;}
#include "lyric_words.inl"
inline int lyricIndex(const std::vector<Line>& a,double sec){return int(std::upper_bound(a.begin(),a.end(),sec,[](double x,const Line& y){return x<y.sec;})-a.begin())-1;}
inline double wave(double x,double progress,double amplitude,double wavelength,double phase){if(wavelength<=0||progress<=0)return 0;double taper=std::clamp(std::min(x,progress-x)/8.,0.,1.);return amplitude*taper*std::sin(x*6.283185307179586/wavelength)*(.68+.32*std::cos(phase));}
inline std::wstring bytes(unsigned long long n){const wchar_t* units[]={L"B",L"KB",L"MB",L"GB",L"TB"};double d=double(n);int i=0;while(d>=1024&&i<4){d/=1024;++i;}wchar_t buf[64];std::swprintf(buf,64,L"%.1f %ls",d,units[i]);return buf;}
// UI geometry and timing are platform-neutral so they can be tested without Win32.
struct PanelSize { int w,h; };
inline int normalizeLayout(int old){return old==1?1:0;}
inline int normalizeStyle(int old){return old==0||old==1?0:std::clamp(old,2,4);}
// Stable IDs; retired Stats (10) is never navigable.
inline constexpr int visiblePanelOrder[]={0,1,8,12,13,3,4,6};
constexpr int canonicalPanel(int id){switch(id){case 2:return 1;case 5:return 8;case 7:case 9:case 10:case 14:return 0;case 11:return 12;default:return id;}}
// Layout of one picker page. Balance each row rather than leaving an orphan.
constexpr int pickerRows(int n){return n<=4?1:n<=16?2:3;}
constexpr int pickerColumns(int n,int row){const int rows=pickerRows(n);return n/rows+(row<n%rows);}
inline int nextVisiblePanel(int current,int delta){
 constexpr int count=sizeof(visiblePanelOrder)/sizeof(*visiblePanelOrder);
 int i=0;for(int k=0;k<count;++k)if(visiblePanelOrder[k]==canonicalPanel(current)){i=k;break;}
 return visiblePanelOrder[((i+delta%count)%count+count)%count];
}
inline std::vector<int> panelFavorites(const std::vector<int>& chosen){
 std::vector<int> result;
 for(int old:chosen){int page=canonicalPanel(old);if(result.size()<5&&std::find(std::begin(visiblePanelOrder),std::end(visiblePanelOrder),page)!=std::end(visiblePanelOrder)&&
    std::find(result.begin(),result.end(),page)==result.end())result.push_back(page);}
 for(int page:visiblePanelOrder)if(std::find(result.begin(),result.end(),page)==result.end())result.push_back(page);
 return result;
}
inline int relativePanel(const std::vector<int>& order,int current,int offset){
 if(order.empty())return current;
 const int count=static_cast<int>(order.size());
 const auto found=std::find(order.begin(),order.end(),canonicalPanel(current));
 const int index=found==order.end()?0:static_cast<int>(found-order.begin());
 return order[(index+offset%count+count)%count];
}
inline bool actionMatches(std::wstring name,std::wstring query){
 if(query.empty()||query.find_first_not_of(L" \t")==std::wstring::npos)return false;
 for(auto& c:name)c=std::towlower(c);
 for(auto& c:query)c=std::towlower(c);
 return name.find(query)!=std::wstring::npos;
}
struct PanelFade{float oldOpacity,newOpacity;};
inline float styledSliderTravel(float width){return std::max(0.f,width-8.f);}
inline float styledSliderValue(float prior,float delta,float width){
 return width>0?std::clamp(prior+delta/width,0.f,1.f):std::clamp(prior,0.f,1.f);
}
inline float anchoredMenuTop(float triggerTop,float triggerBottom,float menuH,float top,float bottom){
 const float limit=std::max(top,bottom-menuH);
 if(triggerBottom+4+menuH<=bottom)return std::max(top,triggerBottom+4);
 return std::clamp(triggerTop-4-menuH,top,limit);
}
inline int recorderMenuRowAt(float y,float menuTop,float height,int count,float shownTop,float shownBottom){
 if(height<=0||y<shownTop||y>=shownBottom||y<menuTop+4||y>=menuTop+4+height*count)return -1;
 return static_cast<int>((y-menuTop-4)/height);
}
inline bool intentionalMenuActivation(bool repeated){return !repeated;}
inline bool outgoingNavAt(double progress,bool incomingReady){return !incomingReady||progress<.5;}
inline double easingBezier(double p,double x1,double y1,double x2,double y2){
 if(p<=0||p>=1)return std::clamp(p,0.,1.);
 auto axis=[](double t,double a,double b){double o=1-t;return 3*o*o*t*a+3*o*t*t*b+t*t*t;};
 double low=0,high=1;
 for(int i=0;i<20;++i){double mid=(low+high)/2;if(axis(mid,x1,x2)<p)low=mid;else high=mid;}
 return axis((low+high)/2,y1,y2);
}
inline double caelestiaSpatial(double p){return easingBezier(p,.38,1.21,.22,1);}
inline double caelestiaEffect(double p){return easingBezier(p,.34,.8,.34,1);}
struct PanelSlide{float outgoing,incoming;};
inline PanelSlide panelSlide(double p,int direction){
 float distance=static_cast<float>(direction)*38.f,q=static_cast<float>(caelestiaSpatial(p));
 return {-distance*q,distance*(1.f-q)};
}
inline PanelFade panelFade(double t){
 return {static_cast<float>(std::clamp((.5-t)*10.,0.,1.)),static_cast<float>(std::clamp((t-.5)*10.,0.,1.))};
}
struct CaptureBounds{
 int left,top,right,bottom;
 constexpr bool valid()const{return right-left>=2&&bottom-top>=2;}
};
// Edge IDs follow the visualizer controls: bottom, top, left, right.
// Coordinates are physical pixels in the monitor's (possibly negative) work area.
inline std::pair<float,float> rotationComponents(int angle){
 float radians=(angle%360)*.01745329252f;
 auto clean=[](float x){return std::abs(x)<.000001f?0.f:x;};
 return {clean(std::cos(radians)),clean(std::sin(radians))};
}
inline std::pair<int,int> rotatedBounds(int w,int h,int angle){
 auto [c,s]=rotationComponents(angle);
 return {int(std::ceil(w*std::abs(c)+h*std::abs(s))),int(std::ceil(w*std::abs(s)+h*std::abs(c)))};
}
inline constexpr const wchar_t* transitionNames[]={L"Off",L"Circular Reveal",L"Sea Wave Wash",L"Circle Enclosing",L"Tilted Sliders",L"Random",L"Fade",L"Directional Wipe",L"Angled Wipe",L"Ripple",L"Pixel Dissolve"};
inline constexpr const wchar_t* transitionShortNames[]={L"Off",L"Reveal",L"Wave",L"Enclose",L"Sliders",L"Random",L"Fade",L"Wipe",L"Angled",L"Ripple",L"Dissolve"};
inline constexpr int transitionCount=int(std::size(transitionNames));
inline int nextTransition(int id){return (id+1)%int(std::size(transitionNames));}
inline CaptureBounds widgetPlacement(CaptureBounds area,int x,int y,int length,int depth,int edge,bool docked){
 const bool vertical=edge>=2;
 const int w=std::min(area.right-area.left,vertical?depth:docked?area.right-area.left:length);
 const int h=std::min(area.bottom-area.top,vertical?(docked?area.bottom-area.top:length):depth);
 if(docked){
  x=edge==3?area.right-w:area.left;
  y=edge==0?area.bottom-h:area.top;
 }
 x=std::clamp(x,area.left,area.right-w);
 y=std::clamp(y,area.top,area.bottom-h);
 return {x,y,x+w,y+h};
}
inline bool widgetFullscreenCovers(CaptureBounds window,CaptureBounds monitor,bool framed){
 return !framed&&window.valid()&&monitor.valid()&&window.left<=monitor.left&&window.top<=monitor.top&&
   window.right>=monitor.right&&window.bottom>=monitor.bottom;
}
inline CaptureBounds anchoredBounds(CaptureBounds area,int width,int height,int gap,bool bottom){
 int x=area.left+(area.right-area.left-width)/2;
 int y=bottom?area.bottom-height-gap:area.top+gap;
 x=std::clamp(x,area.left,std::max(area.left,area.right-width));
 y=std::clamp(y,area.top,std::max(area.top,area.bottom-height));
 return {x,y,x+width,y+height};
}
inline CaptureBounds centeredPanelBounds(CaptureBounds work,int width,int height){
 const int x=work.left+std::max(0,work.right-work.left-width)/2;
 const int y=work.top+std::max(0,work.bottom-work.top-height)/2;
 return {x,y,x+width,y+height};
}
inline constexpr bool insideBounds(CaptureBounds area,int x,int y){
 return x>=area.left&&x<area.right&&y>=area.top&&y<area.bottom;
}
struct HoverReveal{
 double until=-1;
 bool update(bool enabled,bool keepOpen,bool blocked,bool pointerOver,double now){
  if(blocked||!enabled||keepOpen){until=-1;return !blocked;}
  if(pointerOver){until=now+.18;return true;}
  return now<until;
 }
};
inline CaptureBounds captureBounds(CaptureBounds drag,CaptureBounds monitor){
 int left=std::max(std::min(drag.left,drag.right),monitor.left),top=std::max(std::min(drag.top,drag.bottom),monitor.top);
 int width=std::max(0,std::min(std::max(drag.left,drag.right),monitor.right)-left)&~1;
 int height=std::max(0,std::min(std::max(drag.top,drag.bottom),monitor.bottom)-top)&~1;
 return {left,top,left+width,top+height};
}
inline constexpr bool recordRegion(int mode){return mode==2||mode==3;}
inline constexpr bool recordAudio(int mode){return mode==1||mode==3;}
// 0 slider, 1 carousel, 2 overflowing content, 3 panel navigation.
inline int wheelTarget(bool slider,bool carousel,bool overflow){return slider?0:carousel?1:overflow?2:3;}
inline int wheelValue(int val,int lo,int hi,int steps){return (int)std::clamp((long long)val+(long long)steps*std::max(1,(hi-lo)/20),(long long)lo,(long long)hi);}
inline double smoothMorph(double x){x=clamp(x,0,1);return x*x*(3-2*x);}
inline int nextPowerMode(int current){return current>=0&&current<3?(current+1)%3:0;}
inline int initialPanel(bool playing){return playing?1:0;}
inline int sliderValue(float fraction,int lo,int hi){return lo+(int)std::lround((hi-lo)*clamp(fraction,0,1));}
inline PanelSize panelSize(int aw,int ah,int layout,int page,bool expanded,int userW=0,int userH=0,int gap=12,bool navTop=true,bool labels=false,bool navOnly=false,bool editing=false){
  (void)layout;(void)editing;page=canonicalPanel(std::clamp(page,0,14));const int widths[]={820,1028,490,800,470,470,490,460,520,720,490,490,550,540,470};const int heights[]={490,376,450,390,470,475,480,400,480,350,460,400,485,435,235};
 int w=expanded?widths[page]+(!navTop&&page!=3?(labels?65:0):0):navOnly?std::min(800,16+104*pickerColumns(std::min(24,int(std::size(visiblePanelOrder))),0)):72;
 int h=expanded?heights[page]:navOnly?16+58*pickerRows(std::min(24,int(std::size(visiblePanelOrder))))+(std::size(visiblePanelOrder)>24?32:0):30;
 if(expanded&&page!=3){if(userW)w=std::max(380,userW);if(userH)h=std::max(navTop?260:290,userH);}
 return {std::max(1,std::min(w,aw-2*gap)),std::max(1,std::min(h,ah-2*gap))};
}
// Physical-pixel alignment: match the actual centered HWND position, even for odd monitor widths.
inline int centeredPixelOffset(int monitorWidth,int hostWidth,int childWidth){return (monitorWidth-childWidth)/2-(monitorWidth-hostWidth)/2;}
inline int transitionHeight(int a,int b,int gapA,int gapB){int g=std::min(gapA,gapB);return std::max(a+gapA-g,b+gapB-g);}
struct MediaLayout {float art,section,gif,details;bool wide;};
inline MediaLayout mediaLayout(float w,bool hasGif,bool visualizer){
 w=std::max(1.f,w);const bool wide=w>=620;float pad=visualizer?22.f:0.f;
 if(wide){float section=std::min(300.f,w*.30f),gif=hasGif?std::min(200.f,w*.23f):0.f;
 float art=std::min({200.f,section-pad*2,hasGif?gif:200.f});if(hasGif)gif=art;return {art,section,gif,w-section-(hasGif?gif+32.f:16.f)-16.f,true};}
 float art=std::max(20.f,std::min(110.f,(w-112.f-pad*2)/(hasGif?2.f:1.f)));return {art,art+pad,hasGif?art:0.f,std::max(20.f,w-art-pad-13.f-(hasGif?art+10.f:0.f)),false};
}
inline unsigned mixColor(unsigned a,unsigned b,double t){t=clamp(t,0,1);unsigned out=0;for(int shift=0;shift<=16;shift+=8){unsigned x=(a>>shift)&255,y=(b>>shift)&255;out|=(unsigned)std::lround(x*(1-t)+y*t)<<shift;}return out;}
// Shell surfaces (taskbar, tray, flyouts, Start, menus) take foreground when the user touches the tray.
// They must never count as "an application covered the desktop", or desktop widgets vanish.
inline bool shellSurfaceClass(const std::wstring& cls){
 static const wchar_t* k[]={L"Shell_TrayWnd",L"Shell_SecondaryTrayWnd",L"TrayNotifyWnd",L"NotifyIconOverflowWindow",L"TopLevelWindowForOverflowXamlIsland",L"XamlExplorerHostIslandWindow",L"Windows.UI.Core.CoreWindow",L"ControlCenterWindow",L"TaskListThumbnailWnd",L"TaskListOverlayWnd",L"MultitaskingViewFrame",L"ForegroundStaging",L"Shell_InputSwitchTopLevelWindow",L"#32768",L"SysShadow",L"tooltips_class32"};
 for(auto p:k)if(cls==p)return true;return false;}
inline bool shellSurface(const std::wstring& lowerExe,const std::wstring& cls){
 if(shellSurfaceClass(cls))return true;
 if(lowerExe==L"shellexperiencehost.exe"||lowerExe==L"startmenuexperiencehost.exe"||lowerExe==L"searchhost.exe"||lowerExe==L"searchapp.exe"||lowerExe==L"shellhost.exe"||lowerExe==L"textinputhost.exe")return true;
 // explorer.exe hosts the shell and ordinary folder windows; only folder windows are applications.
 if(lowerExe==L"explorer.exe")return cls!=L"CabinetWClass"&&cls!=L"ExploreWClass";
 return false;}
// Show immediately, hide only after the desktop has been covered for `need` consecutive polls.
struct AwayFilter{int away=0;bool visible=true;bool update(bool desktopContext,int need=3){if(desktopContext){away=0;visible=true;}else if(++away>=need)visible=false;return visible;}};
inline double ease(double x){x=clamp(x,0,1);return 1-std::pow(1-x,3);}
inline double transitionProgress(double seconds,int durationMs,int easing=2,double x1=.25,double y1=.1,double x2=.25,double y2=1){
 double t=std::clamp(seconds*1000/std::max(1,durationMs),0.,1.);
 if(t==0||t==1||!easing)return t;
 if(easing==1)return t*t*t;
 if(easing==2)return ease(t);
 if(easing==3)return t*t*(3-2*t);
 auto curve=[](double u,double a,double b){return u*(3*(1-u)*((1-u)*a+u*b)+u*u);};
 double lo=0,hi=1;
 for(int i=0;i<20;i++){double m=(lo+hi)/2;if(curve(m,x1,x2)<t)lo=m;else hi=m;}
 return curve((lo+hi)/2,y1,y2);
}

struct GifClock{
 using Clock=std::chrono::steady_clock;
 Clock::time_point deadline{};Clock::duration remaining{};bool running=false,armed=false;
 void reset(){*this={};}
 void setRunning(bool on,Clock::time_point now){
  if(on==running)return;
  if(armed){if(on)deadline=now+remaining;else remaining=std::max(Clock::duration::zero(),deadline-now);}
  running=on;
 }
 void arm(std::chrono::milliseconds delay,Clock::time_point now){armed=true;remaining=delay;deadline=now+delay;}
 bool due(Clock::time_point now)const{return running&&armed&&now>=deadline;}
};
inline double surfaceAlpha(int material,int opacity,bool expanded){double a=clamp(opacity/100.,.35,1.);if(expanded){if(material==4)return std::max(.76,a*.83);if(material==3)return std::max(.88,a*.90);return std::max(.93,a);}return material==3?a*.75:material==4?a*.83:a;}
inline double relativeLuminance(unsigned c){auto f=[](unsigned x){double v=x/255.;return v<=.04045?v/12.92:std::pow((v+.055)/1.055,2.4);};return .2126*f((c>>16)&255)+.7152*f((c>>8)&255)+.0722*f(c&255);}
inline unsigned contrastInk(unsigned c){return relativeLuminance(c)>.179?0x000000u:0xFFFFFFu;}
struct ClockRun {
 double accumulated=0, started=0; bool running=false;
 double elapsed(double now) const{return accumulated+(running?std::max(0.,now-started):0.);}
 void reset(){accumulated=started=0;running=false;}
 void toggle(double now,double duration){if(running){accumulated=elapsed(now);running=false;}else{if(duration>0&&accumulated>=duration)reset();started=now;running=true;}}
 bool complete(double now,double duration){if(running&&duration>0&&elapsed(now)>=duration){accumulated=duration;running=false;return true;}return false;}
};
struct CoverSlot{float x,w,h,skew;};
inline CoverSlot coverSlot(double p,float width,float height){double a=std::abs(p);double t=clamp(a,0,1);double central=width*.43,side=width*.105;double distance=(central+side)*.5+12;double pos=a<=1?distance*a:distance+(a-1)*(side+10);return {(float)std::copysign(pos,p),(float)(central+(side-central)*t),(float)(height*(1-.13*t)),(float)(-12*t)};}
}
