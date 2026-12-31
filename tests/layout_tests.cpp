// Portable bounds test. Run with assertions enabled and src on the include path.
// The canvas checks drawing coordinates. Pixel rendering and Windows input need the native audit.
#include "appearance.hpp"
#include "spectrum.hpp"
#include "music_words.hpp"
#include <cassert>
#include <functional>
#include <memory>
#include <iostream>
using WPARAM=int;
constexpr int VK_LEFT=1,VK_RIGHT=2,VK_ESCAPE=3,VK_F11=4,VK_TAB=5,VK_SPACE=6,MONITOR_DEFAULTTONEAREST=0;
struct MONITORINFO {unsigned sz; di::CaptureBounds rcMonitor;};
void GetMonitorInfoW(int,MONITORINFO* mi){mi->rcMonitor={0,0,1920,1080};}
int MonitorFromWindow(int,int){return 1;}
void SetForegroundWindow(int){}
void SetFocus(int){}
void ReleaseCapture(){}
std::wstring timefmt(const wchar_t* format){
 const std::wstring f=format;
 return f==L"tt"?L"PM":f==L"hh':'mm"?L"08:29":L"20:29";
}
std::wstring upper(std::wstring s){for(auto& ch:s)ch=std::towupper(ch);return s;}
std::wstring datefmt(const wchar_t* format){
 const std::wstring f=format;
 return f==L"d"?L"30":f==L"MMMM"?L"July":L"Thursday";
}
struct D2D1_RECT_F{float left,top,right,bottom;bool operator==(const D2D1_RECT_F&)const=default;};
D2D1_RECT_F rect(float x,float y,float w,float h){return {x,y,x+w,y+h};}
struct Color {unsigned color=0;float a=1;};
Color rgb(unsigned v,float a=1){return {v,a};}
struct Canvas{
 void endVisualizer(){}
 float w=0,h=0;bool capture=false;std::vector<D2D1_RECT_F> draws;
 void verify(D2D1_RECT_F r){
  if(capture)draws.push_back(r);
  assert(std::isfinite(r.left+r.top+r.right+r.bottom));
  assert(r.left>=-3&&r.top>=-3&&r.right<=w+3&&r.bottom<=h+3);
  assert(r.right>=r.left&&r.bottom>=r.top);
 }
 std::vector<std::pair<D2D1_RECT_F,Color>> fills;
 void fill(D2D1_RECT_F r,Color color,float=0){if(capture)fills.push_back({r,color});verify(r);}
 void outline(D2D1_RECT_F r,Color,float,float){verify(r);}
 void dot(float x,float y,float,Color){verify(rect(x,y,0,0));}
 void line(float x,float y,float u,float v,Color,float){verify(rect(x,y,0,0));verify(rect(u,v,0,0));}
 struct Label{std::wstring value;D2D1_RECT_F r;float size;bool wrap,centered;};
 std::vector<Label> labels;
 void text(const std::wstring& value,D2D1_RECT_F r,float size,Color,bool=false,bool centered=false,const std::wstring& =L"",float=0,bool wrap=false){
  if(capture)labels.push_back({value,r,size,wrap,centered});
  verify(r);
 }
 float lyricWidth(const std::wstring& value,float size){return float(value.size())*size*.52f;}
 float lastShadow=0;
 void lyricText(const std::wstring& v,D2D1_RECT_F r,float size,Color ink,bool bold,bool center,bool wrap,float shadow){
  lastShadow=shadow;text(v,r,size,ink,bold,center,L"Segoe UI",0,wrap);
 }
 void fittedLine(const std::wstring&,D2D1_RECT_F r,float,Color,const std::wstring&){verify(r);}
 void discPicture(const std::wstring&,float x,float y,float r,float){verify(rect(x-r,y-r,2*r,2*r));}
 void picture(const std::wstring&,D2D1_RECT_F r,float){verify(r);}
 bool glass(const std::wstring&,D2D1_RECT_F r,float,float){verify(r);return true;}
 void end(){}
};
struct MediaState{
 std::wstring title=L"Test",artist=L"Artist",art=L"Art",plain;
 std::shared_ptr<const std::vector<di::Line>> timed;
 double duration=50,pos=0;bool playing=true;
 double now()const{return pos;}
};
struct Widget{Canvas* c;int kind=10;};
struct App {
 struct Hit{D2D1_RECT_F r;std::function<void()> action;int stub;bool a,b;std::wstring hint;};
 struct Slide {D2D1_RECT_F r;std::function<void(float)> change;std::function<void(int)> wheel;};
 std::vector<Hit> hits;std::vector<Slide> sliders;
 int hwnd=1,focusIndex=-1,page=1,material=5,opacity=96;
 bool expanded=true,dirty=true,sceneReady=false,quickOpen=false,karaokeOpen=false,hoverPlayer=false,relativeDrag=false,motion=true;
 std::function<void(float)> drag;
 D2D1_RECT_F lyricArea{};std::vector<int> lyricRows;double seekAt=0,browseUntil=0,stamp=0;
 std::wstring glassPath;
 float pendingSeek=-1;
 struct Config{unsigned long long revision=1;std::map<std::wstring,int> p;int num(const wchar_t*k,int d,int,int){return p.count(k)?p.at(k):d;}void put(const wchar_t*k,int v){revision++;p[k]=v;}}cfg;
 struct{MediaState m;MediaState get(){return m;}void command(int,double=0){}}media;
 double clockNow(){return stamp;}
 bool lyricMotion(){return motion;}
 void geometry(){}
 void icon(Canvas&,int,D2D1_RECT_F,Color){}
 bool hover(D2D1_RECT_F){return false;}
 std::vector<di::Line> localLyrics;
 const auto& desktopLyrics(const MediaState& m){return m.timed?*m.timed:localLyrics;}
 bool bright=false;
 bool light(){return bright;}
 di::AppearancePalette colors(){return di::appearancePalette(material,0x113366,bright);}
 float surfaceAlpha(){return .8f;}
 di::SpectrumBands desktopBands{},coverBands{};
 float lyricPosition=-1;
 void lyricViewport(Canvas& c,D2D1_RECT_F r,const MediaState&,const std::vector<di::Line>&){c.verify(r);}
 void ring(Canvas& c,float x,float y,float r,float q,Color,float){assert(q>=0&&q<=1);c.verify(rect(x-r,y-r,2*r,2*r));}
 void beginWidgetSurface(Widget&,Canvas& c,float& w,float& h,float& a,Color&,Color&){w=c.w;h=c.h;a=1;}

// Simulate the Windows RPC header macro that previously broke the x64 build.
#define small char
#include "surfaces.inl"
 di::ColorMode colorMode=di::WallpaperMode;
 bool wallpaperReadFailed=false;
 std::optional<unsigned> wallpaperSeed=0x88aadd;
 void selectMaterial(int value){material=value;}
 void selectColorMode(di::ColorMode value){colorMode=value;}
 void section(Canvas&,float,float& y,float,const std::wstring&){y+=26;}
 void buttonSurface(Canvas& c,D2D1_RECT_F r,bool){c.verify(r);}
 Color buttonInk(){return rgb(colors().ink);}
 Color text(){return rgb(colors().text);}
 Color muted(){return rgb(colors().muted);}
di::AppearancePalette previewPalette(int id){return di::appearancePalette(id,wallpaperSeed,light(),id==di::BrutalMaterial,true);}
#include "appearance_preview.inl"
 bool brightWallpaper=false;
 int repaints=0;
 std::map<std::wstring,std::function<void()>> switches;
 std::map<std::wstring,std::function<void(int)>> ranges;
 void repaintVisualizer(){++repaints;}
 void button(Canvas&,float,float,float,float,const std::wstring& s,std::function<void()> fn,bool){switches[s]=fn;}
 void toggle(Canvas&,float,float& y,float,const std::wstring& s,bool,std::function<void()> fn){switches[s]=fn;y+=40;}
 void slider(Canvas&,float,float& y,float,const std::wstring& s,int,int,int,std::function<void(int)> fn){ranges[s]=fn;y+=49;}
 void updateVisualPlacement(){refreshVisualOptions();repaintVisualizer();}
#include "split_clock.inl"
#include "visualizer.inl"
#include "fullscreen_music.inl"
#undef small
};
int main(){
 App a;Canvas c;Widget widget{&c};a.setFullMusic(true);assert(a.fullMusic);
 a.media.m.timed=std::make_shared<const std::vector<di::Line>>(di::parseLrc(L"[00:00]First line\n[00:02]Next words here\n[00:04]And more\n[00:06]Test"));
 a.coverBands.fill(1.f);
 c.w=800;c.h=450;
 a.media.m.playing=true;
 assert(a.fullWords(c,c.w,c.h,a.media.m,*a.media.m.timed,-1));
 assert(!a.fullWords(c,c.w,c.h,a.media.m,*a.media.m.timed,.1));
 a.media.m.playing=false;
 assert(a.fullWords(c,c.w,c.h,a.media.m,*a.media.m.timed,.1));
 a.media.m.playing=false;a.stamp=3.01;assert(!a.musicHudVisible());
 a.revealMusicHud();assert(a.musicHudVisible());a.media.m.playing=true;
 for(int j=1;j<=4;j++){a.fullMusicKey(VK_TAB,false);assert(a.startingLayout()==j%4);}
 for(auto [w,h]:{std::pair{1366,768},{3840,2160},{720,1280},{800,450},{320,600},{360,1320}}){
  c.w=w;c.h=h;
  for(int view=0;view<4;view++)for(bool motion:{true,false})for(int i=0;i<230;i++){
   a.applyFullLayout(view);a.fullScale=125;a.edgeStyle=i%4;a.motion=motion;a.media.m.pos=i*.05;a.stamp=i*.05;a.hits.clear();a.sliders.clear();
   a.fullMusicScene(c,c.w,c.h);
   assert(a.hudPainted==a.musicHudVisible());
   if(view==3&&i==229){
    assert(!a.dragDisc(a.discX,a.discY));
    assert(a.dragDisc(a.discX+a.discRadius,a.discY)&&a.pendingSeek==.25f);
    assert(a.dragDisc(a.discX,a.discY+a.discRadius)&&a.pendingSeek==.5f);
    assert(a.dragDisc(a.discX-a.discRadius,a.discY)&&a.pendingSeek==.75f);
    assert(a.dragDisc(a.discX,a.discY-a.discRadius)&&a.pendingSeek==0.f);
    a.discSeeking=false;a.pendingSeek=-1;
   }
   for(auto& b:a.hits)c.verify(b.r);
   for(auto& b:a.sliders)c.verify(b.r);
  }
 }
 a.fullMusicKey(VK_ESCAPE,false);assert(!a.fullMusic);
 a.media.m.pos=3;a.desktopBands.fill(.8f);
 for(auto [w,h]:{std::pair{180,80},{420,170},{1200,600}}){
  c.w=w;c.h=h;
  std::vector<D2D1_RECT_F> bars;
  for(int m=0;m<5;m++)for(int b=0;b<3;b++){
   c.labels.clear();c.fills.clear();c.draws.clear();c.capture=true;
   a.cfg.put(L"visualizerCentered",b!=2);
   a.cfg.put(L"visualizerStyle",m);a.cfg.put(L"visualizerLyrics",int(b!=0));a.drawVisualizerWidget(widget);
   c.capture=false;
   assert(a.visualRows.size()==size_t(b==2?1:3*b));
   if(!b)bars=c.draws;
   else if(b==2)assert(!bars.empty()&&bars.size()<=c.draws.size()&&std::equal(bars.begin(),bars.end(),c.draws.begin()));
   else{
    assert(c.labels.size()==3&&c.labels[1].size==21&&!c.labels[1].wrap);
    const auto mid=c.labels[1].r;
    assert(std::abs(mid.left+mid.right-w)<.01f&&std::abs(mid.top+mid.bottom-h)<.01f);
    assert(c.labels[0].r.bottom<=mid.top&&c.labels[2].r.top>=mid.bottom);
    if(h>=170)assert(std::abs((c.labels[2].r.top+c.labels[2].r.bottom-h)*.5f-30.f)<.1f);
    assert(a.visualRows[0].second==0&&a.visualRows[1].second==2&&a.visualRows[2].second==4);
    const size_t n=(c.draws.size()-3)/2;
    assert(n>0&&2*n+3==c.draws.size());
    for(size_t j=0;j<n;++j){
     auto left=c.draws[j],right=c.draws[j+n];
     assert(left.right<mid.left&&right.left>mid.right);
     assert(std::abs(left.left+right.right-w)<.01f&&std::abs(left.top-right.top)<.01f);
     assert(std::abs(left.bottom-right.bottom)<.01f);
    }
    if(m==1||m==2){
     auto height=[](auto r){return r.bottom-r.top;};
     assert(std::abs(height(c.draws[n/2])-height(bars[bars.size()/2]))<.01f);
    }
   }
  }
  for(auto style:di::materialChoices)for(auto mode:di::modeChoices){
   a.material=style.id;a.bright=di::resolveLight(mode.id,true,false);
   a.styledSurface(c,rect(5,5,w-10,h-10),rgb(a.colors().card),12,false,style.id);
  }
 }
 c.w=420;c.h=170;
 a.cfg.put(L"visualizerStyle",1);a.cfg.put(L"visualizerCentered",1);
 a.cfg.put(L"visualCenterSize",26);a.cfg.put(L"visualNeighbors",0);
 auto render=[&]{c.draws.clear();c.fills.clear();c.labels.clear();c.capture=true;a.drawVisualizerWidget(widget);c.capture=false;};
 a.media.m.timed=std::make_shared<const std::vector<di::Line>>(di::parseLrc(
  L"[00:02]First line\n[00:03]A much longer phrase that requires word wrapping\n[00:05]Last"));
 a.media.m.pos=1;render();assert(a.visualRows.empty()&&c.labels.size()==1);
 a.media.m.pos=2;render();auto first=c.draws;assert(a.visualRows.size()==1&&c.labels.front().size==26);
 assert(!c.labels.front().wrap);
 a.media.m.pos=4;render();
 // Only the active text box grows for the second line. Its center and font stay fixed.
 assert(c.draws.size()==first.size()&&std::equal(first.begin(),first.end()-1,c.draws.begin()));
 assert(c.labels.front().size==26&&c.labels.front().wrap);
 assert(c.draws.back().top<first.back().top&&c.draws.back().top+c.draws.back().bottom==c.h);
 a.visualBrowseUntil=a.stamp+3;a.visualBrowseLine=2;render();assert(a.visualRows[0].second==5);
 a.stamp+=4;render();assert(a.visualRows[0].second==3);
 a.media.m.timed.reset();render();assert(a.visualRows.empty()&&c.labels.front().value==a.media.m.title);
 a.cfg.put(L"visualizerLyrics",0);render();assert(c.labels.empty()&&a.visualRows.empty());
 // Exercise the actual settings callbacks, including a paused player.
 a.cfg.p.clear();++a.cfg.revision;
 c.w=420;c.h=170;a.media.m.playing=false;
 auto options=[&]{
  a.switches.clear();a.ranges.clear();float y=0;
  a.visualLyricSettings(c,0,y,380);
 };
 auto click=[&](const wchar_t* name){
  options();auto before=a.repaints;a.switches.at(name)();assert(before+1==a.repaints);render();
 };
 auto adjust=[&](const wchar_t* name,int v){
  options();auto before=a.repaints;a.ranges.at(name)(v);assert(before+1==a.repaints);render();
 };
 click(L"Show lyrics");assert(a.visualCentered);
 click(L"Top");
 assert(!a.visualCentered&&a.visualTop&&c.labels.front().value==a.media.m.title&&a.visualRows.empty());
 const auto topBox=c.labels.front().r;
 click(L"Bottom");
 assert(!a.visualCentered&&!a.visualTop&&std::abs(c.h-topBox.top-c.labels.front().r.bottom)<.01f);
 click(L"Center text horizontally");assert(c.labels.front().centered);
 adjust(L"Text size",22);assert(c.labels.front().size==22);
 adjust(L"Edge spacing",19);assert(std::abs(c.labels.front().r.bottom-(c.h-19))<.01f);
 adjust(L"Text shadow strength",36);assert(std::abs(c.lastShadow-.36f)<.001f);
 const auto withShade=c.fills.size();
 adjust(L"Text shadow strength",0);assert(c.fills.size()==withShade&&c.lastShadow==0);
 a.media.m.plain=L"First\r\n\r\nSecond\nLast";render();
 assert(c.labels[0].value==L"First"&&a.visualRows.empty());
 a.browseVisualLyrics(-1);a.stamp+=5;render();
 assert(c.labels[0].value==L"Second"&&a.visualRows.empty());
 click(L"Previous and next lines");assert(c.labels.size()==3&&a.visualRows.empty());
 click(L"Center");assert(a.visualCentered&&c.labels[1].value==L"Second");
 adjust(L"Center text size",24);assert(c.labels[1].size==24);
 click(L"Previous and next lines");assert(c.labels.size()==1);
 click(L"Top");
 assert(c.labels.size()==3&&c.labels[1].size==22&&c.labels[1].centered);
 a.media.m.timed=std::make_shared<const std::vector<di::Line>>(di::parseLrc(
  L"[00:02]First\n[00:04]Another line\n[00:05]\n[00:06]After the pause"));
 for(auto place:{L"Top",L"Center",L"Bottom"}){
  click(place);
  a.media.m.pos=1;render();assert(!c.labels.empty()&&c.labels[0].value==L"·  ·  ·");
  a.media.m.pos=4;render();assert(a.visualTimed&&a.visualRows.back().second==4);
  a.media.m.pos=5;render();
  assert(std::any_of(c.labels.begin(),c.labels.end(),[](auto& item){return item.value==L"·  ·  ·";}));
  for(auto& row:a.visualRows)assert(row.second!=5);
  a.browseVisualLyrics(-1);render();assert(a.visualRows.back().second==6);
  a.stamp+=4;render();assert(!a.visualBrowseUntil);
 }
 click(L"Show lyrics");assert(c.labels.empty()&&a.visualRows.empty());
 // Same input, same visible rectangles. Test non-uniform bands, not just
 // the tallest bar on a constant test signal.
 int comparisons=0;
 for(int style:{1,2})for(int w:{180,201,320,420,527,1024,1200})for(int h:{80,99,170,600})
 for(int pattern=0;pattern<5;++pattern){
  c.w=float(w);c.h=float(h);
  for(size_t i=0;i<a.desktopBands.size();++i){
   a.desktopBands[i]=pattern==0?0.f:pattern==1?1.f:pattern==2?(i==0?1.f:0.f):
     pattern==3?float(i)/(a.desktopBands.size()-1):float((i*37+5)%29)/29.f;
  }
  a.cfg.put(L"visualizerStyle",style);a.cfg.put(L"visualizerLyrics",0);
  a.media.m.pos=4;render();const auto reference=c.draws;
  a.cfg.put(L"visualizerLyrics",1);a.cfg.put(L"visualizerCentered",1);
  render();const size_t wing=c.fills.size()/2;
  assert(wing>=3&&wing*2<reference.size());
  for(size_t i=0;i<wing;++i){
   assert(c.fills[i].first==reference[i]);
   assert(c.fills[wing+i].first==reference[reference.size()-1-i]);
  }
  if(w==420&&h==170&&pattern==1){
   auto peak=c.fills[wing/2].first;
   std::cout<<"Style "<<style<<", "<<reference.size()<<" total, "<<wing<<" per side. Width "<<peak.right-peak.left
    <<", pitch "<<reference[1].left-reference[0].left<<", peak "<<peak.bottom-peak.top<<" DIP\n";
  }
  for(int top:{0,1}){
   a.cfg.put(L"visualizerCentered",0);a.cfg.put(L"visualTop",top);a.cfg.put(L"visualShade",100);
   a.cfg.put(L"visualSize",pattern%2?32:12);a.cfg.put(L"visualInset",pattern%2?40:4);
   render();
   assert(c.fills.size()==reference.size()&&std::equal(reference.begin(),reference.end(),c.draws.begin()));
   assert(!c.labels.empty());
   ++comparisons;
  }
 }
 std::cout<<comparisons<<" matching bar comparisons, lyric controls and fallback states passed\n";
 // Resolve all four edges in physical coordinates on a secondary display.
 const di::CaptureBounds work{-1920,-144,0,896};
 for(int edge=0;edge<4;++edge){
  auto r=di::widgetPlacement(work,-810,25,420,170,edge,true);
  assert(r.left==(edge==3?-170:-1920)&&r.right==(edge==2?-1750:0));
  assert(r.top==(edge==0?726:-144)&&r.bottom==(edge==1?26:896));
  auto f=di::widgetPlacement(work,-810,25,420,170,edge,false);
  assert(f.left==-810&&f.top==25&&f.right-f.left==(edge>=2?170:420)&&f.bottom-f.top==(edge>=2?420:170));
 }
 a.cfg.p.clear();++a.cfg.revision;
 auto place=[&](const wchar_t* label){
  a.switches.clear();float y=0;a.visualPlacementSettings(c,0,y,260);
  a.switches.at(label)();
 };
 place(L"Use full desktop edge");assert(a.visualFull);
 a.media.m.pos=4;
 a.desktopBands.fill(1.f);
 int layouts=0;
 for(auto label:{L"Bottom",L"Top",L"Left",L"Right"}){
  place(label);
  const int edge=a.visualEdge;
  const bool vertical=edge>=2;
  for(int length:{180,420,768,1080,1363,1920,3840})for(int depth:{80,170,600}){
   c.w=vertical?depth:length;c.h=vertical?length:depth;
   for(int style:{0,1,2,3,4}){
    a.cfg.put(L"visualizerStyle",style);
    a.cfg.put(L"visualizerLyrics",0);render();auto full=c.draws;
    if(style==1||style==2){
     const auto firstBar=full.front(),lastBar=full.back();
     assert((vertical?firstBar.top:firstBar.left)<4.01f);
     assert(length-(vertical?lastBar.bottom:lastBar.right)<4.01f);
     for(auto r:full){
      assert(std::abs((vertical?r.bottom-r.top:r.right-r.left)-5.44f)<.001f);
      if(style==2)assert(edge==0?r.bottom==depth:edge==1?r.top==0:edge==2?r.left==0:r.right==depth);
     }
    }
    for(int position:{0,1,2}){
     a.cfg.put(L"visualizerLyrics",1);a.cfg.put(L"visualizerCentered",position==1);
     a.cfg.put(L"visualTop",position==0);render();++layouts;
     assert(!a.visualRows.empty());
     if(position!=1){assert(std::equal(full.begin(),full.end(),c.draws.begin()));continue;}
     const auto active=std::find_if(a.visualRows.begin(),a.visualRows.end(),[](const auto& row){return row.second==4;});
     assert(active!=a.visualRows.end());
     const auto target=active->first;
     assert(std::abs(target.left+target.right-c.w)<.01f&&std::abs(target.top+target.bottom-c.h)<.01f);
     if(style==2){
      assert(std::equal(full.begin(),full.end(),c.draws.begin()));
      auto mid=full[full.size()/2];
      assert((vertical?mid.right-mid.left:mid.bottom-mid.top)>depth*.45f);
      a.desktopBands.fill(0);render();
      auto quiet=c.draws[full.size()/2];
      assert((vertical?quiet.right-quiet.left:quiet.bottom-quiet.top)==2);
      a.desktopBands.fill(1);continue;
     }
     if(style!=1)continue;
     const auto n=c.fills.size()/2;
     for(size_t i=0;i<n;++i){
      assert(c.fills[i].first==full[i]&&c.fills[n+i].first==full[full.size()-1-i]);
      for(auto& row:a.visualRows){
       const auto r=row.first;
       assert(vertical?full[i].bottom<r.top:full[i].right<r.left);
       assert(vertical?full[full.size()-1-i].top>r.bottom:full[full.size()-1-i].left>r.right);
      }
     }
     if(!vertical&&length==1363&&depth==170){
      const float gap=c.fills.back().first.left-c.fills[n-1].first.right;
      assert(std::abs(gap/length-.2f)<.015f);
     }
    }
   }
  }
 }
 assert(di::rotatedBounds(420,170,0)==di::rotatedBounds(420,170,360));
 assert(di::rotatedBounds(420,170,90)==std::make_pair(170,420));
 assert(di::rotatedBounds(420,170,45)==std::make_pair(418,418));
 place(L"Circle");render();assert(!a.visualFull&&a.visualCircle);
 c.w=c.h=360;render();assert(a.visualBounds.contains(180,180)&&!a.visualBounds.contains(0,0));
 for(int id:{0,1,2,4}){a.cfg.put(L"visualizerStyle",id);render();assert(!a.visualRows.empty());}
 place(L"Circle");render();assert(a.visualFull);
 place(L"Use full desktop edge");assert(!a.visualFull);
 std::cout<<layouts<<" full-edge layouts and 4 desktop placements passed\n";
 for(auto [w,h]:{std::pair{180,80},{352,120},{1200,600},{112,44}})for(int military:{0,1})for(int date:{0,1}){
  a.cfg.put(L"splitClock24",military);a.cfg.put(L"splitClockDate",date);
  c.w=w;c.h=h;c.capture=true;c.fills.clear();c.draws.clear();c.labels.clear();
  a.drawSplitClock(c,rect(0,0,c.w,c.h),1.f,military);
  assert(c.fills.empty()&&c.labels.size()==size_t(2+!military+3*date));
  assert(c.labels[0].value==(military?L"20":L"08")&&c.labels[1].value==L"29");
  if(!military)assert(c.labels[2].value==L"PM");
  if(date)assert(c.labels.back().value==L"Thursday"&&c.labels[c.labels.size()-3].value==L"JULY");
 }
 c.w=188;c.h=234;
 for(auto day:{L"SUNDAY",L"WEDNESDAY"})for(auto time:{L"17:24",L"00:00"})
  a.drawBrushClock(c,c.w,c.h,1,L"17",day==std::wstring(L"SUNDAY")?L"MARCH":L"SEPTEMBER",day,time,L"Segoe Print");
 std::cout<<"16 Split date clock layouts passed\n";
 c.capture=false;
 for(int width:{190,269,270,286,350,451,452,464,465,514,850}){
  c.w=float(width);c.h=850;
  for(auto style:di::materialChoices)for(auto mode:di::modeChoices){
   a.material=style.id;a.colorMode=mode.id;a.bright=di::resolveLight(mode.id,true,false);
   a.hits.clear();float y=0;a.appearancePreview(c,0,y,c.w);
   assert(a.hits.size()==10&&y<=c.h);
   for(size_t i=0;i<a.hits.size();++i){
    auto bounds=a.hits[i].r;c.verify(bounds);
    for(size_t j=0;j<i;++j){
     auto r=a.hits[j].r;
     assert(r.right<=bounds.left||r.bottom<=bounds.top||bounds.right<=r.left||bounds.bottom<=r.top);
    }
    const auto previousMode=a.colorMode;
    a.hits[i].action();
    if(i<5)assert(a.material==style.id&&a.colorMode==di::modeChoices[i].id);
    else assert(a.colorMode==previousMode&&a.material==di::materialChoices[i-5].id);
   }
  }
 }
 std::cout<<"11040 music frames, 45 visualizer layouts, 60 surface cases and 275 appearance layouts passed\n";
}
