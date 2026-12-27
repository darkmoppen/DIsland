 static void sendWindowsShortcut(WORD key){
  INPUT input[4]{};
  for(auto& event:input)event.type=INPUT_KEYBOARD;
  input[0].ki.wVk=VK_LWIN;input[1].ki.wVk=key;
  input[2].ki.wVk=key;input[2].ki.dwFlags=KEYEVENTF_KEYUP;
  input[3].ki.wVk=VK_LWIN;input[3].ki.dwFlags=KEYEVENTF_KEYUP;
  SendInput(4,input,sizeof(INPUT));
 }
 bool windows11Shell(){
  static const bool newer=[]{
   const auto version=reg(HKEY_LOCAL_MACHINE,L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",L"CurrentBuildNumber");
   try{return std::stoi(version)>=22000;}catch(...){return false;}
  }();
  return newer;
 }
 void openNativeNotifications(bool quick){
  sendWindowsShortcut(quick||!windows11Shell()?'A':'N');
 }
 HWND notificationSide{};
 std::unique_ptr<Canvas> notificationCanvas;
 std::vector<Hit> sideHits;
 std::vector<SlideHit> sideSliders;
 std::optional<SlideHit> sideDrag;
 std::deque<std::wstring> dislandNotifications;
 float sideScroll=0,sideScrollMax=0;

 void drawNotificationSide(){
  if(!notificationCanvas)return;
  auto& c=*notificationCanvas;c.begin();
  const float w=c.W(),h=c.H(),x=12,width=w-24;
  c.fill(rect(0,0,w,h),rgb(colors().panel),22);
  c.text(L"Notifications",rect(x,9,width-43,34),16,text(),true);
  sideHits.clear();sideSliders.clear();
  const auto sideButton=[&](D2D1_RECT_F bounds,const std::wstring& label,std::function<void()> action,bool active=false){
   c.fill(bounds,active?ac():card(),10);
   c.text(label,bounds,11,active?buttonInk():text(),active,true);
   sideHits.push_back({bounds,std::move(action)});
  };
  sideButton(rect(w-44,12,29,28),L"×",[this]{ShowWindow(notificationSide,SW_HIDE);});
  const float top=50.f,bottom=std::max(top,h-10.f);
  c.d->PushAxisAlignedClip(rect(x,top,width,bottom-top),D2D1_ANTIALIAS_MODE_ALIASED);
  const size_t firstControl=sideHits.size();
  float y=top-sideScroll;
  if(dislandNotifications.empty()){
   c.text(L"No DIsland alerts",rect(x,y,width,31),12,muted());y+=35;
  }else{
   for(size_t i=0;i<std::min<size_t>(2,dislandNotifications.size());++i){
    auto bounds=rect(x,y,width,33);c.fill(bounds,card(),10);
    c.text(dislandNotifications[i],rect(x+9,y,width-18,33),11,text());y+=37;
   }
   sideButton(rect(x,y,width,25),L"Clear DIsland alerts",[this]{dislandNotifications.clear();});y+=30;
  }
  sideButton(rect(x,y,width,29),L"Open Windows notifications",[this]{
   ShowWindow(notificationSide,SW_HIDE);openNativeNotifications(false);
  });
  y+=38;
  c.text(L"Quick controls",rect(x,y,width,24),12,text(),true);y+=26;
  auto state=controlService.get();
  const auto speaker=audioInfo(),mic=audioInfo(eCapture);
  const auto level=[&](const std::wstring& label,int value,std::function<void(float)> change){
   c.text(label,rect(x,y,width-44,17),11,muted());
   c.text(value<0?L"—":std::to_wstring(value)+L"%",rect(x+width-42,y,42,17),11,ac(),true,true);
   auto bounds=rect(x,y+18,width,21);const float fraction=std::clamp(value/100.f,0.f,1.f);
   c.fill(rect(x,y+26,width,5),rgb(accent,.20f),3);
   if(value>=0){
    c.fill(rect(x,y+26,width*fraction,5),ac(),3);
    c.dot(x+width*fraction,y+28.5f,5,ac());sideSliders.push_back({bounds,std::move(change),{}});
   }
   y+=41;
  };
  level(L"Volume",speaker.volume,[](float value){if(auto device=endpoint())device->SetMasterVolumeLevelScalar(value,nullptr);});
  level(L"Brightness",state.brightness,[this](float value){controlService.changeBrightness(int(std::lround(value*100)));});
  level(L"Microphone",mic.volume,[](float value){if(auto device=endpoint(eCapture))device->SetMasterVolumeLevelScalar(value,nullptr);});
  const float cell=(width-12)/3;
  sideButton(rect(x,y,cell,34),state.wifi.radio==1?L"Wi-Fi · On":L"Wi-Fi",[this]{
   ShowWindow(notificationSide,SW_HIDE);navigate(8);controlView=1;controlService.scanWifi();
  },state.wifi.radio==1);
  sideButton(rect(x+cell+6,y,cell,34),state.bt.radio==1?L"Bluetooth · On":L"Bluetooth",[this]{
   ShowWindow(notificationSide,SW_HIDE);navigate(8);controlView=2;controlService.scanBt();
  },state.bt.radio==1);
  const auto settingsLink=[&](int column,const wchar_t* label,const wchar_t* target){
   sideButton(rect(x+column*(cell+6),y,cell,34),label,[this,target]{
    if(launchShellApp(target))ShowWindow(notificationSide,SW_HIDE);
   });
  };
  settingsLink(2,L"Airplane mode ↗",L"ms-settings:network-airplanemode");
  y+=40;
  settingsLink(0,L"Night light ↗",L"ms-settings:nightlight");
  settingsLink(1,L"Sound ↗",L"ms-settings:sound");
  settingsLink(2,L"Settings ↗",L"ms-settings:");
  y+=42;
  sideButton(rect(x,y,width,32),windows11Shell()?L"Open Windows Quick settings":L"Open Windows Action Center",[this]{
   ShowWindow(notificationSide,SW_HIDE);openNativeNotifications(true);
  });
  y+=34;
  c.d->PopAxisAlignedClip();
  for(size_t i=firstControl;i<sideHits.size();++i){
   sideHits[i].r.top=std::max(top,sideHits[i].r.top);sideHits[i].r.bottom=std::min(bottom,sideHits[i].r.bottom);
  }
  for(auto& slider:sideSliders){
   slider.r.top=std::max(top,slider.r.top);slider.r.bottom=std::min(bottom,slider.r.bottom);
  }
  sideScrollMax=std::max(0.f,y+sideScroll-bottom);
  if(sideScrollMax>0.f){
   const float track=bottom-top,thumb=track*track/(track+sideScrollMax);
   c.fill(rect(w-6,top+std::min(1.f,sideScroll/sideScrollMax)*(track-thumb),3,thumb),ac(),2);
  }
  if(sideScroll>sideScrollMax){sideScroll=sideScrollMax;InvalidateRect(notificationSide,nullptr,FALSE);}
  c.end();
 }
 static LRESULT CALLBACK notificationSideProc(HWND window,UINT message,WPARAM key,LPARAM param){
  if(message==WM_NCCREATE)SetWindowLongPtrW(window,GWLP_USERDATA,(LONG_PTR)reinterpret_cast<CREATESTRUCTW*>(param)->lpCreateParams);
  auto* app=reinterpret_cast<App*>(GetWindowLongPtrW(window,GWLP_USERDATA));
  if(!app)return DefWindowProcW(window,message,key,param);
  const float dpi=GetDpiForWindow(window)/96.f;
  const float x=GET_X_LPARAM(param)/dpi,y=GET_Y_LPARAM(param)/dpi;
  switch(message){
   case WM_ERASEBKGND:return 1;
   case WM_PAINT:{
    PAINTSTRUCT paint{};BeginPaint(window,&paint);
    try{app->drawNotificationSide();}catch(...){ShowWindow(window,SW_HIDE);}
    EndPaint(window,&paint);return 0;
   }
   case WM_LBUTTONDOWN:
    for(const auto& slider:app->sideSliders)if(insideFileRect(slider.r,x,y)){
     app->sideDrag=slider;SetCapture(window);
     slider.change(std::clamp((x-slider.r.left)/(slider.r.right-slider.r.left),0.f,1.f));
     InvalidateRect(window,nullptr,FALSE);return 0;
    }
    return 0;
   case WM_MOUSEMOVE:
    if(app->sideDrag){
     const auto& item=*app->sideDrag;
     item.change(std::clamp((x-item.r.left)/(item.r.right-item.r.left),0.f,1.f));
     InvalidateRect(window,nullptr,FALSE);
    }
    return 0;
   case WM_CAPTURECHANGED:app->sideDrag.reset();return 0;
   case WM_MOUSEWHEEL:
    app->sideScroll=std::clamp(app->sideScroll-GET_WHEEL_DELTA_WPARAM(key)*.4f,0.f,app->sideScrollMax);
    InvalidateRect(window,nullptr,FALSE);return 0;
   case WM_LBUTTONUP:
    if(app->sideDrag){app->sideDrag.reset();ReleaseCapture();return 0;}
    for(const auto& hit:app->sideHits)if(insideFileRect(hit.r,x,y)){
     auto action=hit.action;action();InvalidateRect(window,nullptr,FALSE);break;
    }
    return 0;
   case WM_KEYDOWN:if(key==VK_ESCAPE){ShowWindow(window,SW_HIDE);return 0;}break;
   case WM_ACTIVATE:if(LOWORD(key)==WA_INACTIVE&&!app->sideDrag)ShowWindow(window,SW_HIDE);return 0;
   case WM_CLOSE:ShowWindow(window,SW_HIDE);return 0;
   case WM_DESTROY:app->notificationCanvas.reset();app->notificationSide=nullptr;return 0;
  }
  return DefWindowProcW(window,message,key,param);
 }
 void openNotificationSide(){
  if(notificationSide&&IsWindowVisible(notificationSide)){ShowWindow(notificationSide,SW_HIDE);return;}
  if(!notificationSide){
   const auto instance=GetModuleHandleW(nullptr);
   WNDCLASSW wc{};wc.hInstance=instance;wc.lpfnWndProc=notificationSideProc;
   wc.lpszClassName=L"DIslandNotifications";wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);RegisterClassW(&wc);
   notificationSide=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOREDIRECTIONBITMAP|WS_EX_TOPMOST,
    wc.lpszClassName,L"DIsland Notifications",WS_POPUP,monitor.left,monitor.top,320,450,nullptr,nullptr,instance,this);
   if(!notificationSide)return;
   try{notificationCanvas=std::make_unique<Canvas>(gfx,notificationSide);}
   catch(...){DestroyWindow(notificationSide);return;}
  }
  const float dpi=GetDpiForWindow(notificationSide)/96.f;
  const int width=std::min(int(328*dpi),int(monitor.right-monitor.left)-16);
  const int height=std::min(int(480*dpi),int(monitor.bottom-monitor.top)-16);
  if(width<1||height<1)return;
  sideScroll=0;
  SetWindowPos(notificationSide,HWND_TOPMOST,monitor.left+8,monitor.top+8,width,height,SWP_SHOWWINDOW);
  SetForegroundWindow(notificationSide);
  controlService.refreshBrightness();controlService.scanWifi(false);controlService.scanBt();
  InvalidateRect(notificationSide,nullptr,FALSE);
 }
