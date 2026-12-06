#pragma once
#include <algorithm>
#include <vector>
#include <cmath>
namespace di {
enum Activity { Idle, Lyrics, Spectrum, Focus, Countdown, Stopwatch, Recording, Charging, ActivityCount };
constexpr bool musicActivity(Activity a){return a==Lyrics||a==Spectrum;}
constexpr unsigned activityBit(Activity a){return 1u<<static_cast<unsigned>(a);}
struct Activities {
 unsigned active=activityBit(Idle),dismissed=0; Activity selected=Idle,flash=Idle; double until=0;
 bool has(Activity a)const{return (active&activityBit(a))!=0;}
 bool visible(Activity a)const{return has(a)&&!(dismissed&activityBit(a));}
 Activity primary(double now)const{return now<until&&visible(flash)?flash:visible(selected)?selected:Idle;}
 bool explicitChoice=false;
 void update(unsigned mask,double now,bool defaultSpectrum=false){mask|=activityBit(Idle);unsigned added=mask&~active;dismissed&=mask;dismissed&=~added;active=mask;
  if(!visible(selected)){do{selected=static_cast<Activity>((selected+1)%ActivityCount);}while(!visible(selected));}
  if(active==activityBit(Idle))explicitChoice=false;
  if(explicitChoice)return;
  if((added&activityBit(Lyrics))&&selected==Idle)selected=defaultSpectrum&&visible(Spectrum)?Spectrum:Lyrics;
  for(auto a:{Focus,Countdown,Stopwatch})if(added&activityBit(a))selected=a;
  if(added&activityBit(Charging)){flash=Charging;until=now+2.4;}
  if(added&activityBit(Recording)){flash=Recording;until=now+2.4;}
  if(!visible(flash)){flash=Idle;until=0;}
 }
 void cycle(int steps,double now){Activity current=idlePrimary(now);explicitChoice=true;until=0;flash=Idle;std::vector<Activity> list;for(int i=0;i<ActivityCount;i++){auto a=static_cast<Activity>(i);if(visible(a))list.push_back(a);}auto it=std::find(list.begin(),list.end(),current);int n=(int)list.size(),i=it==list.end()?0:(int)(it-list.begin());selected=list[((i+steps)%n+n)%n];}
 void select(Activity a){if(visible(a)){explicitChoice=true;selected=a;flash=Idle;until=0;}}
 void dismiss(Activity a){if(a!=Recording&&a!=Charging)return;dismissed|=activityBit(a);if(selected==a)selected=visible(Lyrics)?Lyrics:Idle;if(flash==a){flash=Idle;until=0;}}
 std::vector<Activity> badges(double now)const{std::vector<Activity> v;auto p=primary(now);for(auto a:{Focus,Countdown,Stopwatch,Recording,Charging})if(visible(a)&&a!=p)v.push_back(a);return v;}
 Activity idlePrimary(double now)const{
  int count=0;for(auto a:{Focus,Countdown,Stopwatch,Recording,Charging})if(visible(a))++count;
  if(explicitChoice||count<2)return primary(now);
  return musicActivity(selected)&&visible(selected)?selected:Idle;
 }
 std::vector<Activity> idleBadges(double now)const{
  std::vector<Activity> result;auto center=idlePrimary(now);
  for(auto a:{Focus,Countdown,Stopwatch,Recording,Charging})if(visible(a)&&a!=center)result.push_back(a);
  return result;
 }
};
 inline int badgeSideWidth(size_t count){return static_cast<int>((count+1)/2)*36;}
 inline float badgeCenter(size_t index,float main,float side){
  float offset=21.f+36.f*static_cast<float>(index/2);
  return index%2?side-offset:side+main+offset;
 }
inline float activityProgress(double elapsed,double duration){return duration>0?(float)std::clamp(1.-elapsed/duration,0.,1.):(float)(std::fmod(std::max(0.,elapsed),60.)/60.);}
inline int morphExtent(int start,int end,double eased){return std::max(1,(int)std::lround(start+(end-start)*std::clamp(eased,0.,1.)));}
inline int morphEnvelope(int start,int end){return std::max(start,end);}
// Shell chrome and our own windows should not change the last desktop/application context.
inline bool desktopContext(bool previous,bool desktop,bool transient){return desktop||(!desktop&&transient&&previous);}
}
