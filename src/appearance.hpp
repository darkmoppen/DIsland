#pragma once
#include "core.hpp"
#include <optional>

namespace di {
enum MaterialId { DarkMaterial=0, LightMaterial=3, GlassMaterial=4 };
struct MaterialChoice { MaterialId id; const wchar_t* label; };
inline constexpr MaterialChoice materialChoices[]={
 {DarkMaterial,L"Dark"},{LightMaterial,L"Light"},{GlassMaterial,L"Glass"}
};
// Retain the old Clear ID and translate retired values at the configuration boundary.
inline constexpr MaterialId materialForSaved(int saved){
 if(saved==2||saved==LightMaterial)return LightMaterial;
 return saved==GlassMaterial?GlassMaterial:DarkMaterial;
}
struct AppearancePalette { unsigned panel,card,hover,text,muted,accent,ink; };
inline double appearanceSurfaceAlpha(int material,int opacity,bool expanded){
 const double amount=std::clamp((opacity-35)/65.,0.,1.);
 const auto id=materialForSaved(material);
 if(id==LightMaterial)return std::lerp(.86,.94,amount);
 if(id==GlassMaterial)return std::lerp(.88,.97,amount);
 return std::lerp(expanded?.93:.92,1.,amount);
}
inline unsigned readableInk(unsigned preferred,double background,bool light){
 const auto endpoint=light?0u:0xffffffu;
 for(int i=0;i<20;++i){
  const auto ink=mixColor(preferred,endpoint,i/20.);
  const double value=relativeLuminance(ink);
  const double ratio=light?(background+.05)/(value+.05):(value+.05)/(background+.05);
  if(ratio>=4.55)return ink;
 }
 return endpoint;
}
inline AppearancePalette appearancePalette(int material,unsigned accent,std::optional<unsigned> wallpaper,bool theme){
 const bool light=materialForSaved(material)==LightMaterial;
 const unsigned seed=theme?wallpaper.value_or(0xAEB6C3):accent;
 unsigned panel=light?0xF0F3F1:0x10111A,card=light?0xDFE6E2:0x20212D;
 if(theme){
  panel=mixColor(panel,seed,.20);
  card=mixColor(card,seed,light?.20:.22);
 }
 if(light)panel=0xffffff;
 if(theme)accent=mixColor(seed,light?0x132338:0xffffff,light?.32:.50);
 // Accent is also text and icon ink. Keep it legible on both supported surfaces
 // without writing the adjusted shade back to the user's manual color preference.
 const auto hover=mixColor(card,light?0x000000u:0xffffffu,.055);
 const unsigned worstPanel=mixColor(light?0u:0xffffffu,panel,appearanceSurfaceAlpha(material,35,false));
 const auto backgrounds={relativeLuminance(worstPanel),relativeLuminance(card),relativeLuminance(hover)};
 const double surface=light?std::min(backgrounds):std::max(backgrounds);
 accent=readableInk(accent,surface,light);
 return {panel,card,hover,readableInk(light?0x172621u:0xF6F7F6u,surface,light),
         readableInk(light?0x344740u:0xD2DBD6u,surface,light),accent,contrastInk(accent)};
}
}
