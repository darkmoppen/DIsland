 // All Windows session and accessibility calls run on the media worker.
 std::atomic<bool> onlyMusic{false};
 std::condition_variable wake;
 std::wstring commandSource,notice;
 std::wstring takeNotice(){std::lock_guard g(lock);return std::exchange(notice,{});}
 void report(const std::wstring& message){std::lock_guard g(lock);notice=message;}
 using Session=GlobalSystemMediaTransportControlsSession;
 static Session selectSession(const GlobalSystemMediaTransportControlsSessionManager& manager,bool musicOnly){
  auto current=manager.GetCurrentSession();
  if(!musicOnly)return current;
  Session best{nullptr};int score=0;
  auto consider=[&](const Session& candidate,bool preferred){
   if(!candidate)return;
   try{
    auto id=std::wstring(candidate.SourceAppUserModelId());
    if(di::browserSource(id))return;
    const auto playback=candidate.GetPlaybackInfo();
    auto kind=playback.PlaybackType();
    using Type=winrt::Windows::Media::MediaPlaybackType;
    if(!di::musicSource(id,kind&&kind.Value()==Type::Music,kind&&kind.Value()==Type::Video))return;
    int rank=1+int(preferred)+(playback.PlaybackStatus()==GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing?2:0);
    if(rank>score){best=candidate;score=rank;}
   }catch(const winrt::hresult_error&){}
  };
  consider(current,true);
  if(score<4)for(auto const& item:manager.GetSessions())consider(item,false);
  return best;
 }
 // When SMTC explicitly rejects a toggle, invoke only one unambiguous,
 // visible, named button owned by the selected native music application.
 static bool playerButton(const std::wstring& source,bool shuffle){
  const auto id=di::lower(source);
  if(id.empty()||di::browserSource(id))return false;
  std::wstring exe;
  for(auto name:{L"metrolist",L"spotify",L"musicbee",L"foobar2000",L"applemusic",L"tidal",L"deezer",L"itunes",L"aimp"}){
   if(id.find(name)!=id.npos){exe=std::wstring(name)+L".exe";break;}
  }
  if(exe.empty())return false;
  HWND target=nullptr;DWORD targetPid=0;
  for(HWND h=GetTopWindow(nullptr);h;h=GetWindow(h,GW_HWNDNEXT)){
   if(!IsWindowVisible(h)||IsIconic(h)||GetWindow(h,GW_OWNER))continue;
   DWORD pid=0;GetWindowThreadProcessId(h,&pid);
   if(!pid||processImage(pid)!=exe)continue;
   if(target)return false;
   target=h;targetPid=pid;
  }
  if(!target)return false;
  ComPtr<IUIAutomation> api;ComPtr<IUIAutomationElement> root,match;
  if(FAILED(CoCreateInstance(__uuidof(CUIAutomation),nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&api)))||
     FAILED(api->ElementFromHandle(target,&root))||!root)return false;
  VARIANT v{};v.vt=VT_I4;v.lVal=UIA_ButtonControlTypeId;
  ComPtr<IUIAutomationCondition> buttons;ComPtr<IUIAutomationElementArray> list;
  if(FAILED(api->CreatePropertyCondition(UIA_ControlTypePropertyId,v,&buttons))||
     FAILED(root->FindAll(TreeScope_Descendants,buttons.Get(),&list))||!list)return false;
  int count=0;if(FAILED(list->get_Length(&count))||count>400)return false;
  for(int i=0;i<count;++i){
   ComPtr<IUIAutomationElement> el;
   if(FAILED(list->GetElement(i,&el))||!el)continue;
   BSTR name=nullptr;el->get_CurrentName(&name);if(!name)continue;
   auto label=di::lower(name);SysFreeString(name);
   if(!di::transportLabel(label,shuffle))continue;
   BOOL enabled=FALSE,offscreen=TRUE;int pid=0;
   el->get_CurrentProcessId(&pid);el->get_CurrentIsEnabled(&enabled);el->get_CurrentIsOffscreen(&offscreen);
   if(!enabled||offscreen||DWORD(pid)!=targetPid)continue;
   if(match)return false;
   match=el;
  }
  if(!match)return false;
  ComPtr<IUIAutomationInvokePattern> invoke;
  if(SUCCEEDED(match->GetCurrentPatternAs(UIA_InvokePatternId,IID_PPV_ARGS(&invoke)))&&invoke)return SUCCEEDED(invoke->Invoke());
  ComPtr<IUIAutomationTogglePattern> toggle;
  return SUCCEEDED(match->GetCurrentPatternAs(UIA_TogglePatternId,IID_PPV_ARGS(&toggle)))&&toggle&&SUCCEEDED(toggle->Toggle());
 }
 void changeMode(const Session& session,const std::wstring& source,int cmd,double value){
  const bool shuffle=cmd==4;
  bool ok=false;
  try{
   ok=shuffle?session.TryChangeShuffleActiveAsync(value!=0).get():
      session.TryChangeAutoRepeatModeAsync(static_cast<winrt::Windows::Media::MediaPlaybackAutoRepeatMode>(int(value))).get();
  }catch(const winrt::hresult_error&){}
  if(ok)return;
  if(playerButton(source,shuffle))report(shuffle?L"Shuffle sent to player":L"Repeat sent to player");
  else report(shuffle?L"Player declined shuffle. Open its queue and retry.":L"Player declined repeat. Open its queue and retry.");
 }
