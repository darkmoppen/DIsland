 struct TaskTarget {D2D1_RECT_F bounds;std::uint64_t id;};
 std::vector<TaskTarget> dashboardTaskTargets;
 size_t desktopTaskOffset=0,dashboardTaskOffset=0;

 void beginTaskEdit(){
  endEdit(false);
  editKey=L"newTask";
  commitEdit=[this](std::wstring text){if(tasks.add(std::move(text)))saveTasks();};
  SetFocus(hwnd);
 }
 void clearTasks(HWND owner){
  if(tasks.empty())return;
  if(MessageBoxW(owner,L"Remove every task, including completed tasks?",L"Clear task list",
                MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)==IDYES){
   tasks.clear();saveTasks();desktopTaskOffset=dashboardTaskOffset=0;dirty=true;
  }
 }
 void taskMenu(HWND owner,std::uint64_t id,POINT at){
  HMENU menu=CreatePopupMenu();
  if(!menu)return;
  AppendMenuW(menu,MF_STRING,1,L"Delete task");
  const bool prior=dialogOpen;
  dialogOpen=true;
  const auto choice=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,at.x,at.y,0,owner,nullptr);
  dialogOpen=prior;
  DestroyMenu(menu);
  if(choice==1&&tasks.erase(id)){saveTasks();dirty=true;}
 }
 bool taskContextAt(int x,int y){
  const float xx=(x-originX())/scale(),yy=(y-originY())/scale();
  for(const auto& hit:dashboardTaskTargets)if(insideFileRect(hit.bounds,xx,yy)){
   POINT at{x,y};ClientToScreen(hwnd,&at);taskMenu(hwnd,hit.id,at);return true;
  }
  return false;
 }
 void taskContents(Canvas& c,D2D1_RECT_F r,bool desktop,Color ink,Color tint){
  const float x=r.left,w=r.right-r.left,y=r.top;
  c.text(L"Tasks",rect(x,y,w*.45f,21),12,ink,true);
  const auto summary=std::to_wstring(tasks.completed())+L" / "+std::to_wstring(tasks.size());
  c.text(summary,rect(x+w*.48f,y,w*.52f,21),11,tint,false,true);
  c.fill(rect(x,y+22,w,4),rgb(accent,.2f),2);
  if(tasks.completed())c.fill(rect(x,y+22,w*tasks.progress(),4),tint,2);
  auto& offset=desktop?desktopTaskOffset:dashboardTaskOffset;
  const float footer=r.bottom-27;
  const int rows=std::max(0,int((footer-y-32-(commitEdit&&editKey==L"newTask"&&!desktop?20:0))/24));
  const bool pending=desktop&&cfg.num(L"taskPending",0,0,1);
  std::vector<size_t> visible;
  for(size_t j=0;j<tasks.size();++j)if(!pending||!tasks.items()[j].completed)visible.push_back(j);
  const size_t maxOffset=visible.size()>size_t(rows)?visible.size()-size_t(rows):0;
  offset=std::min(offset,maxOffset);
  if(visible.empty()&&rows)c.text(tasks.empty()?L"No tasks":L"All done",rect(x,y+30,w,22),11,muted());
  auto& targets=desktop?desktopTaskTargets:dashboardTaskTargets;
  if(desktop)targets.clear();
  for(int i=0;i<rows&&offset+i<visible.size();++i){
   const auto& item=tasks.items()[visible[offset+i]];
   auto box=rect(x,y+32+24*i,w,22);
   c.fill(box,card(),6);
   c.outline(rect(x+4,box.top+4,14,14),tint,4,1);
   if(item.completed)c.text(L"✓",rect(x+4,box.top+3,14,16),11,tint,true,true);
   c.text(item.text,rect(x+24,box.top,w-27,22),11,item.completed?muted():ink);
   targets.push_back({box,item.id});
   if(!desktop)hits.push_back({box,[this,id=item.id]{if(tasks.toggle(id))saveTasks();}});
  }
  if(!desktop&&commitEdit&&editKey==L"newTask")
   c.text(editBuffer+L" │",rect(x,footer-20,w,18),11,tint);
  const float addWidth=w*.60f;
  if(desktop){
   desktopAddTask=rect(x,footer,addWidth-3,25);desktopClearTasks=rect(x+addWidth,footer,w-addWidth,25);
   c.fill(desktopAddTask,tint,9);c.fill(desktopClearTasks,card(),9);
   c.text(L"+ Add task",desktopAddTask,11,buttonInk(),true,true);
   c.text(L"Clear all",desktopClearTasks,11,ink,false,true);
  }else{
   button(c,x,footer,addWidth-3,25,L"+ Add task",[this]{beginTaskEdit();},true);
   button(c,x+addWidth,footer,w-addWidth,25,L"Clear all",[this]{clearTasks(hwnd);});
   if(maxOffset>0)sliders.push_back({rect(x,y,w,std::max(1.f,footer-y)),{},[this,maxOffset](int steps){
    dashboardTaskOffset=size_t(std::clamp(int(dashboardTaskOffset)-steps,0,int(maxOffset)));dirty=true;
   }});
  }
 }
 std::vector<TaskTarget> desktopTaskTargets;
 D2D1_RECT_F desktopAddTask{},desktopClearTasks{};

 int configuredDuration(int mode) const {
  if(mode==2)return 0;
  return cfg.num(mode==0?L"focusSeconds":L"countdownSeconds",60*(mode==0?focusMinutes:timerMinutes),1,10800);
 }
 di::ClockRun& selectedClock(int mode){return mode==0?focusClock:mode==1?timerClock:stopwatchClock;}
 void setTimerDuration(int mode,int seconds){
  if(mode==2)return;
  auto next=std::clamp(seconds,1,10800);
  cfg.put(mode==0?L"focusSeconds":L"countdownSeconds",next);
  selectedClock(mode).reset();
  dirty=true;
 }
 void beginDurationEdit(int mode){
  if(mode==2)return;
  endEdit(false);
  editKey=L"timerDuration";editAll=true;editBuffer=mm(configuredDuration(mode));
  commitEdit=[this,mode](std::wstring value){
   try{
    size_t used=0;
    auto mins=std::stoi(value,&used),secs=0;
    if(used<value.size()){
     if(value[used]!=L':')return;
     size_t length=0;secs=std::stoi(value.substr(used+1),&length);
     if(used+length+1!=value.size()||secs<0||secs>59)return;
    }
    if(mins<0||mins>180)return;
    setTimerDuration(mode,mins*60+secs);
   }catch(...){}
  };
  SetFocus(hwnd);
 }
 void timerDigits(Canvas& c,D2D1_RECT_F bounds,int mode,double value,bool interactive,Color ink){
  auto shown=mm(value);if(shown.size()<5)shown.insert(shown.begin(),L'0');
  const float cell=(bounds.right-bounds.left)/float(shown.size());
  const float height=bounds.bottom-bounds.top;
  size_t colon=shown.find(L':');
  for(size_t i=0;i<shown.size();++i){
   auto box=rect(bounds.left+i*cell,bounds.top,cell-2,height);
   if(i!=colon){
    c.fill(box,hoverCard(),6);
    c.line(box.left,(box.top+box.bottom)/2.f,box.right,(box.top+box.bottom)/2.f,rgb(0,.24f),1);
    if(interactive&&mode<2){
     const int unit=i<colon?(i+1==colon?60:i+2==colon?600:6000):(i+1==shown.size()?1:10);
     hits.push_back({box,[this,mode]{beginDurationEdit(mode);}});
     sliders.push_back({box,{},[this,mode,unit](int steps){
      setTimerDuration(mode,configuredDuration(mode)+unit*steps);
     }});
    }
   }
   c.text(shown.substr(i,1),box,std::min(26.f,height*.77f),ink,true,true,L"Consolas");
  }
  if(interactive&&editKey==L"timerDuration"&&commitEdit){
   c.fill(bounds,card(),7);c.text(editBuffer+L" │",bounds,16,ink,true,true,L"Consolas");
  }
 }
 void showShellAlert(const std::wstring& message){
  shellAlert=message;shellAlertUntil=clockNow()+5.;
  dislandNotifications.push_front(message);
  if(dislandNotifications.size()>16)dislandNotifications.pop_back();
  if(notificationSide&&IsWindowVisible(notificationSide))InvalidateRect(notificationSide,nullptr,FALSE);
  refreshIdleGeometry();
  NOTIFYICONDATAW notification{sizeof notification};
  notification.hWnd=hwnd;notification.uID=1;notification.uFlags=NIF_INFO;
  wcscpy_s(notification.szInfoTitle,L"DIsland");
  wcsncpy_s(notification.szInfo,message.c_str(),_TRUNCATE);
  notification.dwInfoFlags=NIIF_INFO;
  if(!Shell_NotifyIconW(NIM_MODIFY,&notification))MessageBeep(MB_OK);
  dirty=true;
 }

 struct Alarm {int minute{};bool daily{},enabled{true};int lastDate{};};
 std::vector<Alarm> alarms;
 bool alarmView=false,alarmDaily=false;
 int alarmHour=7,alarmMinute=0;
 void loadAlarms(){
  std::wistringstream stored(cfg.get(L"alarms"));
  Alarm a;
  while(alarms.size()<24&&stored>>a.minute>>a.daily>>a.enabled>>a.lastDate)
   if(a.minute>=0&&a.minute<1440)alarms.push_back(a);
 }
 void saveAlarms(){
  std::wostringstream out;
  for(const auto& a:alarms)out<<a.minute<<L' '<<a.daily<<L' '<<a.enabled<<L' '<<a.lastDate<<L' ';
  cfg.put(L"alarms",out.str());
 }
 void checkAlarms(){
  if(alarms.empty())return;
  SYSTEMTIME time{};GetLocalTime(&time);
  const int minute=time.wHour*60+time.wMinute,date=time.wYear*10000+time.wMonth*100+time.wDay;
  for(auto& a:alarms)if(a.enabled&&minute==a.minute&&a.lastDate!=date){
   a.lastDate=date;if(!a.daily)a.enabled=false;
   saveAlarms();showShellAlert(L"Alarm · "+timefmt(L"HH:mm"));
  }
 }
 void alarmsPanel(Canvas& c,float x,float& y,float w){
  section(c,x,y,w,L"Alarms");
  slider(c,x,y,w,L"Hour",alarmHour,0,23,[this](int value){alarmHour=value;});
  slider(c,x,y,w,L"Minute",alarmMinute,0,59,[this](int value){alarmMinute=value;});
  toggle(c,x,y,w,L"Repeat daily",alarmDaily,[this]{alarmDaily=!alarmDaily;});
  button(c,x,y,w,31,L"Add alarm",[this]{if(alarms.size()<24){alarms.push_back({alarmHour*60+alarmMinute,alarmDaily});saveAlarms();}},true);y+=39;
  for(size_t i=0;i<alarms.size();++i){
   const auto a=alarms[i];
   wchar_t label[24]{};swprintf(label,std::size(label),L"%02d:%02d",a.minute/60,a.minute%60);
   button(c,x,y,w-82,32,std::wstring(label)+(a.daily?L" · Daily":L" · Once")+(a.enabled?L" · On":L" · Off"),
    [this,i]{alarms[i].enabled=!alarms[i].enabled;saveAlarms();},a.enabled);
   button(c,x+w-76,y,76,32,L"Delete",[this,i]{alarms.erase(alarms.begin()+i);saveAlarms();});y+=38;
  }
 }
 double colorSampleAt=0;
 std::wstring sampledColor;
 D2D1_COLOR_F sampledSwatch{};
 bool endpointBoost=false;
 void volumeBoostSettings(Canvas& c,float x,float& y,float w){
  auto device=endpoint();
  float minimum=0.f,maximum=0.f,step=0.f,current=0.f;
  const bool supported=device&&SUCCEEDED(device->GetVolumeRange(&minimum,&maximum,&step))&&maximum>0.f&&
   SUCCEEDED(device->GetMasterVolumeLevel(&current));
  const int limit=supported?int(std::min(200.f,std::floor(100.f*std::pow(10.f,maximum/20.f)))):100;
  if(limit<=100){
   c.text(L"Volume boost · this output has no positive gain range",rect(x,y,w,25),11,muted());y+=30;
   return;
  }
  toggle(c,x,y,w,L"Volume boost",endpointBoost,[this]{
   endpointBoost=!endpointBoost;
   if(!endpointBoost)if(auto output=endpoint()){
    float value=0.f,low=0.f,high=0.f,increment=0.f;
    if(SUCCEEDED(output->GetMasterVolumeLevel(&value))&&value>0.f&&
       SUCCEEDED(output->GetVolumeRange(&low,&high,&increment))&&low<=0.f)
     output->SetMasterVolumeLevel(0.f,nullptr);
   }
  });
  if(endpointBoost){
   const int gain=int(std::min(float(limit),std::round(100.f*std::pow(10.f,std::max(0.f,current)/20.f))));
   slider(c,x,y,w,L"Output gain (%)",gain,100,limit,[](int value){
    if(auto output=endpoint()){
     float low=0.f,high=0.f,increment=0.f;
     if(SUCCEEDED(output->GetVolumeRange(&low,&high,&increment))&&high>0.f){
      const float db=20.f*std::log10(value/100.f);
      output->SetMasterVolumeLevel(std::clamp(db,low,high),nullptr);
     }
    }
   });
  }
 }
 void finishColorSample(){
  if(!colorSampleAt||clockNow()<colorSampleAt)return;
  colorSampleAt=0;
  POINT p{};GetCursorPos(&p);
  HDC display=GetDC(nullptr);
  if(!display)return;
  const auto pixel=GetPixel(display,p.x,p.y);
  ReleaseDC(nullptr,display);
  if(pixel==CLR_INVALID){showShellAlert(L"Could not sample this pixel");return;}
  wchar_t hex[10]{};
  swprintf(hex,std::size(hex),L"#%02X%02X%02X",unsigned(GetRValue(pixel)),unsigned(GetGValue(pixel)),unsigned(GetBValue(pixel)));
  sampledColor=hex;
  sampledSwatch=rgb((unsigned(GetRValue(pixel))<<16)|(unsigned(GetGValue(pixel))<<8)|GetBValue(pixel));
  copyClip(hwnd,di::ClipItem::fromText(sampledColor));
  showShellAlert(L"Sampled "+sampledColor);
  if(settingsWindow)InvalidateRect(settingsWindow,nullptr,FALSE);
 }
 struct ClosableApp {HWND window;DWORD pid;FILETIME created;std::wstring name;};
 std::vector<ClosableApp> boostApps;
 bool boostDialog=false,showBoostApps=false;
 std::wstring boostStatus;
 static bool snapshotOptionalApp(HWND window,ClosableApp& entry){
  DWORD pid=0,session=0,ownSession=0;
  if(!GetWindowThreadProcessId(window,&pid)||pid==GetCurrentProcessId()||
     !ProcessIdToSessionId(pid,&session)||!ProcessIdToSessionId(GetCurrentProcessId(),&ownSession)||session!=ownSession)
   return false;
  if(!IsWindowVisible(window)||!IsIconic(window)||GetWindow(window,GW_OWNER))return false;
  const auto executable=processImage(pid);
  constexpr std::wstring_view optionalApps[]={L"chrome.exe",L"msedge.exe",L"firefox.exe",L"spotify.exe",
   L"vlc.exe",L"discord.exe",L"notepad.exe",L"photos.exe",L"microsoft.photos.exe"};
  if(std::find(std::begin(optionalApps),std::end(optionalApps),std::wstring_view(executable))==std::end(optionalApps))return false;
  HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
  if(!process)return false;
  FILETIME started{},ended{},kernel{},user{};
  const bool ok=GetProcessTimes(process,&started,&ended,&kernel,&user)!=FALSE;
  CloseHandle(process);
  if(!ok)return false;
  wchar_t title[180]{};
  if(!GetWindowTextW(window,title,static_cast<int>(std::size(title))))return false;
  entry={window,pid,started,executable+L" · "+title};
  return true;
 }
 void prepareBoost(){
  boostApps.clear();showBoostApps=false;boostDialog=true;boostStatus.clear();
  EnumWindows([](HWND window,LPARAM output)->BOOL{
   auto& list=*reinterpret_cast<std::vector<ClosableApp>*>(output);
   if(list.size()>=24)return FALSE;
   ClosableApp entry{};
   if(snapshotOptionalApp(window,entry))list.push_back(std::move(entry));
   return TRUE;
  },reinterpret_cast<LPARAM>(&boostApps));
 }
 void applyBoost(){
  size_t sent=0;
  for(const auto& original:boostApps){
   ClosableApp current{};
   if(snapshotOptionalApp(original.window,current)&&current.pid==original.pid&&
      !CompareFileTime(&current.created,&original.created)&&PostMessageW(original.window,WM_CLOSE,0,0))++sent;
  }
  boostStatus=L"Asked "+std::to_wstring(sent)+L" minimized windows to close.";
  boostDialog=false;boostApps.clear();dirty=true;
 }
 void systemTools(Canvas& c,float x,float& y,float w){
  if(!sampledColor.empty()&&cfg.num(L"showPicker",1,0,1)){
   c.fill(rect(x+2,y+4,22,22),sampledSwatch,5);
   c.text(sampledColor,rect(x+32,y,w-105,30),12,text());
   button(c,x+w-70,y,70,30,L"Copy",[this]{copyClip(hwnd,di::ClipItem::fromText(sampledColor));});y+=36;
  }
  if(boostDialog){
   c.text(boostApps.empty()?L"No eligible minimized apps":L"Close "+std::to_wstring(boostApps.size())+L" minimized app windows?",rect(x,y,w,25),12,text(),true);y+=30;
   button(c,x,y,w*.45f-4,29,showBoostApps?L"Hide processes":L"Show processes",[this]{showBoostApps=!showBoostApps;});
   button(c,x+w*.45f,y,w*.26f-4,29,L"Cancel",[this]{boostDialog=false;boostApps.clear();});
   if(!boostApps.empty())button(c,x+w*.71f,y,w*.29f,29,L"Confirm",[this]{applyBoost();},true);
   y+=35;
   if(showBoostApps)for(const auto& a:boostApps){c.text(L"PID "+std::to_wstring(a.pid)+L" · "+a.name,rect(x+4,y,w-8,22),11,muted());y+=24;}
  }
  if(!boostStatus.empty()){c.text(boostStatus,rect(x,y,w,24),11,muted());y+=27;}
  if(alarmView)alarmsPanel(c,x,y,w);
 }
 void controlsSettings(Canvas& c,float x,float& y,float w){
  section(c,x,y,w,L"Show on Controls");
  auto option=[&](const wchar_t* key,const wchar_t* label){
   toggle(c,x,y,w,label,cfg.num(key,1,0,1)!=0,[this,key]{
    cfg.put(key,1-cfg.num(key,1,0,1));boostDialog=alarmView=false;dirty=true;
   });
  };
  option(L"showPicker",L"Screen color picker");option(L"showGame",L"Windows Game Mode");
  option(L"showBoost",L"Review minimized apps");option(L"showAlerts",L"Notifications");
  option(L"showAlarms",L"Alarms");
  section(c,x,y,w,L"Audio output");volumeBoostSettings(c,x,y,w);
 }
