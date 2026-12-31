#pragma once
#include "core.hpp"
#include <array>
#include <optional>

namespace di {
// Keep the style IDs used by earlier installations. Old 0, 2 and 3 were
// forced tones. They migrate to the plain surface plus the selected mode.
enum MaterialId { GlassMaterial=4, DefaultMaterial=5, SoftMaterial=6, BrutalMaterial=7, BentoMaterial=8 };
struct MaterialChoice { MaterialId id; const wchar_t* label; };
inline constexpr MaterialChoice materialChoices[]={
 {DefaultMaterial,L"Default"},{SoftMaterial,L"Neumorphism"},
 {BrutalMaterial,L"Neobrutalism"},{BentoMaterial,L"Bento grid"},{GlassMaterial,L"Glass"}
};
enum ColorMode { LightMode=0, DarkMode=1, SystemMode=2, WallpaperMode=3, CustomMode=4 };
struct ModeChoice { ColorMode id; const wchar_t* label; };
inline constexpr ModeChoice modeChoices[]={
 {LightMode,L"Light"},{DarkMode,L"Dark"},{SystemMode,L"System default"},{WallpaperMode,L"Wallpaper default"},{CustomMode,L"Custom"}
};
inline constexpr MaterialId materialForSaved(int saved){
 for(auto choice:materialChoices)if(choice.id==saved)return choice.id;
 return DefaultMaterial;
}
inline constexpr ColorMode colorModeForSaved(int mode,int legacy){
 for(auto choice:modeChoices)if(mode==choice.id)return choice.id;
 if(legacy==0)return DarkMode;
 if(legacy==2||legacy==3)return LightMode;
 return WallpaperMode;
}
inline constexpr bool resolveLight(ColorMode mode,bool system,bool wallpaper){
 return mode==LightMode||(mode==SystemMode&&system)||(mode==WallpaperMode&&wallpaper);
}

struct WallpaperTone {
 struct Group {double weight=0,r=0,g=0,b=0;};
 std::array<Group,12> hues{};
 double brightness=0,saturation=0;
 unsigned count=0,lightCount=0;
 void add(unsigned r,unsigned g,unsigned b){
  const unsigned hi=std::max({r,g,b}),lo=std::min({r,g,b}),chroma=hi-lo;
  const double value=(.2126*r+.7152*g+.0722*b)/255.;
  const double sat=hi?double(chroma)/hi:0.;
  brightness+=value;saturation+=sat;++count;
  if(value>.53+.06*sat)++lightCount;
  // Group shades of a hue together. Saturation is capped so a small vivid
  // object cannot outvote a broad, gently coloured sky or wall.
  if(chroma<9||hi<20)return;
  double hue=hi==r?(double(g)-b)/chroma:hi==g?2.+(double(b)-r)/chroma:4.+(double(r)-g)/chroma;
  if(hue<0)hue+=6;
  const int bin=int(std::lround(hue*2))%12;
  const double weight=.65+.35*std::min(1.,chroma/52.);
  for(int offset=-1;offset<=1;++offset){
   auto& group=hues[(bin+offset+12)%12];
   const double vote=weight*(offset?.52:1.);
   group.weight+=vote;group.r+=vote*r;group.g+=vote*g;group.b+=vote*b;
  }
 }
 bool light()const{
  return count&&(.75*brightness+.25*lightCount>.53*count+.06*saturation);
 }
 std::optional<unsigned> secondary()const{
  int best=0,other=-1;
  for(int i=1;i<12;i++)if(hues[i].weight>hues[best].weight)best=i;
  for(int i=0;i<12;i++){
   int d=std::abs(i-best);
   if(d>=3&&d<=9&&hues[i].weight>count*.01&&(other<0||hues[i].weight>hues[other].weight))other=i;
  }
  if(other<0)return {};
  auto& g=hues[other];
  auto channel=[&](double x){return unsigned(std::lround(x/g.weight));};
  return channel(g.r)<<16|channel(g.g)<<8|channel(g.b);
 }
 std::optional<unsigned> seed()const{
  if(!count)return {};
  const auto& group=*std::max_element(hues.begin(),hues.end(),[](auto& a,auto& b){return a.weight<b.weight;});
  if(group.weight<.08*count)return unsigned(std::lround(255.*brightness/count))*0x010101u;
  auto avg=[&](double x){return unsigned(std::lround(x/group.weight));};
  return (avg(group.r)<<16)|(avg(group.g)<<8)|avg(group.b);
 }
};
struct AppearancePalette { unsigned panel,card,hover,text,muted,accent,ink,highlight,secondary;
 bool reduce;
 unsigned control(std::wstring_view label)const{
  unsigned hash=2166136261u;
  for(auto ch:label)hash=(hash^ch)*16777619u;
  return reduce&&hash%10<3?secondary:highlight;
 } };
inline double appearanceSurfaceAlpha(int id,int opacity,bool expanded){
 const double q=std::clamp((opacity-35)/65.,0.,1.);
 if(id==GlassMaterial)return std::lerp(.78,.87,q);
 if(id==BrutalMaterial)return 1.;
 return std::lerp(expanded?.92:.90,1.,q);
}
inline unsigned readableInk(unsigned preferred,double background,bool light){
 const auto endpoint=light?0u:0xffffffu;
 for(int i=0;i<32;++i){
  const auto ink=mixColor(preferred,endpoint,i/32.);
  const double value=relativeLuminance(ink);
  const double ratio=light?(background+.05)/(value+.05):(value+.05)/(background+.05);
  if(ratio>=4.6)return ink;
 }
 return endpoint;
}
// Preserve hue while controlling the value range independently of the
// source image. Near-neutral wallpapers keep a restrained palette.
inline unsigned tonalColor(unsigned seed,int midpoint,int spread){
 const int r=(seed>>16)&255,g=(seed>>8)&255,b=seed&255;
 const int hi=std::max({r,g,b}),lo=std::min({r,g,b});
 const double scale=double(spread)/std::max(40,hi-lo);
 auto channel=[&](int c){return unsigned(std::clamp(std::lround(midpoint+(c-(hi+lo)*.5)*scale),0L,255L));};
 return (channel(r)<<16)|(channel(g)<<8)|channel(b);
}
inline AppearancePalette appearancePalette(int id,std::optional<unsigned> wallpaper,bool light,bool colorized=false,bool reduce=false,std::optional<unsigned> secondary={}){
 const unsigned seed=wallpaper.value_or(0x679987u);
 const auto channel=std::max({seed>>16,(seed>>8)&255,seed&255})-std::min({seed>>16,(seed>>8)&255,seed&255});
 const auto vivid=colorized&&channel<12?0x4978e8u:seed;
 const auto alternate=secondary.value_or(channel<12?0x7787a6u:seed^0xffffffu);
 const unsigned panel=colorized?tonalColor(vivid,light?220:45,light?67:84):light?tonalColor(seed,236,36):tonalColor(seed,32,34);
 const unsigned card=reduce?tonalColor(alternate,light?227:52,55):
    colorized?tonalColor(vivid,light?232:61,light?42:92):id==SoftMaterial?panel:light?
    tonalColor(seed,id==BentoMaterial?242:247,id==BentoMaterial?26:16):
    tonalColor(seed,id==BentoMaterial?53:46,id==BentoMaterial?44:32);
 const unsigned hover=mixColor(card,light?0u:0xffffffu,.06);
 const unsigned worst=mixColor(light?0u:0xffffffu,panel,appearanceSurfaceAlpha(id,35,false));
 const auto pressed=mixColor(hover,light?0u:0xffffffu,.08);
 const auto backgrounds={relativeLuminance(worst),relativeLuminance(card),relativeLuminance(pressed)};
 const double surface=light?std::min(backgrounds):std::max(backgrounds);
 auto accentFor=[&](unsigned source){
  return readableInk(tonalColor(source,light?87:181,colorized?212:light?152:142),surface,light);
 };
 const auto accent=accentFor(vivid);
 const auto highlight=colorized?accentFor(vivid^0xffffffu):accent;
 const auto second=accentFor(alternate);
 return {panel,card,hover,readableInk(tonalColor(seed,light?27:245,15),surface,light),
         readableInk(tonalColor(seed,light?78:191,20),surface,light),accent,contrastInk(accent),highlight,second,reduce};
}
}
