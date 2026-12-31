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

 void drawBrushClock(Canvas& c,float w,float h,float alpha,const std::wstring& day,const std::wstring& month,
                     const std::wstring& weekday,const std::wstring& time,const std::wstring& font){
  const float scale=std::min(w/188.f,h/234.f),x=(w-188*scale)/2,y=(h-234*scale)/2;
  auto box=[&](float l,float t,float width,float height){return rect(x+l*scale,y+t*scale,width*scale,height*scale);};
  auto ink=rgb(0x090909,alpha);
  auto stroke=[&](float a,float b,float u,float v){c.line(x+a*scale,y+b*scale,x+u*scale,y+v*scale,ink,1.2f*scale);};
  // Stroke the numerals directly so the brush face also works without a display font.
  struct BrushPoint{int x,y;};
  static const std::vector<BrushPoint> paths[]={
   {{5,1},{7,1},{9,2},{9,4},{7,7},{5,9},{3,9},{1,8},{1,6},{3,3},{5,1}},
   {{4,1},{3,5},{3,9}},
   {{2,3},{4,1},{7,1},{9,2},{9,4},{1,9},{8,9}},
   {{2,2},{5,1},{8,1},{9,3},{6,5},{4,5},{7,5},{8,6},{7,8},{5,9},{2,9},{1,8}},
   {{6,1},{1,6},{9,6},{7,6},{8,1},{5,9}},
   {{9,1},{3,1},{2,5},{5,5},{8,5},{8,6},{7,8},{5,9},{2,9},{1,8}},
   {{8,1},{5,1},{3,3},{1,6},{1,8},{3,9},{5,9},{7,8},{8,6},{7,5},{4,5},{1,6}},
   {{1,2},{8,1},{9,2},{6,5},{3,9}},
   {{5,1},{8,1},{9,3},{7,5},{3,5},{1,6},{1,8},{3,9},{6,9},{8,8},{8,6},{7,5},{3,5},{2,3},{5,1}},
   {{8,5},{5,5},{3,5},{2,3},{4,1},{7,1},{9,2},{9,4},{7,7},{5,9},{2,9}}
  };
  auto brush=[&](float left,int digit){
   const auto& path=paths[digit];
   for(size_t i=1;i<path.size();++i){
    const auto a=path[i-1],b=path[i];
    for(int j=0;j<=48;++j){
     float f=j/48.f,u=left+(std::lerp(float(a.x),float(b.x),f)-1)*6.7f;
     float v=33.f+(std::lerp(float(a.y),float(b.y),f)-1)*11.4f;
     float fade=std::clamp((v-80)/48,0.f,1.f);
     float radius=(digit==1||digit==7?12.6f:9.f)*(1-.41f*fade);
     float grain=.6f*std::sin(j*2.41f);
     auto paint=rgb(0x6e6e6e,alpha*(1-.94f*fade));
     c.line(x+(u-radius+grain)*scale,y+(v-5)*scale,x+(u+radius)*scale,y+(v+5)*scale,paint,4*scale);
     c.dot(x+u*scale,y+v*scale,(radius-.9f)*scale,paint);
    }
   }
  };
  const bool numeric=!day.empty()&&day.size()<=2&&day.find_first_not_of(L"0123456789")==std::wstring::npos;
  if(numeric){
   for(size_t i=0;i<day.size();i++)brush(day.size()==1?50.f:16.f+61*i,day[i]-L'0');
  }else c.fittedLine(day,box(5,0,148,146),136*scale,rgb(0x737373,alpha),font);
  for(int i=0;i<4;i++)c.fittedLine(month,box(52+i%2*1.5f,88+i/2*1.5f,132,47),36*scale,ink,font);
  float step=88.f/std::max(1,int(weekday.size()));
  for(size_t i=0;i<weekday.size();++i)
   c.text(weekday.substr(i,1),box(25,138+i*step,27,step),std::min(14.f,step*.95f)*scale,ink,true,true,L"Segoe UI");
  c.text(time,box(53,131,84,28),19*scale,ink,true,true,L"Segoe UI");
  stroke(61,160,102,160);
  c.outline(box(62,171,15,15),ink,7.5f*scale,scale);
  stroke(68,176,72,178.5f);stroke(72,178.5f,68,181);stroke(68,181,68,176);
  for(int i=0;i<12;++i){
   float a=i*.2617994f,b=a+.2617994f;
   stroke(93-7*std::cos(a),179-7*std::sin(a),93-7*std::cos(b),179-7*std::sin(b));
  }
  for(float l:{86.f,97.f})c.outline(box(l,179,3,6),ink,scale,scale);
 }
