#pragma once
#include <algorithm>
#include <cwctype>
#include <string>
#include <vector>

namespace di {
struct AwakeSession {
 bool manual=false,suppressed=false,active=false;
 double until=0;
 void enable(double now,int minutes){
  manual=true;suppressed=false;until=minutes?now+60.*minutes:0;
 }
 void disable(){manual=false;until=0;suppressed=true;}
 bool update(double now,bool recording,bool automatic,bool battery,bool stopOnBattery){
  if(!recording)suppressed=false;
  if(manual&&until&&now>=until){manual=false;until=0;}
  if(battery&&stopOnBattery){manual=false;until=0;return active=false;}
  return active=manual||(recording&&automatic&&!suppressed);
 }
};
inline std::wstring noteTitle(const std::wstring& text){
 auto first=text.find_first_not_of(L" \t\r\n#");
 if(first==text.npos)return L"Untitled";
 return text.substr(first,std::min<size_t>(72,text.find_first_of(L"\r\n",first)-first));
}
inline std::wstring noteChecklist(std::wstring line){
 if(line.starts_with(L"- [ ] "))line[3]=L'x';
 else if(line.starts_with(L"- [x] ")||line.starts_with(L"- [X] "))line[3]=L' ';
 else line.insert(0,L"- [ ] ");
 return line;
}
inline std::wstring noteFold(std::wstring value){
 for(auto& ch:value)ch=std::towlower(ch);
 return value;
}
inline bool noteMatch(const std::wstring& body,const std::wstring& query){
 return query.empty()||noteFold(body).find(noteFold(query))!=std::wstring::npos;
}
}
