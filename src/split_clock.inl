 // The visible clock is a 336 x 82 composition. Extra room above and
 // below the digits accommodates DirectWrite line metrics at every scale.
 void drawSplitClock(Canvas& c,D2D1_RECT_F area,float opacityValue,bool onLight){
  const bool military=cfg.num(L"splitClock24",0,0,1)!=0;
  const bool date=cfg.num(L"splitClockDate",1,0,1)!=0;
  const float divider=military?224.f:251.f;
  const float contentWidth=divider+(date?85.f:-6.f);
  const float scaleFactor=std::min((area.right-area.left)/(contentWidth+16),(area.bottom-area.top)/120.f);
  const float x=(area.left+area.right-contentWidth*scaleFactor)*.5f;
  const float y=(area.top+area.bottom)*.5f;
  auto box=[&](float u,float v,float width,float height){
   return rect(x+u*scaleFactor,y+v*scaleFactor,width*scaleFactor,height*scaleFactor);
  };
  const auto hours=rgb(onLight?0x253566:0xc9d9ff,opacityValue);
  const auto minutes=rgb(onLight?0x3c3062:0xdcd8ff,opacityValue);
  const auto detail=rgb(onLight?0x452d57:0xead8f7,opacityValue);
  const auto digits=timefmt(military?L"HH':'mm":L"hh':'mm");
  const auto colon=digits.find(L':');
  if(colon!=std::wstring::npos){
   c.text(digits.substr(0,colon),box(-3,-60,102,118),84*scaleFactor,hours,true,true);
   c.text(digits.substr(colon+1),box(115,-60,102,118),84*scaleFactor,minutes,true,true);
   for(float v:{-13.f,12.f})c.dot(x+107*scaleFactor,y+v*scaleFactor,4.2f*scaleFactor,detail);
  }else c.text(digits,box(-3,-60,220,118),79*scaleFactor,hours,true,true);
  if(!military)c.text(upper(timefmt(L"tt")),box(219,-40,29,22),14*scaleFactor,detail,true);
  if(!date)return;
  const float rule=x+divider*scaleFactor;
  c.line(rule,y-41*scaleFactor,rule,y+41*scaleFactor,detail,2.6f*scaleFactor);
  const float start=divider+10;
  const auto month=upper(datefmt(L"MMMM"));
  const auto weekday=datefmt(L"dddd");
  c.text(month.size()>6?upper(datefmt(L"MMM")):month,box(start,-40,81,23),
    (month.size()==6?14.f:16.f)*scaleFactor,detail,true,false,L"Segoe UI",1.8f*scaleFactor);
  c.text(datefmt(L"d"),box(start-1,-18,82,40),29*scaleFactor,minutes);
  c.text(weekday,box(start,18,81,23),(weekday.size()>8?12.f:14.f)*scaleFactor,
    detail,false,false,L"Segoe UI",.55f*scaleFactor);
 }
