 di::AwakeSession awake;
 D2D1_RECT_F awakeTile{};
 double awakeNext=0;
 EXECUTION_STATE awakeFlags=ES_CONTINUOUS;
 bool awakeError=false;
 int awakeMinutes(){return cfg.num(L"awakeMinutes",60,0,120);}
 void syncAwake(bool force=false){
  const auto now=clockNow();
  if(!force&&now<awakeNext)return;
  awakeNext=now+1;
  if(!awake.active&&!awake.manual&&!recorder.running()&&awakeFlags==ES_CONTINUOUS&&!awake.suppressed&&!awakeError){
   if(force)dirty=true;
   return;
  }
  SYSTEM_POWER_STATUS ps{};
  const bool battery=GetSystemPowerStatus(&ps)&&ps.ACLineStatus==0;
  const bool was=awake.active,previousError=awakeError;
  const bool keep=awake.update(now,recorder.running(),cfg.num(L"awakeRecord",1,0,1)!=0,battery,cfg.num(L"awakeBattery",0,0,1)!=0);
  EXECUTION_STATE flags=ES_CONTINUOUS;
  if(keep)flags|=ES_SYSTEM_REQUIRED|(cfg.num(L"awakeScreen",1,0,1)?ES_DISPLAY_REQUIRED:0);
  awakeError=false;
  if(flags!=awakeFlags){
   if(SetThreadExecutionState(flags))awakeFlags=flags;
   else awakeError=true;
  }
  if(force||was!=keep||previousError!=awakeError||(keep&&page==8&&expanded))dirty=true;
 }
 void toggleAwake(){
  if(awake.active)awake.disable();else awake.enable(clockNow(),awakeMinutes());
  syncAwake(true);
  if(!awake.active&&!awake.suppressed)showShellAlert(L"Keep Awake is disabled on battery");
 }
 std::wstring awakeLabel(){
  if(awakeError)return L"Power request failed";
  if(!awake.active)return L"Off · Right-click";
  if(!awake.manual)return L"Recording";
  return awake.until?std::to_wstring(std::max(1,int(std::ceil((awake.until-clockNow())/60))))+L" min left":L"Until disabled";
 }
 bool awakeContext(int x,int y){
  if(!expanded||page!=8||controlView||quickOpen||navOnly||!insideFileRect(awakeTile,(x-originX())/scale(),(y-originY())/scale()))return false;
  auto menu=CreatePopupMenu();if(!menu)return false;
  constexpr int mins[]={15,30,60,120,0};
  const wchar_t* names[]={L"15 minutes",L"30 minutes",L"1 hour",L"2 hours",L"Until disabled"};
  for(int i=0;i<5;++i)AppendMenuW(menu,MF_STRING|(awakeMinutes()==mins[i]?MF_CHECKED:0),i+1,names[i]);
  AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
  const wchar_t* keys[]={L"awakeScreen",L"awakeRecord",L"awakeBattery"};
  const wchar_t* labels[]={L"Keep display on",L"While recording",L"Disable on battery"};
  for(int i=0;i<3;++i)AppendMenuW(menu,MF_STRING|(cfg.num(keys[i],i==2?0:1,0,1)?MF_CHECKED:0),10+i,labels[i]);
  const int action=capturePopup(menu);
  if(action>=1&&action<=5){cfg.put(L"awakeMinutes",mins[action-1]);awake.enable(clockNow(),mins[action-1]);}
  if(action>=10&&action<=12){auto k=keys[action-10];cfg.put(k,1-cfg.num(k,action==12?0:1,0,1));}
  syncAwake(true);return true;
 }
