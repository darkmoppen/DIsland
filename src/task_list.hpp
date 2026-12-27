#pragma once
#include <algorithm>
#include <cstdint>
#include <cwctype>
#include <sstream>
#include <string>
#include <vector>

namespace di {
struct TaskItem {std::uint64_t id{};std::wstring text;bool completed{};friend bool operator==(const TaskItem&,const TaskItem&)=default;};
class TaskList {
 std::vector<TaskItem> list;std::uint64_t next=1;
 static std::wstring clean(std::wstring value){value.erase(std::remove_if(value.begin(),value.end(),[](wchar_t ch){return ch==L'\r'||ch==L'\n'||ch==L'\0';}),value.end());while(!value.empty()&&std::iswspace(value.front()))value.erase(value.begin());while(!value.empty()&&std::iswspace(value.back()))value.pop_back();return value;}
public:
 static constexpr std::size_t maxItems=100;
 const std::vector<TaskItem>& items()const{return list;}std::vector<TaskItem>& items(){return list;}
 bool empty()const{return list.empty();}std::size_t size()const{return list.size();}
 std::size_t completed()const{return static_cast<std::size_t>(std::count_if(list.begin(),list.end(),[](const auto& item){return item.completed;}));}
 float progress()const{return list.empty()?0.f:static_cast<float>(completed())/static_cast<float>(list.size());}
 bool add(std::wstring text){text=clean(std::move(text));if(text.empty()||list.size()>=maxItems)return false;list.push_back({next++,std::move(text),false});return true;}
 bool toggle(std::uint64_t id){auto it=std::find_if(list.begin(),list.end(),[id](const auto& item){return item.id==id;});if(it==list.end())return false;it->completed=!it->completed;return true;}
 bool erase(std::uint64_t id){auto it=std::find_if(list.begin(),list.end(),[id](const auto& item){return item.id==id;});if(it==list.end())return false;list.erase(it);return true;}
 void clear(){list.clear();}
 std::wstring serialize()const{std::wostringstream out;out<<L"v2\n"<<next<<L'\n';for(const auto& item:list){auto text=item.text;for(auto& ch:text)if(ch==L'\t')ch=L' ';out<<item.id<<L'\t'<<(item.completed?1:0)<<L'\t'<<text<<L'\n';}return out.str();}
 static TaskList deserialize(const std::wstring& raw){TaskList result;if(raw.rfind(L"v2\n",0)!=0){std::wistringstream in(raw);std::wstring text;while(std::getline(in,text,L'|'))result.add(std::move(text));return result;}std::wistringstream in(raw);std::wstring line;std::getline(in,line);if(std::getline(in,line))try{result.next=std::max<std::uint64_t>(1,std::stoull(line));}catch(...){}std::uint64_t highest=0;while(std::getline(in,line)&&result.list.size()<maxItems){auto a=line.find(L'\t'),b=a==std::wstring::npos?a:line.find(L'\t',a+1);if(a==std::wstring::npos||b==std::wstring::npos)continue;try{std::uint64_t id=static_cast<std::uint64_t>(std::stoull(line.substr(0,a)));auto text=clean(line.substr(b+1));if(!id||text.empty()||std::any_of(result.list.begin(),result.list.end(),[id](const auto& item){return item.id==id;}))continue;result.list.push_back({id,std::move(text),line.substr(a+1,b-a-1)==L"1"});highest=std::max(highest,id);}catch(...){}}result.next=std::max(result.next,highest+1);return result;}
};
}
