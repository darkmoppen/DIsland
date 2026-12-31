#pragma once
#include "win.hpp"
#include "clock_fonts.hpp"
#include <d2d1effects.h>
#include <d2d1_3.h>
#include <shlwapi.h>
#include <cstdio>
#include <tuple>
using Color=D2D1_COLOR_F;
inline Color rgb(unsigned n,float a=1){return D2D1::ColorF(n,a);}
inline D2D1_RECT_F rect(float x,float y,float w,float h){return D2D1::RectF(x,y,x+w,y+h);}
enum class UiGlyph { Shuffle, Repeat, RepeatOne, Play, Folder, Delete, Record, Stop, Info };
struct Graphics{
 ComPtr<IDWriteFontCollection1> clockFonts;
 ComPtr<ID3D11Device> d3;ComPtr<IDXGIDevice> dx;ComPtr<IDXGIFactory2> xf;ComPtr<ID2D1Factory1> f;ComPtr<ID2D1Device> d2;ComPtr<IDWriteFactory> dw;ComPtr<IDCompositionDevice> dc;ComPtr<IWICImagingFactory> wic;
 Graphics(){UINT fl=D3D11_CREATE_DEVICE_BGRA_SUPPORT;HRESULT h=D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,fl,nullptr,0,D3D11_SDK_VERSION,&d3,nullptr,nullptr);if(FAILED(h))ck(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,fl,nullptr,0,D3D11_SDK_VERSION,&d3,nullptr,nullptr));ck(d3.As(&dx));ComPtr<IDXGIAdapter>a;ck(dx->GetAdapter(&a));ck(a->GetParent(IID_PPV_ARGS(&xf)));D2D1_FACTORY_OPTIONS o{};ck(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,__uuidof(ID2D1Factory1),&o,reinterpret_cast<void**>(f.GetAddressOf())));ck(f->CreateDevice(dx.Get(),&d2));ck(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),reinterpret_cast<IUnknown**>(dw.GetAddressOf())));ck(DCompositionCreateDevice(dx.Get(),__uuidof(IDCompositionDevice),reinterpret_cast<void**>(dc.GetAddressOf())));ck(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic)));}
 bool font(const std::wstring& n){ComPtr<IDWriteFontCollection> c;UINT32 i;BOOL exists=FALSE;return SUCCEEDED(dw->GetSystemFontCollection(&c,TRUE))&&SUCCEEDED(c->FindFamilyName(n.c_str(),&i,&exists))&&exists;}
};
struct Canvas{
 Graphics& g;HWND hwnd;ComPtr<ID2D1DeviceContext> d;ComPtr<IDXGISwapChain1> sc;ComPtr<IDCompositionTarget> target;ComPtr<IDCompositionVisual> visual;ComPtr<ID2D1Bitmap1> back;ComPtr<ID2D1SolidColorBrush> br;int w=0,h=0,sceneW=0,sceneH=0;float dpi=96;ComPtr<ID2D1Bitmap1> scene;std::map<std::wstring,ComPtr<ID2D1Bitmap>> images;std::vector<std::wstring> imageOrder;struct BlurPass{
  ComPtr<ID2D1Effect> effect;
  ComPtr<ID2D1Bitmap> input;
  float radius=-1;
 };
 BlurPass rim,body;
 void invalidateGlass(){rim={};body={};}
 Canvas(Graphics& gg,HWND hnd):g(gg),hwnd(hnd){ck(g.d2->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE,&d));ck(d->CreateSolidColorBrush(rgb(0xffffff),&br));RECT r;GetClientRect(hwnd,&r);w=std::max(1L,r.right);h=std::max(1L,r.bottom);DXGI_SWAP_CHAIN_DESC1 desc{};desc.Width=w;desc.Height=h;desc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;desc.SampleDesc.Count=1;desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;desc.BufferCount=2;desc.Scaling=DXGI_SCALING_STRETCH;desc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;desc.AlphaMode=DXGI_ALPHA_MODE_PREMULTIPLIED;ck(g.xf->CreateSwapChainForComposition(g.d3.Get(),&desc,nullptr,&sc));ck(g.dc->CreateTargetForHwnd(hwnd,TRUE,&target));ck(g.dc->CreateVisual(&visual));ck(visual->SetContent(sc.Get()));ck(target->SetRoot(visual.Get()));bind();ck(g.dc->Commit());}
 void bind(){ComPtr<IDXGISurface>s;ck(sc->GetBuffer(0,IID_PPV_ARGS(&s)));dpi=(float)GetDpiForWindow(hwnd);if(dpi<96)dpi=96;auto p=D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET|D2D1_BITMAP_OPTIONS_CANNOT_DRAW,D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),dpi,dpi);ck(d->CreateBitmapFromDxgiSurface(s.Get(),&p,&back));d->SetTarget(back.Get());d->SetDpi(dpi,dpi);d->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);}
 // Keep the swap-chain extent equal to the HWND client extent. A larger backing
 // surface with SetSourceSize can stretch/crop the DirectComposition visual.
 void resize(){RECT r{};ck(GetClientRect(hwnd,&r)?S_OK:HRESULT_FROM_WIN32(GetLastError()));int nw=std::max(1L,r.right-r.left),nh=std::max(1L,r.bottom-r.top);float nextDpi=std::max(96.f,(float)GetDpiForWindow(hwnd));bool sizeChanged=nw!=w||nh!=h;if(!sizeChanged&&dpi==nextDpi)return;invalidateGlass();d->SetTarget(nullptr);back.Reset();if(sizeChanged){ck(sc->ResizeBuffers(0,nw,nh,DXGI_FORMAT_UNKNOWN,0));w=nw;h=nh;}bind();}
 float W()const{return (sceneW?sceneW:w)*96.f/dpi;}float H()const{return (sceneH?sceneH:h)*96.f/dpi;}
 // Render the complete destination page at native pixel size before presenting it.
 // The composition swap chain always matches the HWND; no SetSourceSize or scaling.
 void beginScene(int pw,int ph){if(dpi!=std::max(96.f,(float)GetDpiForWindow(hwnd)))resize();sceneW=std::max(1,pw);sceneH=std::max(1,ph);if(!scene||scene->GetPixelSize().width!=(UINT)sceneW||scene->GetPixelSize().height!=(UINT)sceneH||sceneDpi!=dpi){scene.Reset();auto props=D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET,D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),dpi,dpi);ck(d->CreateBitmap(D2D1::SizeU(sceneW,sceneH),nullptr,0,&props,&scene));sceneDpi=dpi;}d->SetTarget(scene.Get());d->BeginDraw();d->Clear(rgb(0,0));}
 float sceneDpi=0;
 void endScene(){HRESULT result=d->EndDraw();d->SetTarget(back.Get());sceneW=sceneH=0;ck(result);}
 void blit(ID2D1Bitmap1* image,float x,float y,float alpha=1){if(!image||alpha<=0)return;auto z=image->GetSize();static_cast<ID2D1RenderTarget*>(d.Get())->DrawBitmap(image,rect(x,y,z.width,z.height),alpha,D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);}

 void begin(){resize();d->BeginDraw();d->Clear(rgb(0,0));}
 void endVisualizer(){d->PopLayer();}
 void end(){ck(d->EndDraw());ck(sc->Present(1,0));}
 ID2D1SolidColorBrush* brush(Color c){br->SetColor(c);return br.Get();}
 void fill(D2D1_RECT_F r,Color c,float radius=0){if(radius>0)d->FillRoundedRectangle(D2D1::RoundedRect(r,radius,radius),brush(c));else d->FillRectangle(r,brush(c));}
 void outline(D2D1_RECT_F r,Color c,float radius=0,float width=1){d->DrawRoundedRectangle(D2D1::RoundedRect(r,radius,radius),brush(c),width);}
 void line(float x,float y,float xx,float yy,Color c,float t=1){d->DrawLine({x,y},{xx,yy},brush(c),t);}
 void dot(float x,float y,float r,Color c){d->FillEllipse(D2D1::Ellipse({x,y},r,r),brush(c));}
 std::map<std::pair<UiGlyph,unsigned>,ComPtr<ID2D1SvgDocument>> svgIcons;
 void svgIcon(UiGlyph glyph,D2D1_RECT_F bounds,Color ink,float size=19.f){
  static constexpr const char* paths[]={
   "M3 6h3c4 0 5 12 12 12h3m-4-4 4 4-4 4M3 18h3c4 0 5-12 12-12h3m-4-4 4 4-4 4",
   "M4 10V8a2 2 0 0 1 2-2h14m-4-4 4 4-4 4M20 14v2a2 2 0 0 1-2 2H4m4-4-4 4 4 4",
   "M4 10V8a2 2 0 0 1 2-2h14m-4-4 4 4-4 4M20 14v2a2 2 0 0 1-2 2H4m4-4-4 4 4 4M11 11l2-1v5",
   "M8 4l13 8-13 8z",
   "M3 7V5h7l2 2h9v12H3zM3 10h18",
   "M3 6h18M9 6V3h6v3M6 6l1 15h10l1-15M10 10v7m4-7v7",
   "M12 4a8 8 0 1 0 0 16 8 8 0 0 0 0-16zM12 9a3 3 0 1 0 0 6 3 3 0 0 0 0-6z",
   "M5 5h14v14H5z",
   "M12 2.5a9.5 9.5 0 1 1 0 19a9.5 9.5 0 1 1 0-19M12 7.4v.2M11 11h1v5.5h1.3"
  };
  static constexpr const wchar_t* fallback[]={L"\uE8B1",L"\uE8EE",L"\uE8ED",L"\uE768",L"\uE838",L"\uE74D",L"\uE7C8",L"\uE71A",L"\uE946"};
  const auto index=static_cast<size_t>(glyph);
  ComPtr<ID2D1DeviceContext5> svgContext;
  if(size>0&&SUCCEEDED(d.As(&svgContext))){
   const auto channel=[](float value){return unsigned(std::lround(std::clamp(value,0.f,1.f)*255));};
   const unsigned color=(channel(ink.r)<<16)|(channel(ink.g)<<8)|channel(ink.b);
   const auto key=std::pair{glyph,color};
   auto cached=svgIcons.find(key);
   if(cached==svgIcons.end()){
    if(svgIcons.size()>=64)svgIcons.clear();
    char hex[8]{};std::snprintf(hex,sizeof hex,"#%06X",color);
    const std::string xml=std::string("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'>")+
     "<path fill='none' stroke='"+hex+"' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round' d='"+paths[index]+"'/></svg>";
    ComPtr<IStream> stream;stream.Attach(SHCreateMemStream(reinterpret_cast<const BYTE*>(xml.data()),static_cast<UINT>(xml.size())));
    ComPtr<ID2D1SvgDocument> document;
    if(stream)svgContext->CreateSvgDocument(stream.Get(),D2D1::SizeF(24,24),&document);
    cached=svgIcons.emplace(key,std::move(document)).first;
   }
   if(cached->second){
    D2D1_MATRIX_3X2_F original;d->GetTransform(&original);
    const float x=(bounds.left+bounds.right-size)/2,y=(bounds.top+bounds.bottom-size)/2;
    d->SetTransform(D2D1::Matrix3x2F::Scale(size/24,size/24)*D2D1::Matrix3x2F::Translation(x,y)*original);
    svgContext->DrawSvgDocument(cached->second.Get());
    d->SetTransform(original);return;
   }
  }
  text(fallback[index],bounds,size,ink,false,true,L"Segoe MDL2 Assets");
 }
 // Text layouts are rebuilt for every string on every redraw; cache them (the scene is redrawn constantly while hovering/animating).
 using LayoutKey=std::tuple<std::wstring,std::wstring,float,bool,bool,float,float,float,bool>;std::map<LayoutKey,ComPtr<IDWriteTextLayout>> layoutCache;
 using FormatKey=std::tuple<std::wstring,float,bool,bool,bool>;std::map<FormatKey,ComPtr<IDWriteTextFormat>> formatCache;
 // Measure only on a lyric or font change, even while audio is animating.
 std::wstring lastLyricText;
 float lastLyricSize=0,lastLyricWidth=0;
 float lyricWidth(const std::wstring& value,float size){
  if(value==lastLyricText&&size==lastLyricSize)return lastLyricWidth;
  ComPtr<IDWriteTextFormat> format;
  ComPtr<IDWriteTextLayout> layout;
  DWRITE_TEXT_METRICS metrics{};
  if(FAILED(g.dw->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_SEMI_BOLD,
     DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,size,L"",&format))||
     FAILED(g.dw->CreateTextLayout(value.c_str(),static_cast<UINT32>(value.size()),format.Get(),32768,512,&layout))||
     FAILED(layout->GetMetrics(&metrics)))return 32768.f;
  lastLyricText=value;lastLyricSize=size;
  lastLyricWidth=metrics.lineCount>1?32768.f:metrics.width;
  return lastLyricWidth;
 }
 void lyricText(const std::wstring& value,D2D1_RECT_F box,float size,Color ink,bool bold,bool center,bool wrap,float shadow){
  if(shadow>0){
   auto shade=rgb(ink.r*.21f+ink.g*.72f+ink.b*.07f>.53f?0:0xffffff,shadow*.8f);
   for(float dy:{-1.f,1.f})text(value,rect(box.left,box.top+dy,box.right-box.left,box.bottom-box.top),size,shade,bold,center,L"Segoe UI",0,wrap);
  }
  text(value,box,size,ink,bold,center,L"Segoe UI",0,wrap);
 }
 void fittedLine(const std::wstring& value,D2D1_RECT_F bounds,float size,Color ink,const std::wstring& font,float spacing=0){
  const float width=bounds.right-bounds.left,height=bounds.bottom-bounds.top;
  if(value.empty()||width<=4||height<=1)return;
  ComPtr<IDWriteTextFormat> format;
  UINT32 index=0;BOOL local=FALSE;
  if(g.clockFonts)g.clockFonts->FindFamilyName(font.c_str(),&index,&local);
  if(FAILED(g.dw->CreateTextFormat(font.c_str(),local?g.clockFonts.Get():nullptr,DWRITE_FONT_WEIGHT_NORMAL,DWRITE_FONT_STYLE_NORMAL,
    DWRITE_FONT_STRETCH_NORMAL,std::max(1.f,size),L"",&format)))return;
  format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
  const UINT32 length=static_cast<UINT32>(value.size());
  const auto measure=[&](float fontSize,float tracking){
   ComPtr<IDWriteTextLayout> layout;
   DWRITE_TEXT_METRICS metrics{};
   if(SUCCEEDED(g.dw->CreateTextLayout(value.c_str(),length,format.Get(),32768,512,&layout))){
    layout->SetFontSize(std::max(1.f,fontSize),{0,length});
    ComPtr<IDWriteTextLayout1> spaced;
    if(tracking&&SUCCEEDED(layout.As(&spaced)))spaced->SetCharacterSpacing(tracking/2,tracking/2,0,{0,length});
    layout->GetMetrics(&metrics);
   }
   return std::pair{std::move(layout),metrics};
  };
  auto [layout,metrics]=measure(size,spacing);
  for(int i=0;i<3&&layout;++i){
   const float ratio=std::min({1.f,(width-4)/std::max(1.f,metrics.widthIncludingTrailingWhitespace),
    height/std::max(1.f,metrics.height)});
   if(ratio>=1.f)break;
   size=std::max(1.f,size*ratio*.99f);spacing*=ratio;
   auto fitted=measure(size,spacing);layout=std::move(fitted.first);metrics=fitted.second;
  }
  if(!layout)return;
  const float x=bounds.left+(width-metrics.widthIncludingTrailingWhitespace)/2;
  const float y=bounds.top+(height-metrics.height)/2;
  d->PushAxisAlignedClip(bounds,D2D1_ANTIALIAS_MODE_ALIASED);
  d->DrawTextLayout({x,y},layout.Get(),brush(ink));
  d->PopAxisAlignedClip();
 }
 void text(const std::wstring&s,D2D1_RECT_F r,float sz,Color c,bool bold=false,bool center=false,const std::wstring&font=L"Segoe UI",float spacing=0,bool wrap=false){if(r.right<=r.left||r.bottom<=r.top||s.empty())return;FormatKey key{font,sz,bold,center,wrap};ComPtr<IDWriteTextFormat> f;if(auto it=formatCache.find(key);it!=formatCache.end())f=it->second;else{if(FAILED(g.dw->CreateTextFormat(font.c_str(),nullptr,bold?DWRITE_FONT_WEIGHT_SEMI_BOLD:DWRITE_FONT_WEIGHT_NORMAL,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,std::max(1.f,sz),L"",&f)))return;f->SetTextAlignment(center?DWRITE_TEXT_ALIGNMENT_CENTER:DWRITE_TEXT_ALIGNMENT_LEADING);f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);f->SetWordWrapping(wrap?DWRITE_WORD_WRAPPING_WRAP:DWRITE_WORD_WRAPPING_NO_WRAP);DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER,0,0};ComPtr<IDWriteInlineObject> ellipsis;if(SUCCEEDED(g.dw->CreateEllipsisTrimmingSign(f.Get(),&ellipsis)))f->SetTrimming(&trim,ellipsis.Get());if(formatCache.size()>=96)formatCache.clear();formatCache.emplace(std::move(key),f);}float lw=std::max(1.f,r.right-r.left),lh=std::max(1.f,r.bottom-r.top);LayoutKey lk{s,font,sz,bold,center,lw,lh,spacing,wrap};ComPtr<IDWriteTextLayout> l;if(auto it=layoutCache.find(lk);spacing==0&&it!=layoutCache.end())l=it->second;else{if(FAILED(g.dw->CreateTextLayout(s.c_str(),(UINT32)s.size(),f.Get(),lw,lh,&l)))return;ComPtr<IDWriteTextLayout1> l1;if(spacing&&SUCCEEDED(l.As(&l1)))l1->SetCharacterSpacing(spacing/2,spacing/2,0,{0,(UINT32)s.size()});if(layoutCache.size()>=768)layoutCache.clear();if(spacing==0)layoutCache.emplace(std::move(lk),l);}d->PushAxisAlignedClip(r,D2D1_ANTIALIAS_MODE_ALIASED);d->DrawTextLayout({r.left,r.top},l.Get(),brush(c),D2D1_DRAW_TEXT_OPTIONS_CLIP);d->PopAxisAlignedClip();}
 ComPtr<ID2D1Bitmap> bitmap(const std::wstring& path,bool backdrop=false){if(path.empty())return {};if(auto it=images.find(path);it!=images.end())return it->second;ComPtr<IWICBitmapDecoder> dec;ComPtr<IWICBitmapFrameDecode> fr;ComPtr<IWICBitmapScaler> scale;ComPtr<IWICFormatConverter> conv;ComPtr<ID2D1Bitmap> bm;if(SUCCEEDED(g.wic->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&dec))&&SUCCEEDED(dec->GetFrame(0,&fr))){UINT x=0,y=0;fr->GetSize(&x,&y);if(x&&y&&SUCCEEDED(g.wic->CreateBitmapScaler(&scale))){double ratio=std::min(1.,640./std::max(x,y));if(SUCCEEDED(scale->Initialize(fr.Get(),std::max(1u,(UINT)(x*ratio)),std::max(1u,(UINT)(y*ratio)),backdrop?WICBitmapInterpolationModeLinear:WICBitmapInterpolationModeFant))&&SUCCEEDED(g.wic->CreateFormatConverter(&conv))&&SUCCEEDED(conv->Initialize(scale.Get(),GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)))static_cast<ID2D1RenderTarget*>(d.Get())->CreateBitmapFromWicBitmap(conv.Get(),&bm);}}if(images.empty())imageOrder.clear();if(images.size()>=40){while(!imageOrder.empty()){auto k=imageOrder.front();imageOrder.erase(imageOrder.begin());if(images.erase(k))break;}}images[path]=bm;imageOrder.push_back(path);if(imageOrder.size()>256)imageOrder.erase(imageOrder.begin(),imageOrder.begin()+128);return bm;}
 bool glass(const std::wstring& path,D2D1_RECT_F r,float rad,float blur){
  auto bm=bitmap(path,true);if(!bm)return false;
  auto& pass=blur<10?rim:body;
  auto& effect=pass.effect;
  if(!effect){
   if(FAILED(d->CreateEffect(CLSID_D2D1GaussianBlur,&effect)))return false;
   if(FAILED(effect->SetValue(D2D1_GAUSSIANBLUR_PROP_BORDER_MODE,D2D1_BORDER_MODE_HARD))){effect.Reset();return false;}
   effect->SetValue(D2D1_PROPERTY_CACHED,TRUE);
  }
  if(pass.input.Get()!=bm.Get()){pass.input=bm;effect->SetInput(0,bm.Get());}
  if(pass.radius!=blur){
   if(FAILED(effect->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION,std::max(.1f,blur))))return false;
   pass.radius=blur;
  }
  ComPtr<ID2D1RoundedRectangleGeometry> geo;if(FAILED(g.f->CreateRoundedRectangleGeometry(D2D1::RoundedRect(r,rad,rad),&geo)))return false;d->PushLayer(D2D1::LayerParameters1(r,geo.Get()),nullptr);auto size=bm->GetSize();MONITORINFO mi{sizeof mi};GetMonitorInfoW(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST),&mi);RECT wr;GetWindowRect(hwnd,&wr);float mw=(mi.rcMonitor.right-mi.rcMonitor.left)*96.f/dpi,mh=(mi.rcMonitor.bottom-mi.rcMonitor.top)*96.f/dpi;float scale=std::max(mw/size.width,mh/size.height);float x=(mw-size.width*scale)*.5f-(wr.left-mi.rcMonitor.left)*96.f/dpi,y=(mh-size.height*scale)*.5f-(wr.top-mi.rcMonitor.top)*96.f/dpi;D2D1_MATRIX_3X2_F old;d->GetTransform(&old);d->SetTransform(D2D1::Matrix3x2F::Scale(scale,scale)*D2D1::Matrix3x2F::Translation(x,y));d->DrawImage(effect.Get(),nullptr,nullptr,D2D1_INTERPOLATION_MODE_LINEAR,D2D1_COMPOSITE_MODE_SOURCE_OVER);d->SetTransform(old);d->PopLayer();return true;}
  bool drawPicture(ID2D1Bitmap* b,D2D1_RECT_F r,float rad){if(!b||r.right<=r.left||r.bottom<=r.top)return false;auto s=b->GetSize();float a=(r.right-r.left)/(r.bottom-r.top),basp=s.width/s.height;D2D1_RECT_F src=rect(0,0,s.width,s.height);if(basp>a){float ww=s.height*a;src.left=(s.width-ww)/2;src.right=src.left+ww;}else{float hh=s.width/a;src.top=(s.height-hh)/2;src.bottom=src.top+hh;}ComPtr<ID2D1RoundedRectangleGeometry> geo;bool clipped=rad>0&&SUCCEEDED(g.f->CreateRoundedRectangleGeometry(D2D1::RoundedRect(r,rad,rad),&geo));if(clipped)d->PushLayer(D2D1::LayerParameters1(r,geo.Get()),nullptr);static_cast<ID2D1RenderTarget*>(d.Get())->DrawBitmap(b,r,1,D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,src);if(clipped)d->PopLayer();return true;}
  void discPicture(const std::wstring& path,float x,float y,float r,float degrees){
   D2D1_MATRIX_3X2_F original;d->GetTransform(&original);
   d->SetTransform(D2D1::Matrix3x2F::Rotation(degrees,D2D1::Point2F(x,y))*original);
   picture(path,rect(x-r,y-r,2*r,2*r),r);
   d->SetTransform(original);
  }
  bool picture(const std::wstring& p,D2D1_RECT_F r,float rad=12){return drawPicture(bitmap(p).Get(),r,rad);}
};
