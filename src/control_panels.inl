 // Horizontal navigation rotates around the active panel; the optional side rail is paged.
 void drawTabGlyph(Canvas&c,int pageId,D2D1_RECT_F r,Color col){
  if(pageId==0){const float x=(r.left+r.right)/2,y=(r.top+r.bottom)/2;
   c.line(x-9,y-1,x,y-9,col,1.8f);c.line(x,y-9,x+9,y-1,col,1.8f);c.line(x-7,y-2,x-7,y+8,col,1.8f);c.line(x+7,y-2,x+7,y+8,col,1.8f);c.line(x-7,y+8,x+7,y+8,col,1.8f);c.outline(rect(x-2.5f,y+1,5,7),col,1.f,1.4f);return;}
  if(pageId!=13){icon(c,navIcons[pageId],r,col);return;}
  auto x=(r.left+r.right)/2,y=(r.top+r.bottom)/2;
  c.outline(rect(x-8,y-7,16,14),col,3,1.6f);
  c.line(x-7,y-3,x+7,y-3,col,1.5f);c.dot(x-4,y-5,1,col);
  c.line(x-4,y+1,x+4,y+1,col,1.4f);c.line(x-4,y+4,x+1,y+4,col,1.4f);
 }
 void navigationRail(Canvas&c,float x,float y,float w,float h){
  const auto order=contentNavigation();
  const int size=static_cast<int>(order.size());
  const int bank=navBank%((size+4)/5);
  for(int j=0;j<5;j++){
   int k=bank*5+j;if(k>=size)break;int i=order[k];
   const float yy=y+j*(h+2);
   const auto r=rect(x,yy,w-3,h);bool selected=page==i;
   if(hover(r)||selected)c.fill(r,hoverCard(),11);
   auto col=selected?ac():muted();
   if(navLabels){
    drawTabGlyph(c,i,rect(x,yy,30,h),col);
    c.text(tabs[i],rect(x+31,yy,w-34,h),11,col,selected);
   }else drawTabGlyph(c,i,r,col);
   if(selected)navMarker=rect(r.right-3,yy+4,3,h-8);
   hits.push_back({r,[this,i]{navigate(i);}});
  }
  auto next=rect(x,y+5*(h+2),w-3,h);
  drawNavChevron(c,next,hover(next));
  hits.push_back({next,[this,banks=(size+4)/5]{navBank=(navBank+1)%banks;focusIndex=-1;dirty=true;}});
 }
 void drawNavChevron(Canvas&c,D2D1_RECT_F r,bool over,float alpha=1.f){
  auto fill=over?hoverCard():card();fill.a*=alpha;
  auto ink=ac();ink.a*=alpha;
  c.fill(r,fill,10);c.text(L"›",r,19,ink,true,true);
 }
 static constexpr float footerHeight=54.f;
 struct FooterLayout{
  D2D1_RECT_F strip,next;
  float cell;
  D2D1_RECT_F tab(float slot)const{
   const float x=(strip.left+strip.right)/2+(slot-.5f)*cell;
   const float inset=std::min(1.5f,cell*.15f);
   return rect(x+inset,strip.top,cell-2*inset,strip.bottom-strip.top);
  }
 };
 FooterLayout footerLayout(D2D1_RECT_F panel)const{
  const float mid=(panel.left+panel.right)/2,w=panel.right-panel.left;
  const float arrow=std::min(24.f,w*.12f),margin=std::min(12.f,w*.05f);
  const float band=std::max(1.f,std::min(460.f,w-2*(margin+arrow+4.f)));
  const float y=panel.bottom-footerHeight+6.f;
  return {rect(mid-band/2,y,band,38),rect(mid+band/2+4,y+4,arrow,30),band/5};
 }
 void footerHits(D2D1_RECT_F panel){
  if(panel.bottom-panel.top<footerHeight||panel.right-panel.left<36.f)return;
  const auto f=footerLayout(panel);
  for(int slot=-2;slot<=2;++slot){
   const int id=relativeContentPanel(page,slot);
   hits.push_back({f.tab(static_cast<float>(slot)),[this,id]{if(id!=page)navigate(id);}});
  }
  hits.push_back({f.next,[this]{navigate(relativeContentPanel(page,1));}});
 }
 float footerShift()const{
  return static_cast<float>(footerDelta*(1.-std::clamp(di::caelestiaSpatial(morphElapsed),0.,1.)));
 }
 void drawFooter(Canvas&c,D2D1_RECT_F panel,float shift,float alpha,bool live){
  if(panel.bottom-panel.top<footerHeight||panel.right-panel.left<36.f||alpha<=0)return;
  const auto f=footerLayout(panel);
  c.fill(rect(panel.left+12,f.strip.top-5,panel.right-panel.left-24,1),rgb(accent,.19f*alpha));
  c.d->PushAxisAlignedClip(f.strip,D2D1_ANTIALIAS_MODE_ALIASED);
  const int base=static_cast<int>(std::floor(-shift));
  for(int slot=base-3;slot<=base+3;++slot){
   auto r=f.tab(static_cast<float>(slot)+shift);
   if(r.right<=f.strip.left||r.left>=f.strip.right)continue;
   const int id=relativeContentPanel(page,slot);
   const float emphasis=std::max(0.f,1.f-std::abs(static_cast<float>(slot)+shift));
   const auto local=rect(r.left-panel.left,r.top-panel.top,r.right-r.left,r.bottom-r.top);
   const bool hot=live&&hover(local);
   if(emphasis>0||hot){auto highlight=hoverCard();highlight.a*=alpha;c.fill(r,highlight,11);}
   auto col=emphasis>=.5f?ac():muted();col.a*=alpha;
   if(navLabels&&f.cell>=40.f){
    drawTabGlyph(c,id,rect(r.left,r.top,r.right-r.left,24),col);
    c.text(tabs[id],rect(r.left+2,r.top+22,r.right-r.left-4,15),10,col,emphasis>=.5f,true);
   }else drawTabGlyph(c,id,r,col);
   const int hitIndex=slot+2;
   if(live&&hitIndex>=0&&hitIndex<5&&focusIndex==hitIndex)focusRing(c,r);
  }
  c.d->PopAxisAlignedClip();
  const auto local=rect(f.next.left-panel.left,f.next.top-panel.top,f.next.right-f.next.left,f.next.bottom-f.next.top);
  drawNavChevron(c,f.next,live&&hover(local),alpha);
  if(live&&focusIndex==5)focusRing(c,f.next);
  const float mid=(panel.left+panel.right)/2;
  c.fill(rect(mid-10,f.strip.bottom+2,20,3),rgb(accent,alpha),1.5f);
 }
 void tile(Canvas&c,float x,float y,float w,float h,const std::wstring& name,const std::wstring& sub,bool on,std::function<void()> f,int id){auto r=rect(x,y,w,h);auto fg=on?buttonInk():text();buttonSurface(c,r,on);c.fill(rect(x+8,y+(h-30)/2,30,30),on?rgb(di::mixColor(accent,di::contrastInk(accent),.13)):rgb(accent,.12f),15);icon(c,id,rect(x+8,y+(h-30)/2,30,30),on?buttonInk():ac());float tx=x+44;c.text(name,rect(tx,y+7,std::max(1.f,w-51),24),12,fg,true);c.text(sub,rect(tx,y+30,std::max(1.f,w-51),h-34),10,on?buttonInk():muted());hits.push_back({r,std::move(f)});}
 void compactLevel(Canvas&c,float x,float&y,float w,const std::wstring& name,int level,std::function<void(int)> f){
  auto r=rect(x,y,w,49);styledSurface(c,r,card(),12);
  if(level<0){c.text(name+L" · unavailable",rect(x+11,y,w-22,49),12,muted());y+=55;return;}
  float q=std::clamp(level,0,100)/100.f;
  auto track=rect(x+12,y+14,w-24,35);
  auto input=rect(track.left+4,track.top,di::styledSliderTravel(track.right-track.left),track.bottom-track.top);
  bool pressed=drag&&relativeDrag&&std::abs(dragRect.top-input.top)<.25f&&std::abs(dragRect.left-input.left)<.25f;
  if(pressed)q=dragValue;
  float at=input.left+(input.right-input.left)*q,cy=y+34,remaining=track.right-(at+6);
  if(at-6>track.left)c.fill(rect(track.left,cy-6,at-6-track.left,12),ac(),5);
  if(remaining>0){
   float effect=std::min(1.f,remaining/12.f),height=12.f*effect;
   c.fill(rect(at+6,cy-height/2,remaining,height),rgb(di::mixColor(accent,light()?0xE5EAEF:0x242833,.78)),5);
   if(remaining>=6)c.dot(track.right-4,cy,2*effect,ac());
  }
  float thumb=pressed?24.f:19.f;c.fill(rect(at-2,cy-thumb/2,4,thumb),ac(),2);
  c.text(name,rect(x+12,y,w-85,21),12,text(),true);
  c.text(std::to_wstring(di::sliderValue(q,0,100))+L"%",rect(x+w-66,y,54,21),11,muted(),true,true);
  if(validFocusRect(input))sliders.push_back({input,[f](float v){f(di::sliderValue(v,0,100));},[f,level](int n)mutable{level=di::wheelValue(level,0,100,n);f(level);},q});
  y+=55;
 }
 void controlPanel(Canvas&c,float x,float&y,float w){auto s=controlService.get();if(controlView){iconButton(c,x,y,30,28,18,[this]{controlView=0;scroll=wantedScroll=0;});c.text(controlView==1?L"Wi-Fi":L"Bluetooth",rect(x+39,y,w-130,28),18,ac(),true);button(c,x+w-78,y,78,28,L"Refresh",[this]{if(controlView==1)controlService.scanWifi();else if(controlView==2)controlService.scanBt();else controlService.refreshSystem();});y+=37;}
 if(controlView==1){if(s.wifi.radio>=0)toggle(c,x,y,w,L"Wi-Fi radio",s.wifi.radio==1,[this,s]{controlService.wifiRadio(s.wifi.radio!=1);});c.text(s.wifiBusy?L"Scanning / connecting…":s.wifiAction.empty()?s.wifi.message:s.wifiAction,rect(x,y,w,28),12,muted());y+=33;if(editKey==L"wifiPassword"&&commitEdit){auto r=rect(x,y,w,65);c.fill(r,card(),12);c.text(L"Join "+wifiPasswordNetwork,rect(x+9,y+4,w-18,20),12,ac(),true);c.text(std::wstring(editBuffer.size(),L'•')+L" │",rect(x+9,y+24,w-152,32),15,text());button(c,x+w-138,y+26,60,30,L"Cancel",[this]{endEdit(false);});button(c,x+w-72,y+26,64,30,L"Join",[this]{endEdit(true,true);},true);y+=72;}for(auto n:s.wifi.networks){auto r=rect(x,y,w,49);c.fill(r,card(),13);c.text(n.name,rect(x+10,y+3,w-112,24),14,text(),true);c.text((n.secure?std::wstring(L"Secured"):std::wstring(L"Open"))+L" · "+std::to_wstring(n.signal)+L"%"+(n.connected?L" · Connected":L""),rect(x+10,y+25,w-112,20),11,muted());button(c,x+w-99,y+9,91,31,n.connected?L"Disconnect":n.profile.empty()&&n.secure?L"Join":L"Connect",[this,n]{if(n.connected){controlService.disconnect(n);return;}if(!n.profile.empty()||!n.secure){controlService.connect(n);return;}if(!controls::personal(n)){powerStatus=L"Unsupported new network security; use a saved Windows profile.";return;}endEdit(false);editKey=L"wifiPassword";wifiPasswordNetwork=n.name;scroll=wantedScroll=0;editBuffer.clear();editAll=false;commitEdit=[this,n](std::wstring pass){controlService.connect(n,std::move(pass));};SetFocus(hwnd);},n.connected);y+=55;}if(!powerStatus.empty()){c.text(powerStatus,rect(x,y,w,35),11,muted());y+=39;}return;}
 if(controlView==2){if(s.bt.radio>=0)toggle(c,x,y,w,L"Bluetooth radio",s.bt.radio==1,[this,s]{controlService.radio(s.bt.radio!=1);});c.text(s.btBusy?L"Discovering / pairing…":s.btAction.empty()?s.bt.message:s.btAction,rect(x,y,w,28),12,muted());y+=33;for(auto d:s.bt.devices){c.fill(rect(x,y,w,49),card(),13);c.text(d.name,rect(x+10,y+3,w-110,24),14,text(),true);c.text(d.connected?L"Connected":d.paired?L"Paired · disconnected":L"Discovered",rect(x+10,y+25,w-110,20),11,muted());if(d.paired||d.canPair)button(c,x+w-91,y+9,83,31,d.paired?L"Forget":L"Pair",[this,d]{controlService.pair(d);},d.connected);y+=55;}button(c,x,y,w,32,L"Manage device connections in Windows",[this]{ShellExecuteW(hwnd,L"open",L"ms-settings:bluetooth",nullptr,nullptr,SW_SHOWNORMAL);});y+=39;return;}

  auto au=audioInfo(),mic=audioInfo(eCapture);std::wstring net=L"Not connected";for(auto& n:s.wifi.networks)if(n.connected){net=n.name;break;}std::wstring plan=s.powerBusy?L"Switching…":s.powerMode<0?L"Custom / unknown":controls::modeName(s.powerMode);
  const int columns=w>=408?3:2;
  const float tw=(w-7*(columns-1))/columns;
  int index=0;
  auto block=[&](const wchar_t* name,const std::wstring& detail,bool on,int glyph,std::function<void()> action){
   tile(c,x+index%columns*(tw+7),y+index/columns*66,tw,59,name,detail,on,std::move(action),glyph);
   ++index;
  };
  block(L"Wi-Fi",s.wifiBusy?L"Updating…":net,net!=L"Not connected",24,[this]{controlView=1;powerStatus.clear();scroll=wantedScroll=0;controlService.scanWifi();});
  block(L"Bluetooth",s.btBusy?L"Updating…":s.bt.radio==1?L"On":s.bt.radio==0?L"Off":L"Unavailable",s.bt.radio==1,25,[this]{controlView=2;powerStatus.clear();scroll=wantedScroll=0;controlService.scanBt();});
  block(L"Performance",plan,s.powerMode==2,20,[this]{controlService.cyclePlan();});
  block(L"Audio",au.muted?L"Muted":L"Speakers",!au.muted&&au.volume>=0,26,[]{audioMute();});
  block(L"Microphone",mic.muted?L"Muted":L"Input",mic.muted,27,[]{audioMute(eCapture);});
  block(L"Appearance",light()?L"Light":L"Dark",false,28,[this]{
   HMENU menu=CreatePopupMenu();if(!menu)return;
   AppendMenuW(menu,MF_STRING|MF_GRAYED,0,L"Color mode");
   for(auto choice:di::modeChoices)
    AppendMenuW(menu,MF_STRING|(colorMode==choice.id?MF_CHECKED:0),20+int(choice.id),choice.label);
   AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
   AppendMenuW(menu,MF_STRING|MF_GRAYED,0,L"Style");
   for(auto choice:di::materialChoices)
    AppendMenuW(menu,MF_STRING|(material==choice.id?MF_CHECKED:0),int(choice.id)+1,choice.label);
   const int pick=capturePopup(menu);
   if(pick>=20&&pick<20+int(std::size(di::modeChoices)))selectColorMode(static_cast<di::ColorMode>(pick-20));
   else if(pick>0)selectMaterial(pick-1);
  });
  if(cfg.num(L"showPicker",1,0,1))block(L"Color picker",sampledColor.empty()?L"Sample in 3s":sampledColor,false,30,[this]{
   colorSampleAt=clockNow()+3.;showShellAlert(L"Move the pointer to a color · 3 seconds");collapse();
  });
  if(cfg.num(L"showGame",1,0,1))block(L"Game Mode",L"Windows settings",false,31,[this]{
   ShellExecuteW(hwnd,L"open",L"ms-settings:gaming-gamemode",nullptr,nullptr,SW_SHOWNORMAL);
  });
  if(cfg.num(L"showBoost",1,0,1))block(L"Boost",L"Review apps",boostDialog,32,[this]{if(boostDialog)boostDialog=false;else prepareBoost();});
  if(cfg.num(L"showAlerts",1,0,1))block(L"Notifications",L"Quick settings",false,33,[this]{openNotificationSide();});
  if(cfg.num(L"showAlarms",1,0,1))block(L"Alarms",std::to_wstring(alarms.size())+L" saved",alarmView,17,[this]{alarmView=!alarmView;});
  awakeTile=rect(x+index%columns*(tw+7),y+index/columns*66,tw,59);
  block(L"Keep Awake",awakeLabel(),awake.active&&!awakeError,35,[this]{toggleAwake();});
  hits.back().hint=L"Right-click for duration, display and battery options";
  block(L"Scratchpad",noteRegistered?L"Alt + N":L"Open notes",noteWindow&&IsWindowVisible(noteWindow),36,[this]{toggleNotes();});
  block(L"Recorder setup",recorder.running()?L"Recording":std::to_wstring(recordingFps)+L" FPS",recorderSetupOpen,34,[this]{recorderSetupOpen=!recorderSetupOpen;focusIndex=-1;});
  y+=((index+columns-1)/columns)*66;
  systemTools(c,x,y,w);
  quickCapture(c,x,y,w);
  compactLevel(c,x,y,w,L"Volume",au.volume,[](int v){auto a=endpoint();if(a)a->SetMasterVolumeLevelScalar(v/100.f,nullptr);});compactLevel(c,x,y,w,L"Brightness",s.brightness,[this](int v){controlService.changeBrightness(v);});compactLevel(c,x,y,w,L"Microphone",mic.volume,[](int v){auto a=endpoint(eCapture);if(a)a->SetMasterVolumeLevelScalar(v/100.f,nullptr);});if(!s.brightnessAction.empty()){c.text(s.brightnessAction,rect(x,y,w,26),11,muted());y+=30;}if(!s.systemAction.empty()){c.text(s.systemAction,rect(x,y,w,26),11,muted());y+=30;}}
 void todayPanel(Canvas&c,float x,float&y,float w){SYSTEMTIME st;GetLocalTime(&st);float left=w*.20f,center=w*.37f,right=w-left-center-16;float yy=y;c.fill(rect(x,y,left,110),card(),15);c.text(timefmt(L"HH"),rect(x,y+5,left,46),32,text(),true,true);c.text(L"•••",rect(x,y+46,left,16),13,ac(),true,true);c.text(timefmt(L"mm"),rect(x,y+59,left,32),28,text(),true,true);c.text(datefmt(L"ddd, d MMM"),rect(x,y+92,left,14),10,muted(),false,true);c.fill(rect(x,y+117,left,100),card(),15);auto ws=weather.get();c.text(ws.temperature,rect(x+4,y+125,left-8,43),24,ac(),true,true);c.text(ws.description,rect(x+4,y+167,left-8,35),11,muted(),false,true);if(weatherCity.empty())hits.push_back({rect(x,y+117,left,100),[this]{navigate(4);widgetSelected=9;widgetEditing=true;scroll=wantedScroll=0;}});float cx=x+left+8;c.fill(rect(cx,y,center,110),card(),15);c.text(L"This week",rect(cx+10,y+6,center-20,24),13,text(),true);std::tm t{};t.tm_year=st.wYear-1900;t.tm_mon=st.wMonth-1;t.tm_mday=st.wDay-(st.wDayOfWeek+6)%7;t.tm_isdst=-1;for(int i=0;i<7;i++){auto d=t;d.tm_mday+=i;mktime(&d);float dw=(center-14)/7;auto r=rect(cx+7+i*dw,y+48,dw-2,33);bool today=d.tm_mday==st.wDay&&d.tm_mon==st.wMonth-1;if(today)c.fill(r,ac(),9);const wchar_t* ds[]={L"M",L"T",L"W",L"T",L"F",L"S",L"S"};c.text(ds[i],rect(r.left,y+29,dw,18),10,muted(),false,true);c.text(std::to_wstring(d.tm_mday),r,13,today?buttonInk():text(),true,true);}c.text(datefmt(L"MMMM yyyy"),rect(cx+10,y+85,center-20,19),10,muted());c.fill(rect(cx,y+117,center,100),card(),15);c.text(L"Focus · "+focus(),rect(cx+10,y+122,center-20,38),19,ac(),true,true);button(c,cx+8,y+171,center/2-11,34,focusClock.running?L"Pause":L"Start",[this]{toggleFocus();},true);button(c,cx+center/2,y+171,center/2-8,34,L"Timers",[this]{navigate(7);});float rx=cx+center+8;c.fill(rect(rx,y,right,217),card(),15);c.text(L"Today",rect(rx+10,y+5,right-20,27),14,text(),true);c.text(std::to_wstring(tasks.size())+L" tasks",rect(rx+10,y+29,right-20,19),11,muted());for(size_t i=0;i<std::min<size_t>(3,tasks.size());i++){button(c,rx+8,y+52+i*36,right-16,31,(tasks.items()[i].completed?L"☑  ":L"☐  ")+tasks.items()[i].text,[this,i]{if(i<tasks.size()){tasks.toggle(tasks.items()[i].id);saveTasks();}});}button(c,rx+8,y+174,right-16,33,L"+ Add task",[this]{endEdit(false);editKey=L"newTask";editBuffer.clear();commitEdit=[this](std::wstring v){if(!v.empty()&&tasks.size()<100){tasks.add(v);saveTasks();}};SetFocus(hwnd);},true);y=yy+228;if(editKey==L"newTask"&&commitEdit){c.text(editBuffer+L" │  (Enter to add)",rect(x,y,w,33),13,ac());y+=38;}if(tasks.size()>3)for(size_t i=3;i<tasks.size();i++)setting(c,x,y,w,tasks.items()[i].text,L"Complete",[this,i]{if(i<tasks.size()){tasks.toggle(tasks.items()[i].id);saveTasks();}});}
 void powerPanel(Canvas&c,float x,float&y,float w){
  const wchar_t* names[]={L"Lock",L"Sleep",L"Restart",L"Shut down"};const float tw=(w-18)/4;
  for(int i=0;i<4;++i){auto r=rect(x+i*(tw+6),y,tw,70);bool selected=powerConfirm==i;buttonSurface(c,r,selected,true);
   Color ink=selected?buttonInk():ac();icon(c,i==0?21:i==1?16:i==2?15:23,rect(r.left,r.top+5,tw,32),ink);c.text(names[i],rect(r.left,r.top+36,tw,25),11,selected?buttonInk():text(),true,true);
   hits.push_back({r,[this,i]{if(i<2){if(!controls::powerAction(i)){powerStatus=L"Windows rejected power action";geometry();}else dashboardReturn();}else{powerConfirm=i;geometry();}dirty=true;}});}
  y+=76;
  if(powerConfirm>=0){c.text(std::wstring(L"Confirm ")+names[powerConfirm]+L"? Save your work.",rect(x,y,w,23),12,ac());y+=25;
   button(c,x,y,w/2-4,29,L"Cancel",[this]{powerConfirm=-1;geometry();});button(c,x+w/2,y,w/2,29,L"Confirm",[this]{const int a=powerConfirm;powerConfirm=-1;if(!controls::powerAction(a)){powerStatus=L"Windows rejected power action";geometry();}else dashboardReturn();},true);y+=34;}
  if(!powerStatus.empty()){c.text(powerStatus,rect(x,y,w,23),11,muted());y+=25;}
 }
