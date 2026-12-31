 int focusWidgetMode=0;
 HWND widgetSizing{};
 POINT widgetResizeStart{};
 RECT widgetResizeBounds{};
 bool desktopWidgetsWereFront=false;

 POINT initialWidgetPosition(int kind){
  MONITORINFO info{sizeof info};
  if(!GetMonitorInfoW(MonitorFromWindow(hwnd,MONITOR_DEFAULTTOPRIMARY),&info))return {40,100};
  const RECT work=info.rcWork;
  const LONG width=work.right-work.left,height=work.bottom-work.top;
  const float dpi=scale();
  const LONG margin=LONG(28*dpi),widgetWidth=LONG(defaultWidgetWidth(kind)*dpi);
  const LONG left=work.left+margin,center=work.left+(width-widgetWidth)/2,right=work.right-widgetWidth-margin;
  LONG x=left,y=work.top+LONG(85*dpi);
  switch(kind){
   case 1:if(clockVariant(1)==1){x=right;y=work.top+LONG(16*dpi);}else{x+=LONG(18*dpi);y+=LONG(24*dpi);}break;
   case 2:y+=LONG(169*dpi);break;
   case 4:y+=LONG(334*dpi);break;
   case 5:x=center;y=work.top+LONG(height*.27f);break;
   case 10:x=center;y=work.top+LONG(height*.55f);break;
   case 7:x=right;y+=LONG(169*dpi);break;
   case 8:x=right;break;
   default:if(kind!=0){x+=LONG(kind*18*dpi);y+=LONG(kind*24*dpi);}break;
  }
  return {x,y};
 }

 enum class FocusWidgetAction { Start,Reset,Flip,Digits,None };
 FocusWidgetAction focusWidgetAction(float x,float y,float w,float h){
  if(y>=h-30&&y<h-6&&x>=9&&x<w-9){
   const float fraction=(x-9)/(w-18);
   return fraction<.42f?FocusWidgetAction::Start:fraction<.71f?FocusWidgetAction::Reset:FocusWidgetAction::Flip;
  }
  return y>=23&&y<h-30?FocusWidgetAction::Digits:FocusWidgetAction::None;
 }
 bool handleWidgetClick(Widget& widget,float x,float y){
  if(widget.kind==8){
   if(insideFileRect(desktopAddTask,x,y)){navigate(0);beginTaskEdit();return true;}
   if(insideFileRect(desktopClearTasks,x,y)){clearTasks(widget.h);return true;}
   for(const auto& item:desktopTaskTargets)if(insideFileRect(item.bounds,x,y)){
    if(tasks.toggle(item.id))saveTasks();
    drawWidget(widget);dirty=true;return true;
   }
  }
  if(widget.kind!=7)return false;
  const int mode=focusWidgetMode;
  const auto action=focusWidgetAction(x,y,widget.c->W(),widget.c->H());
  switch(action){
   case FocusWidgetAction::Start:selectedClock(mode).toggle(clockNow(),configuredDuration(mode));break;
   case FocusWidgetAction::Reset:selectedClock(mode).reset();if(mode==2)laps.clear();break;
   case FocusWidgetAction::Flip:focusWidgetMode=(focusWidgetMode+1)%3;break;
   case FocusWidgetAction::Digits:
    if(mode==2)return false;
    timerMode=mode;navigate(7);beginDurationEdit(mode);break;
   default:return false;
  }
  drawWidget(widget);dirty=true;
  return true;
 }
 void persistWidgetSize(Widget& widget){
  RECT r{};
  if(!GetWindowRect(widget.h,&r))return;
  const float dpi=GetDpiForWindow(widget.h)/96.f;
  if(edgeWidget(widget.kind))return;
  if(widget.kind==10){
   if(cfg.num(L"visualCircle",0,0,1)){cfg.put(L"visualRadius",std::clamp(int(std::lround((r.right-r.left)/(2*dpi))),96,600));return;}
   int angle=cfg.num(L"visualAngle",0,0,360)%360;
   if(angle){
    int w=wn(10,L"W",420,180,1200),h=wn(10,L"H",170,80,600);
    auto [bw,bh]=di::rotatedBounds(w,h,angle);
    float scale=(r.right-r.left)/(dpi*(verticalWidget(10)?bh:bw));
    cfg.put(L"widget10W",std::clamp(int(std::lround(w*scale)),180,1200));
    cfg.put(L"widget10H",std::clamp(int(std::lround(h*scale)),80,600));
    widgetSize(widget);return;
   }
  }
  const bool vertical=verticalWidget(widget.kind);
  cfg.put(wk(widget.kind,vertical?L"H":L"W").c_str(),int(std::lround((r.right-r.left)/dpi)));
  cfg.put(wk(widget.kind,vertical?L"W":L"H").c_str(),int(std::lround((r.bottom-r.top)/dpi)));
 }
 bool widgetGrip(const Widget& widget,float x,float y){
  return x>=widget.c->W()-17&&y>=widget.c->H()-17&&wnUnlocked(widget.kind);
 }
 bool wnUnlocked(int kind){return !edgeWidget(kind)&&!wn(kind,L"Lock",0,0,1);}
 std::optional<LRESULT> widgetInput(Widget& widget,UINT message,WPARAM key,LPARAM param){
  if(!widget.c)return {};
  const HWND window=widget.h;
  const float dpi=GetDpiForWindow(window)/96.f;
  const float x=GET_X_LPARAM(param)/dpi,y=GET_Y_LPARAM(param)/dpi;
  switch(message){
   case WM_DISPLAYCHANGE:
   case WM_SETTINGCHANGE:
   case WM_DPICHANGED:
    if((message!=WM_SETTINGCHANGE||key==SPI_SETWORKAREA)&&(widget.kind==10||widget.kind==1))
     PostMessageW(window,WM_APP+26,0,0);
    break;
   case WM_APP+26:widgetSize(widget);drawWidget(widget);return 0;
   case WM_SYSCOMMAND:if((key&0xfff0)==SC_MINIMIZE)return 0;break;
   case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
   case WM_NCHITTEST:
    if(widget.kind==10){
     if(!visualFade)return HTTRANSPARENT;
     POINT pt{GET_X_LPARAM(param),GET_Y_LPARAM(param)};ScreenToClient(window,&pt);
     float u=pt.x/dpi,v=pt.y/dpi;
     if(widgetGrip(widget,u,v))return HTCLIENT;
     for(auto& row:visualRows)if(insideFileRect(row.first,u,v))return HTCLIENT;
     if(!visualBounds.contains(u,v))return HTTRANSPARENT;
    }
    break;
   case WM_SETCURSOR:{
    POINT at{};GetCursorPos(&at);ScreenToClient(window,&at);
    if(widgetGrip(widget,at.x/dpi,at.y/dpi)){SetCursor(LoadCursorW(nullptr,IDC_SIZENWSE));return TRUE;}
    break;
   }
   case WM_LBUTTONDOWN:
    if(widgetGrip(widget,x,y)){
     GetCursorPos(&widgetResizeStart);GetWindowRect(window,&widgetResizeBounds);
     widgetSizing=window;SetCapture(window);return 0;
    }
    if(widget.kind<2&&clockVariant(widget.kind)==5){
     const float w=widget.c->W(),h=widget.c->H(),s=std::min(w/188.f,h/234.f);
     if(insideFileRect(rect((w-188*s)/2+52*s,(h-234*s)/2+163*s,61*s,35*s),x,y)){
      navigate(1);return 0;
     }
    }
    if(widget.kind==10)for(auto& row:visualRows)if(insideFileRect(row.first,x,y)){
     const auto current=media.get();
     if(visualTrack==current.title+L"\n"+current.artist)media.command(3,row.second);
     visualBrowseUntil=0;return 0;
    }
    if(handleWidgetClick(widget,x,y))return 0;
    break;
   case WM_MOUSEMOVE:
    if(widgetSizing==window){
     POINT now{};GetCursorPos(&now);
     MONITORINFO monitorInfo{sizeof monitorInfo};
     GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&monitorInfo);
     const bool vertical=verticalWidget(widget.kind);
     const int minW=int((vertical?80:180)*dpi),minH=int((vertical?180:80)*dpi);
     const int maxWidth=std::max(minW,std::min(int((vertical?600:1200)*dpi),int(monitorInfo.rcWork.right-widgetResizeBounds.left)));
     const int maxHeight=std::max(minH,std::min(int((vertical?1200:600)*dpi),int(monitorInfo.rcWork.bottom-widgetResizeBounds.top)));
     const int width=std::clamp(int(widgetResizeBounds.right-widgetResizeBounds.left+now.x-widgetResizeStart.x),minW,maxWidth);
     const int height=std::clamp(int(widgetResizeBounds.bottom-widgetResizeBounds.top+now.y-widgetResizeStart.y),minH,maxHeight);
     if(widget.kind==10&&cfg.num(L"visualCircle",0,0,1)){
      int diameter=std::min({int(monitorInfo.rcWork.right-widgetResizeBounds.left),int(monitorInfo.rcWork.bottom-widgetResizeBounds.top),std::clamp(int(widgetResizeBounds.right-widgetResizeBounds.left+now.x-widgetResizeStart.x),int(192*dpi),int(1200*dpi))});
      SetWindowPos(window,nullptr,0,0,diameter,diameter,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
      return 0;
     }
     SetWindowPos(window,nullptr,0,0,width,height,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
     drawWidget(widget);return 0;
    }
    break;
   case WM_LBUTTONUP:
   case WM_CAPTURECHANGED:
    if(widgetSizing==window){
     widgetSizing=nullptr;persistWidgetSize(widget);
     if(GetCapture()==window)ReleaseCapture();
     return 0;
    }
    break;
   case WM_MOUSEWHEEL:{
    POINT at{GET_X_LPARAM(param),GET_Y_LPARAM(param)};ScreenToClient(window,&at);
    const int steps=GET_WHEEL_DELTA_WPARAM(key)/WHEEL_DELTA;
    if(widget.kind==10&&cfg.num(L"visualizerLyrics",0,0,1)){
     browseVisualLyrics(steps);drawWidget(widget);return 0;
    }
    if(widget.kind==8){
     desktopTaskOffset=size_t(std::clamp(int(desktopTaskOffset)-steps,0,int(tasks.size())));drawWidget(widget);return 0;
    }
    if(widget.kind==7&&focusWidgetMode<2&&focusWidgetAction(at.x/dpi,at.y/dpi,widget.c->W(),widget.c->H())==FocusWidgetAction::Digits){
     const int unit=at.x/dpi<widget.c->W()*.5f?60:1;
     setTimerDuration(focusWidgetMode,configuredDuration(focusWidgetMode)+steps*unit);drawWidget(widget);return 0;
    }
    break;
   }
   case WM_CONTEXTMENU:
    if(widget.kind==8&&GET_X_LPARAM(param)!=-1){
     POINT screen{GET_X_LPARAM(param),GET_Y_LPARAM(param)},client=screen;
     ScreenToClient(window,&client);
     for(const auto& item:desktopTaskTargets)if(insideFileRect(item.bounds,client.x/dpi,client.y/dpi)){
      taskMenu(window,item.id,screen);drawWidget(widget);return 0;
     }
    }
    break;
  }
  return {};
 }
 void drawDesktopFocus(Widget& widget){
  auto& c=*widget.c;
  float w,h,alpha;Color ink,tint;
  beginWidgetSurface(widget,c,w,h,alpha,ink,tint);
  const int mode=focusWidgetMode,style=cfg.num(L"focusWidgetStyle",0,0,2);
  const double remaining=dashboardTimerLeft(mode,clockNow());
  const double length=configuredDuration(mode);
  c.text(dashboardTimerName(mode),rect(11,4,w-22,19),11,tint,true,true);
  const float controls=h-30,body=std::max(22.f,controls-24),center=24+body/2.f;
  if(style==2){
   const float radius=std::min(w*.30f,body*.43f);
   const float fraction=mode==2?float(std::fmod(remaining,60.)/60.):float(remaining/std::max(1.,length));
   ring(c,w/2,center,radius,fraction,tint,4);
   c.text(mm(remaining),rect(10,center-13,w-20,26),14,ink,true,true);
  }else if(style==1)c.text(mm(remaining),rect(12,24,w-24,body),std::min(45.f,body*.7f),tint,true,true,L"Consolas");
  else{
   const float width=std::min(w-24,220.f),height=std::min(48.f,body);
   timerDigits(c,rect((w-width)/2,center-height/2,width,height),mode,remaining,false,tint);
  }
  const float width=w-18;
  const D2D1_RECT_F buttons[]={rect(9,controls,width*.42f-3,24),rect(9+width*.42f,controls,width*.29f-3,24),rect(9+width*.71f,controls,width*.29f-3,24)};
  const std::wstring labels[]={selectedClock(mode).running?L"Pause":L"Start",L"Reset",L"Flip"};
  for(int i=0;i<3;++i){c.fill(buttons[i],i==0?tint:card(),8);c.text(labels[i],buttons[i],10,i==0?buttonInk():ink,true,true);}
c.end();
 }
 void drawDesktopTasks(Widget& widget){
  auto& c=*widget.c;
  float width,height,alpha;Color ink,tint;
  beginWidgetSurface(widget,c,width,height,alpha,ink,tint);
  taskContents(c,rect(12,6,width-36,height-15),true,ink,tint);
c.end();
 }
