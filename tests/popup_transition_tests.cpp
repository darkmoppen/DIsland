#include "../src/wallpaper.hpp"
#include <cassert>
#include <iostream>

int main(){
 using namespace wallpaper;
 ck(CoInitializeEx(nullptr,COINIT_MULTITHREADED));
 {
 Renderer gpu(D3D_DRIVER_TYPE_WARP);
 UINT black=0xff000000,white=0xffffffff;
 auto a=gpu.upload(1,1,&black),b=gpu.upload(1,1,&white);
 RECT left{-128,0,0,64},desk{-128,0,128,64};
 assert(mapping(left,desk,5,256,64).x==0);
 assert(mapping(left,desk,0,64,64).x==-.5f);
 assert(mapping(left,desk,3,64,64).x==-.5f);
 assert(mapping(left,desk,4,64,64).y==.25f);
 assert(mapping(left,desk,1,64,64).x==-2);
 Request q;q.mode=2;q.sync=true;
 assert(parameters(q,left,desk,a,b,2,0).motion.x==128);
 RECT right{0,0,128,64};
 assert(parameters(q,right,desk,a,b,2,0).geometry.x==128);
 q.sync=false;
 assert(parameters(q,right,desk,a,b,2,0).geometry.x==0);
 q.origin=1;q.point={-100,38};
 auto origin=parameters(q,left,desk,a,b,2,0).motion;
 assert(origin.x==28&&origin.y==38);q.origin=0;
 D3D11_TEXTURE2D_DESC desc{};
 desc.Width=128;desc.Height=64;desc.MipLevels=desc.ArraySize=desc.SampleDesc.Count=1;
 desc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;desc.BindFlags=D3D11_BIND_RENDER_TARGET;
 ComPtr<ID3D11Texture2D> out,read;ComPtr<ID3D11RenderTargetView> view;
 ck(gpu.device->CreateTexture2D(&desc,nullptr,&out));ck(gpu.device->CreateRenderTargetView(out.Get(),nullptr,&view));
 desc.BindFlags=0;desc.Usage=D3D11_USAGE_STAGING;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
 ck(gpu.device->CreateTexture2D(&desc,nullptr,&read));
 for(int i=1;i<di::transitionCount;i++){
  if(i==5)continue;
  q.effect=i;auto params=parameters(q,left,desk,a,b,2,0);
  for(float t:{0.f,.5f,1.f}){
   params.motion.z=t;gpu.draw(view.Get(),128,64,a,b,params);gpu.context->CopyResource(read.Get(),out.Get());
   D3D11_MAPPED_SUBRESOURCE m{};ck(gpu.context->Map(read.Get(),0,D3D11_MAP_READ,0,&m));
   int sum=0;for(int y=0;y<64;y++)for(int x=0;x<128;x++)sum+=((BYTE*)m.pData)[y*m.RowPitch+4*x];
   gpu.context->Unmap(read.Get(),0);
   int full=128*64*255;assert(t==0?sum==0:t==1?sum==full:sum>0&&sum<full);
  }
 }
 }
 // Exercise real DComp creation and teardown under a private hidden parent.
 {
 Renderer gpu(D3D_DRIVER_TYPE_WARP);
 ComPtr<IDXGIDevice> dx;ComPtr<IDXGIAdapter> adapter;ComPtr<IDXGIFactory2> factory;ComPtr<IDCompositionDevice> comp;
 ck(gpu.device.As(&dx));ck(dx->GetAdapter(&adapter));ck(adapter->GetParent(IID_PPV_ARGS(&factory)));
 ck(DCompositionCreateDevice(dx.Get(),IID_PPV_ARGS(&comp)));
 HWND parent=CreateWindowExW(0,L"STATIC",L"",WS_POPUP,0,0,320,200,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
 assert(parent);
 for(int i=0;i<5;i++){
  HWND child{};
  {
   Surface surface;surface.rect={0,0,128,64};
   surface.create(parent,gpu,factory.Get(),comp.Get());child=surface.hwnd;
   assert(GetParent(child)==parent&&!IsWindowEnabled(child));
   assert(SendMessageW(child,WM_NCHITTEST,0,0)==HTTRANSPARENT);
   ck(comp->Commit());ck(comp->WaitForCommitCompletion());
  }
  assert(!IsWindow(child));
 }
 DestroyWindow(parent);
 }
 CoUninitialize();
 HWND hidden=CreateWindowExW(0,L"STATIC",L"",WS_POPUP,0,0,800,600,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
 assert(hidden);
 {
  Engine engine;Request q;q.owner=hidden;q.preview=true;
  for(unsigned i=1;i<=100;i++){engine.submit(q);assert(engine.latest(i));}
  engine.cancel();assert(!engine.latest(100));
  engine.displayChanged();q.effect=6;q.path=L"?:invalid";engine.submit(q);
  MSG msg{};bool received=false;auto limit=GetTickCount64()+15000;
  while(!received&&GetTickCount64()<limit){
   while(PeekMessageW(&msg,hidden,done,done,PM_REMOVE)){
    if(engine.latest(msg.wParam)){assert(msg.lParam==0);received=true;}
   }
   if(!received)MsgWaitForMultipleObjectsEx(0,nullptr,50,QS_POSTMESSAGE,MWMO_INPUTAVAILABLE);
  }
  assert(received);
 }
 di::Popup box{L"Menu",L"",{{1,L"First"},{0,L"Disabled"},{3,L"Last"}}};
 box.window=hidden;box.visible=2;
 SetWindowLongPtrW(box.window,GWLP_USERDATA,(LONG_PTR)&box);
 di::Popup::proc(box.window,WM_KEYDOWN,VK_DOWN,0);
 assert(box.selected==2&&box.first==1);
 di::Popup::proc(box.window,WM_KEYDOWN,VK_RETURN,0);
 assert(box.done&&box.result==3);
 box.done=false;di::Popup::proc(box.window,WM_KEYDOWN,VK_ESCAPE,0);
 assert(box.done&&!box.result);
 SetWindowLongPtrW(box.window,GWLP_USERDATA,0);
 DestroyWindow(hidden);
 std::cout<<"Nine GPU effects, menu selection and cancellation passed\n";
}
