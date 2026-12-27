#pragma once
// Platform-neutral Dashboard rules: legacy routing, calendar months, timer
// cycling and the stable widget list. The Win32/Direct2D surface is in
// dashboard.inl; keeping these rules here makes them testable without a window.
#include "core.hpp"
#include <string_view>

namespace di {
// Dashboard faces. Legacy Profile/Today/Focus/Power destinations all resolve
// to page 0, but they arrive on the face the old destination used to show.
inline constexpr int DashboardHome=0;
inline constexpr int DashboardTimers=1;
struct DashboardRoute {
 int face=DashboardHome;
 bool timers=false,today=false,power=false;
};
inline DashboardRoute dashboardRouteFor(int requested){
 switch(requested){
  case 7:return {DashboardTimers,true,false,false};
  case 9:return {DashboardHome,false,true,false};
  case 14:return {DashboardHome,false,false,true};
  default:return {DashboardHome,false,false,false};
 }
}
inline int normalizeDashboardLayout(int old){return old==1?1:0;}
struct DashboardColumns {
 float profile=0,main=0;
 bool side=false;
};
inline DashboardColumns dashboardColumns(float width,int layout){
 width=std::max(1.f,width);
 if(normalizeDashboardLayout(layout)==0||width<620.f)return {0,width,false};
 const float profile=std::clamp(width*.30f,220.f,320.f);
 return {profile,std::max(1.f,width-profile-12.f),true};
}

// Calendar arithmetic is timezone-free so month rollover cannot depend on the
// machine's clock or locale.
inline bool dashboardLeap(int year){return year%4==0&&(year%100!=0||year%400==0);}
inline int dashboardDaysInMonth(int year,int month){
 static constexpr int days[]={31,28,31,30,31,30,31,31,30,31,30,31};
 if(month<1||month>12)return 0;
 return days[month-1]+(month==2&&dashboardLeap(year)?1:0);
}
// 0 = Sunday. Sakamoto's algorithm, valid for the Gregorian calendar.
inline int dashboardMonthStartWeekday(int year,int month){
 static constexpr int offsets[]={0,3,2,5,0,3,5,1,4,6,2,4};
 year-=month<3;
 return (year+year/4-year/100+year/400+offsets[month-1]+1)%7;
}
inline void dashboardAddMonths(int year,int month,int delta,int& outYear,int& outMonth){
 long long serial=static_cast<long long>(year)*12+(month-1)+delta;
 outYear=static_cast<int>(std::floor(serial/12.0));
 outMonth=static_cast<int>(serial-static_cast<long long>(outYear)*12)+1;
}
inline std::wstring dashboardMonthLabel(int year,int month){
 static constexpr const wchar_t* names[]={L"January",L"February",L"March",L"April",L"May",L"June",
  L"July",L"August",L"September",L"October",L"November",L"December"};
 if(month<1||month>12)return L"—";
 return std::wstring(names[month-1])+L" "+std::to_wstring(year);
}

// Bit 0 focus, bit 1 countdown, bit 2 stopwatch. The dashboard tile follows
// whichever clocks are running and cycles only among those that are active.
inline unsigned dashboardTimerMask(bool focus,bool countdown,bool stopwatch){
 return (focus?1u:0u)|(countdown?2u:0u)|(stopwatch?4u:0u);
}
inline int firstDashboardTimer(unsigned mask){
 for(int i=0;i<3;++i)if(mask&(1u<<i))return i;
 return -1;
}
inline int nextDashboardTimer(unsigned mask,int after){
 if(mask==0)return -1;
 if(after<0||after>2)return firstDashboardTimer(mask);
 for(int k=1;k<=3;++k){const int i=(after+k)%3;if(mask&(1u<<i))return i;}
 return -1;
}

// Stable Bento widget IDs. Order and hidden lists persist as pipe-separated
// IDs; unknown or duplicate values are discarded on load.
inline constexpr const wchar_t* dashboardWidgetIds[]={L"clock",L"calendar",L"weather",L"timers",L"tasks",L"music",L"recorder",L"system",L"shortcuts"};
inline constexpr int dashboardWidgetCount=static_cast<int>(std::size(dashboardWidgetIds));
inline const std::vector<int> dashboardDefaultOrder={0,1,2,3,4,5,6,7,8};
inline int dashboardWidgetId(const std::wstring& id){
 for(int i=0;i<dashboardWidgetCount;++i)if(id==dashboardWidgetIds[i])return i;
 return -1;
}
inline std::wstring dashboardWidgetName(int id){
 static constexpr const wchar_t* names[]={L"Day clock",L"Calendar",L"Weather",L"Timers",L"Tasks",L"Music",L"Screen recorder",L"System activity",L"Quick access"};
 return id>=0&&id<dashboardWidgetCount?names[id]:L"Unknown";
}
struct DashboardWidgets {
 std::vector<int> order,hidden;
};
inline std::vector<std::wstring> dashboardWidgetTokens(const std::wstring& text){
 std::vector<std::wstring> out;
 size_t start=0;
 while(start<=text.size()){
  const size_t end=text.find(L'|',start);
  auto token=text.substr(start,end==std::wstring::npos?std::wstring::npos:end-start);
  while(!token.empty()&&std::iswspace(token.front()))token.erase(token.begin());
  while(!token.empty()&&std::iswspace(token.back()))token.pop_back();
  if(!token.empty())out.push_back(std::move(token));
  if(end==std::wstring::npos)break;
  start=end+1;
 }
 return out;
}
inline void dashboardAppendUnique(std::vector<int>& list,int id){
 if(id>=0&&id<dashboardWidgetCount&&std::find(list.begin(),list.end(),id)==list.end())list.push_back(id);
}
inline DashboardWidgets loadDashboardWidgets(const std::wstring& orderText,const std::wstring& hiddenText){
 DashboardWidgets out;
 for(const auto& token:dashboardWidgetTokens(orderText))dashboardAppendUnique(out.order,dashboardWidgetId(token));
 for(const auto& token:dashboardWidgetTokens(hiddenText))dashboardAppendUnique(out.hidden,dashboardWidgetId(token));
 for(int id:out.hidden)out.order.erase(std::remove(out.order.begin(),out.order.end(),id),out.order.end());
 if(out.order.empty()&&out.hidden.empty())
  for(int i=0;i<dashboardWidgetCount;++i)out.order.push_back(i);
 return out;
}
inline std::wstring dashboardWidgetText(const std::vector<int>& list){
 std::wstring out;
 for(size_t i=0;i<list.size();++i){
  if(i)out+=L'|';
  if(list[i]>=0&&list[i]<dashboardWidgetCount)out+=dashboardWidgetIds[list[i]];
 }
 return out;
}
inline bool dashboardMoveWidget(DashboardWidgets& widgets,int id,int delta){
 auto it=std::find(widgets.order.begin(),widgets.order.end(),id);
 if(it==widgets.order.end()||delta==0)return false;
 const int index=static_cast<int>(it-widgets.order.begin());
 const int target=std::clamp(index+delta,0,static_cast<int>(widgets.order.size())-1);
 if(target==index)return false;
 std::swap(widgets.order[index],widgets.order[target]);
 return true;
}
inline bool dashboardHideWidget(DashboardWidgets& widgets,int id){
 auto it=std::find(widgets.order.begin(),widgets.order.end(),id);
 if(it==widgets.order.end())return false;
 widgets.order.erase(it);
 dashboardAppendUnique(widgets.hidden,id);
 return true;
}
inline bool dashboardRestoreWidget(DashboardWidgets& widgets,int id){
 auto it=std::find(widgets.hidden.begin(),widgets.hidden.end(),id);
 if(it==widgets.hidden.end())return false;
 widgets.hidden.erase(it);
 dashboardAppendUnique(widgets.order,id);
 return true;
}
// Replace keeps the slot, moves the previous widget to the hidden list, and
// accepts a replacement only when it is a known hidden widget.
inline bool dashboardReplaceWidget(DashboardWidgets& widgets,int index,int replacement){
 if(index<0||index>=static_cast<int>(widgets.order.size())||replacement<0||replacement>=dashboardWidgetCount)return false;
 const int old=widgets.order[index];
 if(old==replacement)return false;
 auto orderIt=std::find(widgets.order.begin(),widgets.order.end(),replacement);
 if(orderIt!=widgets.order.end()){
  std::swap(widgets.order[index],*orderIt);
  return true;
 }
 auto hiddenIt=std::find(widgets.hidden.begin(),widgets.hidden.end(),replacement);
 if(hiddenIt==widgets.hidden.end())return false;
 widgets.hidden.erase(hiddenIt);
 widgets.order[index]=replacement;
 dashboardAppendUnique(widgets.hidden,old);
 return true;
}

enum WeatherCondition { WeatherUnknown=0,WeatherClear,WeatherCloudy,WeatherFog,WeatherRain,WeatherSnow,WeatherStorm };
inline WeatherCondition dashboardWeatherCondition(const std::wstring& description){
 const auto text=lower(description);
 if(text.find(L"thunder")!=std::wstring::npos||text.find(L"storm")!=std::wstring::npos)return WeatherStorm;
 if(text.find(L"snow")!=std::wstring::npos)return WeatherSnow;
 if(text.find(L"rain")!=std::wstring::npos||text.find(L"drizzle")!=std::wstring::npos||text.find(L"shower")!=std::wstring::npos)return WeatherRain;
 if(text.find(L"fog")!=std::wstring::npos)return WeatherFog;
 if(text.find(L"cloud")!=std::wstring::npos||text.find(L"overcast")!=std::wstring::npos)return WeatherCloudy;
 if(text.find(L"clear")!=std::wstring::npos||text.find(L"sun")!=std::wstring::npos)return WeatherClear;
 return WeatherUnknown;
}
} // namespace di
