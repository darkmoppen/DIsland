 // Keep visual treatments separate from the hit rectangles and text metrics.
 void styledSurface(Canvas& c,D2D1_RECT_F r,Color base,float rad,bool pressed=false,int styleId=-1){
  const int id=styleId<0?material:styleId;
  const float half=.5f*std::min(r.right-r.left,r.bottom-r.top);
  if(half<=0)return;
  rad=std::min(half,rad);
  if(id==di::BrutalMaterial){
   rad=std::min(rad,4.f);
   const auto edge=rgb(light()?0x181823:0xF1F1F7);
   if(!pressed)c.fill({r.left+2,r.top+2,r.right+2,r.bottom+2},edge,rad);
   c.fill(r,base,rad);c.outline(r,edge,rad,1.45f);
  }else if(id==di::SoftMaterial){
   for(int i=4;i>=1;--i){
    float d=(pressed?-1.f:1.f)*i*.7f;
    c.fill({r.left-d,r.top-d,r.right-d,r.bottom-d},rgb(0xffffff,light()?.36f:.036f),rad);
    c.fill({r.left+d,r.top+d,r.right+d,r.bottom+d},rgb(0x020717,light()?.058f:.19f),rad);
   }
   c.fill(r,base,rad);
   c.outline(r,rgb(pressed?0u:0xffffffu,pressed?.19f:.11f),rad,.9f);
  }else if(id==di::BentoMaterial){
   rad=std::min(half,half>22?18.f:9.f);
   c.fill(r,base,rad);c.outline(r,rgb(colors().highlight,.14f),rad,1);
  }else if(id==di::GlassMaterial){
   // Keep the fill behind control labels opaque. Translucency belongs to the panel.
   c.fill(r,base,rad);
   c.outline(r,rgb(0xffffff,light()?.65f:.21f),rad,1);
  }else c.fill(r,base,rad);
 }
 void glassIsland(Canvas& c,D2D1_RECT_F r,float radius){
  const float blur=float(cfg.num(L"blur",14,1,30));
  // A narrow, less diffuse outer band catches wallpaper details at the rim.
  auto inner=r;inner.left+=2;inner.top+=2;inner.right-=2;inner.bottom-=2;
  const bool ready=c.glass(glassPath,r,radius,blur*.32f)&&c.glass(glassPath,inner,radius-2,blur);
  c.fill(r,rgb(colors().panel,ready?surfaceAlpha():1.f),radius);
  c.outline(r,rgb(0xffffff,light()?.8f:.38f),radius,1.15f);
  c.outline(inner,rgb(colors().highlight,.14f),radius-2,.7f);
  if(r.right-r.left>radius*2+2)c.line(r.left+radius,r.top+1,r.right-radius,r.top+1,rgb(0xffffff,.34f),1);
 }
