#pragma once
#include "core.hpp"

namespace di {
struct MusicWord { double start,end; std::wstring value; };
// Explicit syllable or word timestamps take precedence. Interpolate untimed
// intervals only inside the current line, leaving long instrumental gaps clear.
inline std::vector<MusicWord> musicWords(const std::vector<Line>& lines,double duration){
 std::vector<MusicWord> result;
 for(size_t n=0;n<lines.size();++n){
  const auto& line=lines[n];
  const auto& s=line.text;
  const double end=n+1<lines.size()?lines[n+1].sec:duration>line.sec?duration:line.sec+6.;
  auto add=[&](size_t first,size_t last,double from,double to,bool timed){
   first=std::min(first,s.size());last=std::min(last,s.size());
   while(first<last&&iswspace(s[first]))++first;
   while(last>first&&iswspace(s[last-1]))--last;
   if(first>=last||from>=to)return;
   if(timed){result.push_back({from,to,s.substr(first,last-first)});return;}
   const double span=std::min(to-from,std::clamp(.09*(last-first),2.,9.));
   for(size_t i=first;i<last;){
    auto j=i;while(j<last&&!iswspace(s[j]))++j;
    auto k=j;while(k<last&&iswspace(s[k]))++k;
    result.push_back({from+span*(i-first)/(last-first),from+span*(k-first)/(last-first),s.substr(i,j-i)});
    i=k;
   }
  };
  size_t at=0;double time=line.sec;bool timed=false;
  for(auto mark:line.words){
   if(mark.sec>end||mark.offset<at||mark.sec<time)continue;
   add(at,mark.offset,time,mark.sec,timed);
   at=mark.offset;time=mark.sec;timed=true;
  }
  add(at,s.size(),time,timed?std::min(end,time+4.):end,timed);
 }
 return result;
}
inline int activeMusicWord(const std::vector<MusicWord>& words,double now){
 auto it=std::upper_bound(words.begin(),words.end(),now,[](double t,const MusicWord& w){return t<w.start;});
 if(it==words.begin()||now>=(it-1)->end)return -1;
 return int(it-words.begin())-1;
}
}
