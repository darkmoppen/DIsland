#pragma once
#include <array>

namespace di {
struct MusicPreferences {
 int compactMode=0,compactStyle=0,spectrumStyle=0,hoverMs=1000;
 int preset=0,animation=0,intensity=-1,inactiveOpacity=-1,inactiveBlur=-1,instrumental=1;
 bool adaptive=true,ambient=true,audioReactive=true,reducedMotion=false;
 struct Number {const wchar_t* key;int MusicPreferences::*field;int lo,hi;};
 struct Flag {const wchar_t* key;bool MusicPreferences::*field;};
 static constexpr auto numbers(){
  using M=MusicPreferences;
  return std::array<Number,10>{{
   {L"musicCompactMode",&M::compactMode,0,1},{L"musicCompactStyle",&M::compactStyle,0,4},
   {L"musicSpectrum",&M::spectrumStyle,0,3},{L"musicHoverMs",&M::hoverMs,250,3000},
   {L"musicLyricPreset",&M::preset,0,6},{L"musicAnimation",&M::animation,0,11},
   {L"musicIntensity",&M::intensity,-1,100},{L"musicInactiveOpacity",&M::inactiveOpacity,-1,100},
   {L"musicInactiveBlur",&M::inactiveBlur,-1,100},{L"musicInstrumental",&M::instrumental,0,3}}};
 }
 static constexpr auto flags(){
  using M=MusicPreferences;
  return std::array<Flag,4>{{{L"musicAdaptive",&M::adaptive},{L"musicAmbient",&M::ambient},
   {L"musicAudioReactive",&M::audioReactive},{L"musicReducedMotion",&M::reducedMotion}}};
 }
 template<class Config> void load(Config& cfg){
  const MusicPreferences defaults;
  for(auto n:numbers())this->*n.field=cfg.num(n.key,defaults.*n.field,n.lo,n.hi);
  for(auto f:flags())this->*f.field=cfg.num(f.key,defaults.*f.field,0,1)!=0;
 }
 template<class Config> bool set(Config& cfg,int MusicPreferences::*field,int value){
  for(auto n:numbers())if(n.field==field&&value>=n.lo&&value<=n.hi&&cfg.put(n.key,value)){this->*field=value;return true;}
  return false;
 }
 template<class Config> bool set(Config& cfg,bool MusicPreferences::*field,bool value){
  for(auto f:flags())if(f.field==field&&cfg.put(f.key,int(value))){this->*field=value;return true;}
  return false;
 }
 template<class Config> void reset(Config& cfg){
  const MusicPreferences defaults;
  for(auto n:numbers())set(cfg,n.field,defaults.*n.field);
  for(auto f:flags())set(cfg,f.field,defaults.*f.field);
 }
};
}
