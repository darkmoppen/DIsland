#pragma once
#include "core.hpp"
#include <algorithm>
#include <cstdint>
#include <cwctype>
#include <string>
#include <string_view>
#include <vector>

namespace di {
inline bool searchTermsMatch(std::wstring_view label,std::wstring_view query){
 std::wstring text(label),terms(query);
 auto lower=[](wchar_t ch){return static_cast<wchar_t>(std::towlower(ch));};
 std::transform(text.begin(),text.end(),text.begin(),lower);
 std::transform(terms.begin(),terms.end(),terms.begin(),lower);
 constexpr auto spaces=L" \t\r\n";
 for(size_t from=0;(from=terms.find_first_not_of(spaces,from))!=terms.npos;){
  auto end=terms.find_first_of(spaces,from);
  if(text.find(std::wstring_view(terms).substr(from,end==terms.npos?end:end-from))==text.npos)return false;
  if(end==terms.npos)break;from=end+1;
 }
 return true;
}
inline bool transferMatches(int kind,int filter,std::wstring_view label,std::wstring_view query){
 return (filter<0||filter==kind)&&searchTermsMatch(label,query);
}
struct FrameCadence{
 uint64_t prior=0,current=0;bool first=false,started=false;
 void advance(uint64_t elapsedMs){
  first=!started;started=true;prior=current;current=elapsedMs*60/1000;
 }
 bool crossed(uint64_t interval)const{return interval&&prior/interval!=current/interval;}
};
inline unsigned frameDelayMs(bool hidden,bool expanded,bool interactive){
 return interactive?16u:hidden?100u:expanded?50u:83u;
}
struct PaletteShortcut{unsigned key=0;bool ctrl=false,alt=false,shift=false;};
inline PaletteShortcut paletteShortcut(int index){
 switch(index){case 0:return {L'K',true,true,false};case 1:return {L' ',true,false,true};case 2:return {L'K',false,true,true};default:return {};}
}

// Explicitly saved snippets are the only durable text in this release. Escape
// every field so a tab or newline cannot break the one-record-per-line file.
inline constexpr size_t maxSnippets=24,maxSnippetName=80,maxSnippetText=1024,maxSnippetFileBytes=256*1024;
struct Snippet{std::wstring name,text;};
inline std::wstring escapeSnippet(std::wstring_view value){
 std::wstring out;out.reserve(value.size()+8);
 for(wchar_t ch:value)switch(ch){
  case L'\\':out+=L"\\\\";break;
  case L'\t':out+=L"\\t";break;
  case L'\r':out+=L"\\r";break;
  case L'\n':out+=L"\\n";break;
  default:out+=ch;
 }
 return out;
}
inline bool unescapeSnippet(std::wstring_view value,std::wstring& out){
 out.clear();out.reserve(value.size());
 for(size_t i=0;i<value.size();++i){
  const wchar_t ch=value[i];
  if(ch!=L'\\'){out+=ch;continue;}
  if(++i>=value.size())return false;
  switch(value[i]){
   case L'\\':out+=L'\\';break;
   case L't':out+=L'\t';break;
   case L'r':out+=L'\r';break;
   case L'n':out+=L'\n';break;
   default:return false;
  }
 }
 return true;
}
inline std::wstring serializeSnippets(const std::vector<Snippet>& snippets){
 std::wstring out;
 for(const auto& snippet:snippets)out+=escapeSnippet(snippet.name)+L'\t'+escapeSnippet(snippet.text)+L'\n';
 return out;
}
inline bool deserializeSnippets(std::wstring_view raw,std::vector<Snippet>& out){
 out.clear();bool clean=true;
 for(size_t from=0;from<=raw.size();){
  auto end=raw.find(L'\n',from);
  if(end==raw.npos)end=raw.size();
  auto line=raw.substr(from,end-from);
  if(!line.empty()&&line.back()==L'\r')line.remove_suffix(1);
  from=end+1;
  if(line.empty())continue;
  if(out.size()>=maxSnippets){clean=false;break;}
  const auto tab=line.find(L'\t');
  if(tab==std::wstring_view::npos){clean=false;continue;}
  Snippet snippet;
  if(!unescapeSnippet(line.substr(0,tab),snippet.name)||!unescapeSnippet(line.substr(tab+1),snippet.text)||
     snippet.name.size()>maxSnippetName||snippet.text.size()>maxSnippetText){
   clean=false;continue;
  }
  if(snippet.name.empty()&&snippet.text.empty())continue;
  out.push_back(std::move(snippet));
 }
 return clean;
}

struct AxisSnap{int position=0;std::vector<int> guides;};
inline AxisSnap snapAxis(int start,int size,int low,int high,const std::vector<CaptureBounds>& others,bool vertical,int threshold){
 AxisSnap best{start,{}};
 if(size<=0||high-low<=0||size>=high-low||threshold<0)return best;
 int bestDistance=threshold+1;
 auto consider=[&](int candidate,int guide){
  candidate=std::clamp(candidate,low,high-size);
  const int distance=std::abs(candidate-start);
  if(distance<bestDistance){
   bestDistance=distance;best.position=candidate;best.guides={guide};
  }else if(distance==bestDistance&&distance<=threshold&&candidate==best.position){
   best.guides.push_back(guide);
  }
 };
 consider(low,low);
 consider(high-size,high);
 consider((low+high-size)/2,(low+high)/2);
 for(const auto& other:others){
  const int otherLow=vertical?other.top:other.left,otherHigh=vertical?other.bottom:other.right;
  if(otherHigh<=otherLow)continue;
  consider(otherLow,otherLow);
  consider(otherHigh-size,otherHigh);
  consider((otherLow+otherHigh-size)/2,(otherLow+otherHigh)/2);
  consider(otherLow-size,otherLow);
  consider(otherHigh,otherHigh);
 }
 if(bestDistance>threshold)return {start,{}};
 std::sort(best.guides.begin(),best.guides.end());
 best.guides.erase(std::unique(best.guides.begin(),best.guides.end()),best.guides.end());
 return best;
}
struct SnapResult{int left=0,top=0;std::vector<int> vertical,horizontal;};
inline SnapResult snapWidgetBounds(CaptureBounds proposed,CaptureBounds work,const std::vector<CaptureBounds>& others,int threshold){
 SnapResult result{proposed.left,proposed.top,{},{}};
 const int width=proposed.right-proposed.left,height=proposed.bottom-proposed.top;
 if(width<=0||height<=0||!work.valid())return result;
 auto x=snapAxis(proposed.left,width,work.left,work.right,others,false,threshold);
 auto y=snapAxis(proposed.top,height,work.top,work.bottom,others,true,threshold);
 result.left=x.position;result.top=y.position;
 result.vertical=std::move(x.guides);result.horizontal=std::move(y.guides);
 return result;
}
struct WidgetPoint{int left=0,top=0;};
inline WidgetPoint widgetPresetPosition(int preset,CaptureBounds work,int width,int height,int margin=8){
 if(!work.valid()||width<=0||height<=0)return {work.left,work.top};
 const int column=std::clamp(preset%3,0,2),row=std::clamp(preset/3,0,2);
 const int maxLeft=std::max(work.left,work.right-width),maxTop=std::max(work.top,work.bottom-height);
 int left=column==0?work.left+margin:column==1?(work.left+work.right-width)/2:work.right-width-margin;
 int top=row==0?work.top+margin:row==1?(work.top+work.bottom-height)/2:work.bottom-height-margin;
 return {std::clamp(left,work.left,maxLeft),std::clamp(top,work.top,maxTop)};
}
}
