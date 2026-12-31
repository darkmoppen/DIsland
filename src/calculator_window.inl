 HWND calcWindow{},calcEdit{},calcPrevious{},calcInfo{};
 bool calcHelp=false;
 std::unique_ptr<Canvas> infoCanvas;
 void toggleCalcHelp(){
  RECT r{};GetWindowRect(calcWindow,&r);
  MONITORINFO mi{sizeof mi};
  if(!GetMonitorInfoW(MonitorFromWindow(calcWindow,MONITOR_DEFAULTTONEAREST),&mi))return;
  calcHelp=!calcHelp;
  const int height=MulDiv(calcHelp?365:164,GetDpiForWindow(calcWindow),96);
  const int y=std::max(int(mi.rcWork.top),std::min(int(r.top),int(mi.rcWork.bottom)-height));
  SetWindowPos(calcWindow,nullptr,r.left,y,r.right-r.left,height,SWP_NOACTIVATE|SWP_NOZORDER);
  layoutCalculator();SetFocus(calcEdit);
  InvalidateRect(calcWindow,nullptr,FALSE);if(calcInfo)InvalidateRect(calcInfo,nullptr,FALSE);
 }
 static LRESULT CALLBACK calcInfoProc(HWND h,UINT message,WPARAM key,LPARAM param){
  if(message==WM_NCCREATE)SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)reinterpret_cast<CREATESTRUCTW*>(param)->lpCreateParams);
  auto app=reinterpret_cast<App*>(GetWindowLongPtrW(h,GWLP_USERDATA));
  if(!app)return DefWindowProcW(h,message,key,param);
  switch(message){
   case WM_LBUTTONUP:app->toggleCalcHelp();return 0;
   case WM_ERASEBKGND:return 1;
   case WM_DESTROY:app->infoCanvas.reset();app->calcInfo=nullptr;return 0;
   case WM_PAINT:{
    PAINTSTRUCT ps{};BeginPaint(h,&ps);
    try{
     if(!app->infoCanvas)app->infoCanvas=std::make_unique<Canvas>(app->gfx,h);
     auto& c=*app->infoCanvas;c.begin();
     auto box=rect(0,0,c.W(),c.H());c.fill(box,rgb(app->colors().panel));
     c.fill(rect(2,2,c.W()-4,c.H()-4),app->calcHelp?app->ac():app->card(),11);
     c.svgIcon(UiGlyph::Info,box,app->calcHelp?app->buttonInk():app->ac(),20);c.end();
    }catch(...){app->infoCanvas.reset();}
    EndPaint(h,&ps);return 0;
   }
  }
  return DefWindowProcW(h,message,key,param);
 }
 HFONT calcInputFont{};
 bool calcRegistered=false;
 double calcAnswer=0;
 int calcHistoryIndex=0;
 std::vector<std::wstring> calcHistory;
 std::wstring calcDraft,calcMessage;
 di::calc::Result calcResult;
 void registerCalculator(){
  if(calcRegistered)UnregisterHotKey(hwnd,4);
  calcRegistered=cfg.num(L"calculatorHotkey",1,0,1)&&RegisterHotKey(hwnd,4,MOD_ALT|MOD_NOREPEAT,VK_RETURN);
 }
 std::wstring calculatorText(){
  wchar_t buffer[257]{};GetWindowTextW(calcEdit,buffer,int(std::size(buffer)));return buffer;
 }
 void hideCalculator(bool restore){
  HWND previous=calcPrevious;calcPrevious=nullptr;
  ShowWindow(calcWindow,SW_HIDE);
  if(restore&&previous&&IsWindow(previous))SetForegroundWindow(previous);
 }
 void commitCalculation(){
  if(!calcResult.ok)return;
  if(!copyClip(calcWindow,di::ClipItem::fromText(calcResult.display))){
   calcMessage=L"Clipboard busy · press Enter to retry";
  }else{
   auto query=calculatorText();calcAnswer=calcResult.value;
   if(calcHistory.empty()||query!=calcHistory.back())calcHistory.push_back(query);
   if(calcHistory.size()>24)calcHistory.erase(calcHistory.begin());
   calcHistoryIndex=int(calcHistory.size());calcDraft.clear();
   calcMessage=L"Copied   ·   Type to replace   ·   ans uses this value";
   SendMessageW(calcEdit,EM_SETSEL,0,-1);
  }
  InvalidateRect(calcWindow,nullptr,FALSE);
 }
 bool calculatorInput(const MSG& msg){
  if(!calcEdit||msg.hwnd!=calcEdit||msg.message!=WM_KEYDOWN)return false;
  const WPARAM key=msg.wParam;
  if(key==VK_F1||(key==VK_ESCAPE&&calcHelp)){if(!(msg.lParam&(1u<<30)))toggleCalcHelp();return true;}
  if(key==VK_ESCAPE){hideCalculator(true);return true;}
  if(key==VK_RETURN){if(!(msg.lParam&(1u<<30)))commitCalculation();return true;}
  if(key=='A'&&GetKeyState(VK_CONTROL)<0){SendMessageW(calcEdit,EM_SETSEL,0,-1);return true;}
  if(key!=VK_UP&&key!=VK_DOWN)return false;
  const int count=int(calcHistory.size());
  if(calcHistoryIndex==count)calcDraft=calculatorText();
  int next=std::clamp(calcHistoryIndex+(key==VK_UP?-1:1),0,count);
  SetWindowTextW(calcEdit,next<count?calcHistory[next].c_str():calcDraft.c_str());
  calcHistoryIndex=next;SendMessageW(calcEdit,EM_SETSEL,0,-1);
  return true;
 }
 static COLORREF calcColor(unsigned v){return RGB(v>>16,(v>>8)&255,v&255);}
 void paintCalculator(HWND window){
  PAINTSTRUCT paint{};auto dc=BeginPaint(window,&paint);
  RECT area{};GetClientRect(window,&area);
  const auto p=colors();const float scaleFactor=GetDpiForWindow(window)/96.f;
  auto px=[&](int v){return int(std::lround(v*scaleFactor));};
  SetDCBrushColor(dc,calcColor(p.panel));FillRect(dc,&area,(HBRUSH)GetStockObject(DC_BRUSH));
  SetBkMode(dc,TRANSPARENT);
  auto label=[&](const std::wstring& value,int top,int height,int size,int weight,unsigned color){
   HFONT font=CreateFontW(-px(size),0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
   auto old=SelectObject(dc,font);SetTextColor(dc,calcColor(color));
   RECT box{px(21),px(top),area.right-px(20),px(top+height)};
   DrawTextW(dc,value.c_str(),-1,&box,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
   SelectObject(dc,old);DeleteObject(font);
  };
  label(L"CALCULATOR",8,23,11,FW_SEMIBOLD,p.accent);
  RECT rule{px(21),px(77),area.right-px(21),px(78)};
  SetDCBrushColor(dc,calcColor(p.card));FillRect(dc,&rule,(HBRUSH)GetStockObject(DC_BRUSH));
  label(calcResult.display,82,43,calcResult.ok?26:15,FW_SEMIBOLD,calcResult.ok?p.accent:p.muted);
  label(calcMessage.empty()?L"Enter  Copy      ↑ ↓  History      F1  Help      Esc  Close":calcMessage,125,28,12,FW_NORMAL,p.muted);
  if(calcHelp){
   RECT helpBox{px(10),px(157),area.right-px(10),area.bottom-px(10)};
   SetDCBrushColor(dc,calcColor(p.card));FillRect(dc,&helpBox,(HBRUSH)GetStockObject(DC_BRUSH));
   label(L"QUICK GUIDE                                       Esc  Back",164,22,12,FW_SEMIBOLD,p.accent);
   label(L"Roots and powers     sqrt(81) = 9       pow(2, 5) = 32",190,22,14,FW_NORMAL,p.text);
   label(L"Combine functions    sqrt(pow(3, 2) + pow(4, 2)) = 5",215,22,14,FW_NORMAL,p.text);
   label(L"Conversions               5 ft in inches = 60 inches",240,22,14,FW_NORMAL,p.text);
   label(L"Percentages               18% of 1250 = 225",265,22,14,FW_NORMAL,p.text);
   label(L"Use sin, cos and tan in radians. Try abs, round, ln or log.",291,23,13,FW_NORMAL,p.muted);
   label(L"Enter copies the result. Use ans to reuse its value.",317,23,13,FW_NORMAL,p.muted);
  }
  EndPaint(window,&paint);
 }
 static LRESULT CALLBACK calculatorProc(HWND window,UINT msg,WPARAM key,LPARAM param){
  if(msg==WM_NCCREATE)SetWindowLongPtrW(window,GWLP_USERDATA,(LONG_PTR)reinterpret_cast<CREATESTRUCTW*>(param)->lpCreateParams);
  auto* app=reinterpret_cast<App*>(GetWindowLongPtrW(window,GWLP_USERDATA));
  if(!app)return DefWindowProcW(window,msg,key,param);
  switch(msg){
   case WM_ACTIVATE:if(LOWORD(key)==WA_INACTIVE&&!di::Popup::active&&IsWindowVisible(window))app->hideCalculator(false);break;
   case WM_CLOSE:app->hideCalculator(true);return 0;
   case WM_ERASEBKGND:return 1;
   case WM_PAINT:app->paintCalculator(window);return 0;
   case WM_CTLCOLOREDIT:{
    auto dc=reinterpret_cast<HDC>(key);auto p=app->colors();
    SetTextColor(dc,calcColor(p.text));SetBkColor(dc,calcColor(p.panel));SetDCBrushColor(dc,calcColor(p.panel));
    return reinterpret_cast<LRESULT>(GetStockObject(DC_BRUSH));
   }
   case WM_COMMAND:
    if(HIWORD(key)==EN_CHANGE&&app->calcEdit){
     app->calcResult=di::calc::evaluate(app->calculatorText(),app->calcAnswer);
     app->calcHistoryIndex=int(app->calcHistory.size());app->calcMessage.clear();
     InvalidateRect(window,nullptr,FALSE);
    }
    return 0;
   case WM_LBUTTONDOWN:
    if(GET_Y_LPARAM(param)<MulDiv(32,GetDpiForWindow(window),96)){
     ReleaseCapture();SendMessageW(window,WM_NCLBUTTONDOWN,HTCAPTION,0);
    }else if(GET_Y_LPARAM(param)>MulDiv(78,GetDpiForWindow(window),96)&&GET_Y_LPARAM(param)<MulDiv(126,GetDpiForWindow(window),96))app->commitCalculation();
    return 0;
   case WM_DPICHANGED:{
    auto r=reinterpret_cast<RECT*>(param);
    SetWindowPos(window,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOACTIVATE|SWP_NOZORDER);
    if(app->calcEdit)app->layoutCalculator();return 0;
   }
  }
  return DefWindowProcW(window,msg,key,param);
 }
 void layoutCalculator(){
  int dpi=GetDpiForWindow(calcWindow);
  auto px=[&](int value){return MulDiv(value,dpi,96);};
  RECT r{};GetClientRect(calcWindow,&r);
  auto region=CreateRoundRectRgn(0,0,r.right+1,r.bottom+1,px(30),px(30));
  if(region&&!SetWindowRgn(calcWindow,region,TRUE))DeleteObject(region);
  MoveWindow(calcEdit,px(20),px(35),r.right-px(78),px(36),TRUE);
  if(calcInfo)MoveWindow(calcInfo,r.right-px(55),px(33),px(36),px(36),TRUE);
  auto font=CreateFontW(-px(23),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
  SendMessageW(calcEdit,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);
  if(calcInputFont)DeleteObject(calcInputFont);calcInputFont=font;
 }
 void toggleCalculator(){
  if(calcWindow&&IsWindowVisible(calcWindow)){hideCalculator(true);return;}
  calcHelp=false;calcPrevious=GetForegroundWindow();
  MONITORINFO mi{sizeof mi};
  if(!GetMonitorInfoW(MonitorFromWindow(calcPrevious,MONITOR_DEFAULTTONEAREST),&mi))return;
  auto work=mi.rcWork;
  const int dpi=calcPrevious?int(GetDpiForWindow(calcPrevious)):96;
  int width=std::min(int(work.right-work.left),MulDiv(550,std::max(dpi,96),96));
  int height=MulDiv(164,std::max(dpi,96),96);
  int x=(work.left+work.right-width)/2,y=work.top+std::max(0,int(work.bottom-work.top-height)/3);
  if(!calcWindow){
   WNDCLASSW wc{};wc.lpfnWndProc=calculatorProc;wc.hInstance=GetModuleHandleW(nullptr);
   wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.lpszClassName=L"DIslandCalculator";RegisterClassW(&wc);
   calcWindow=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST,wc.lpszClassName,L"DIsland calculator",
    WS_POPUP|WS_CLIPCHILDREN,x,y,width,height,nullptr,nullptr,wc.hInstance,this);
   if(!calcWindow)return;
   calcEdit=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_VISIBLE|ES_AUTOHSCROLL,0,0,1,1,calcWindow,nullptr,wc.hInstance,nullptr);
   if(!calcEdit){DestroyWindow(calcWindow);calcWindow=nullptr;return;}
   SetWindowSubclass(calcEdit,di::editMenuProc,1,0);
   SendMessageW(calcEdit,EM_SETLIMITTEXT,256,0);
   wc.lpfnWndProc=calcInfoProc;wc.lpszClassName=L"DIslandCalcInfo";wc.hCursor=LoadCursorW(nullptr,IDC_HAND);RegisterClassW(&wc);
   calcInfo=CreateWindowExW(WS_EX_NOREDIRECTIONBITMAP,wc.lpszClassName,L"Calculator help (F1)",
    WS_CHILD|WS_VISIBLE,0,0,36,36,calcWindow,nullptr,wc.hInstance,this);
  }
  SetWindowPos(calcWindow,HWND_TOPMOST,x,y,width,height,SWP_NOACTIVATE);
  layoutCalculator();calcMessage.clear();calcHistoryIndex=int(calcHistory.size());
  calcResult=di::calc::evaluate(calculatorText(),calcAnswer);
  ShowWindow(calcWindow,SW_SHOW);SetForegroundWindow(calcWindow);SetFocus(calcEdit);
  SendMessageW(calcEdit,EM_SETSEL,0,-1);InvalidateRect(calcWindow,nullptr,FALSE);
 }
