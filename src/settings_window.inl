 HWND settingsWindow{};
 std::unique_ptr<Canvas> settingsCanvas;
 std::vector<Hit> settingsHits;
 std::vector<SlideHit> settingsSliders;
 std::optional<SlideHit> settingsDrag;
 float settingsScroll=0,settingsScrollMax=0;

 void drawSettingsWindow(){
  if(!settingsCanvas)return;
  auto& c=*settingsCanvas;
  c.begin();
  const float w=c.W(),h=c.H();
  const bool blurred=material==di::GlassMaterial&&c.glass(glassPath,rect(0,0,w,h),0,14);
  c.fill(rect(0,0,w,h),rgb(colors().panel,blurred?.87f:1.f));
  // The panel and the standalone window share the settings controls. Each
  // window owns its hit targets and scrolling, so repainting either is safe.
  std::swap(hits,settingsHits);
  std::swap(sliders,settingsSliders);
  std::swap(scroll,settingsScroll);
  const bool wasInside=pointerInside;
  const POINT oldPointer=pointer;
  struct RestoreSettingsContext{
   App& app;
   bool inside;
   POINT point;
   ~RestoreSettingsContext(){
    app.pointer=point;app.pointerInside=inside;
    std::swap(app.scroll,app.settingsScroll);
    std::swap(app.hits,app.settingsHits);
    std::swap(app.sliders,app.settingsSliders);
   }
  } context{*this,wasInside,oldPointer};
  GetCursorPos(&pointer);
  ScreenToClient(settingsWindow,&pointer);
  RECT client{};
  GetClientRect(settingsWindow,&client);
  pointerInside=PtInRect(&client,pointer)!=FALSE;
  const float mainScale=scale();
  const float settingsScale=GetDpiForWindow(settingsWindow)/96.f;
  pointer.x=LONG(pointer.x*mainScale/settingsScale);
  pointer.y=LONG(pointer.y*mainScale/settingsScale);
  hits.clear();
  sliders.clear();
  float head=12.f;
  const bool rail=w>=650&&h>=410;
  const float left=rail?193.f:18.f;
  if(rail){
   c.fill(rect(0,0,174,h),rgb(colors().card,.55f));
   c.line(174,0,174,h,rgb(colors().muted,.16f),1);
   settingsNavigation(c,11,head,152,true);head=9;
  }else settingsNavigation(c,18,head,w-36);
  const size_t fixed=hits.size();
  const float top=head+6,bottom=h-10;
  if(bottom>top){
   c.d->PushAxisAlignedClip(rect(left-4,top,w-left-10,bottom-top),D2D1_ANTIALIAS_MODE_ALIASED);
   float y=top-scroll;
   settings(c,left,y,w-left-22);
   c.d->PopAxisAlignedClip();
   settingsScrollMax=std::max(0.f,y+scroll-bottom);
   for(size_t i=fixed;i<hits.size();++i){
    hits[i].r.top=std::max(top,hits[i].r.top);
    hits[i].r.bottom=std::min(bottom,hits[i].r.bottom);
   }
   for(auto& slider:sliders){
    slider.r.top=std::max(top,slider.r.top);
    slider.r.bottom=std::min(bottom,slider.r.bottom);
   }
   if(settingsScrollMax>0){
    const float track=bottom-top;
    const float thumb=std::max(18.f,track*track/(track+settingsScrollMax));
    c.fill(rect(w-11,top+std::clamp(scroll/settingsScrollMax,0.f,1.f)*(track-thumb),3,thumb),ac(),2);
   }
  }
  if(scroll>settingsScrollMax){
   scroll=settingsScrollMax;
   InvalidateRect(settingsWindow,nullptr,FALSE);
  }
  c.end();
 }

 static LRESULT CALLBACK settingsProc(HWND window,UINT message,WPARAM key,LPARAM param){
  if(message==WM_NCCREATE)SetWindowLongPtrW(window,GWLP_USERDATA,(LONG_PTR)reinterpret_cast<CREATESTRUCTW*>(param)->lpCreateParams);
  auto* app=reinterpret_cast<App*>(GetWindowLongPtrW(window,GWLP_USERDATA));
  if(!app)return DefWindowProcW(window,message,key,param);
  const auto repaint=[&]{InvalidateRect(window,nullptr,FALSE);};
  const float dpi=GetDpiForWindow(window)/96.f;
  const float x=GET_X_LPARAM(param)/dpi,y=GET_Y_LPARAM(param)/dpi;
  const auto inside=[&](const D2D1_RECT_F& r){
   return app->validFocusRect(r)&&x>=r.left&&x<=r.right&&y>=r.top&&y<=r.bottom;
  };
  switch(message){
   case WM_ERASEBKGND:return 1;
   case WM_PAINT:{
    PAINTSTRUCT p{};BeginPaint(window,&p);
    try{app->drawSettingsWindow();}catch(...){OutputDebugStringW(L"DIsland settings paint failed");}
    EndPaint(window,&p);return 0;
   }
   case WM_SIZE:repaint();return 0;
   case WM_DPICHANGED:{
    const auto r=reinterpret_cast<const RECT*>(param);
    SetWindowPos(window,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOACTIVATE|SWP_NOZORDER);
    return 0;
   }
   case WM_GETMINMAXINFO:{
    auto* info=reinterpret_cast<MINMAXINFO*>(param);
    info->ptMinTrackSize={LONG(430*dpi),LONG(300*dpi)};return 0;
   }
   case WM_MOUSEWHEEL:
    app->settingsScroll=std::clamp(app->settingsScroll-GET_WHEEL_DELTA_WPARAM(key)*.42f,0.f,app->settingsScrollMax);
    repaint();return 0;
   case WM_LBUTTONDOWN:
    for(const auto& slider:app->settingsSliders)if(inside(slider.r)&&slider.change){
     app->endEdit(true);app->settingsDrag=slider;SetCapture(window);
     slider.change(std::clamp((x-slider.r.left)/(slider.r.right-slider.r.left),0.f,1.f));repaint();break;
    }
    return 0;
   case WM_MOUSEMOVE:
    if(app->settingsDrag){const auto slider=*app->settingsDrag;slider.change(std::clamp((x-slider.r.left)/(slider.r.right-slider.r.left),0.f,1.f));}
    repaint();return 0;
   case WM_CAPTURECHANGED:app->settingsDrag.reset();return 0;
   case WM_LBUTTONUP:
    if(app->settingsDrag){app->settingsDrag.reset();ReleaseCapture();return 0;}
    for(auto it=app->settingsHits.rbegin();it!=app->settingsHits.rend();++it)if(inside(it->r)){
     auto action=it->action;
     const int group=app->settingsGroup,selected=app->widgetSelected,music=app->musicGroup;
     const bool editing=app->widgetEditing;
     action();
     if(group!=app->settingsGroup||selected!=app->widgetSelected||music!=app->musicGroup||editing!=app->widgetEditing)
      app->settingsScroll=0;
     if(app->commitEdit&&IsWindowVisible(window)){SetActiveWindow(window);SetFocus(window);}
     app->dirty=true;repaint();break;
    }
    return 0;
   case WM_CHAR:
    if(app->commitEdit){SendMessageW(app->hwnd,message,key,param);repaint();}
    return 0;
   case WM_KEYDOWN:
    if(key==VK_ESCAPE){if(app->commitEdit)app->endEdit(false);else ShowWindow(window,SW_HIDE);repaint();return 0;}
    if(key=='A'&&GetKeyState(VK_CONTROL)<0&&app->commitEdit){app->editAll=true;repaint();return 0;}
    break;
   case WM_CLOSE:app->endEdit(true);ShowWindow(window,SW_HIDE);return 0;
   case WM_DESTROY:app->settingsCanvas.reset();app->settingsWindow=nullptr;return 0;
  }
  return DefWindowProcW(window,message,key,param);
 }

 void openSettingsWindow(){
  endEdit(true);
  if(expanded||navOnly)collapse(true);
  if(!settingsWindow){
   const auto instance=GetModuleHandleW(nullptr);
   WNDCLASSW wc{};wc.hInstance=instance;wc.lpfnWndProc=settingsProc;
   wc.lpszClassName=L"DIslandSettings";wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
   wc.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(101));RegisterClassW(&wc);
   const float dpi=scale();
   const int w=std::min(int(760*dpi),int(monitor.right-monitor.left));
   const int h=std::min(int(580*dpi),int(monitor.bottom-monitor.top));
   settingsWindow=CreateWindowExW(WS_EX_NOREDIRECTIONBITMAP,wc.lpszClassName,L"DIsland Settings",
    WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,monitor.left+(monitor.right-monitor.left-w)/2,
    monitor.top+(monitor.bottom-monitor.top-h)/2,w,h,nullptr,nullptr,instance,this);
   if(!settingsWindow)return;
   try{settingsCanvas=std::make_unique<Canvas>(gfx,settingsWindow);}
   catch(...){DestroyWindow(settingsWindow);return;}
  }
  settingsScroll=0;
  if(!IsWindowVisible(settingsWindow)){
   try{drawSettingsWindow();}catch(...){status=L"Could not render Settings";return;}
  }
  ShowWindow(settingsWindow,IsIconic(settingsWindow)?SW_RESTORE:SW_SHOW);
  SetForegroundWindow(settingsWindow);
  InvalidateRect(settingsWindow,nullptr,FALSE);
 }
