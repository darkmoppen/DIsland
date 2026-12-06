#pragma once
#include "render.hpp"
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <future>
#include <deque>
#include <thread>

#pragma comment(lib,"mfreadwrite.lib")

struct VideoPoster {
 UINT width=0,height=0;
 std::vector<BYTE> bgra;
};

inline VideoPoster decodeVideoPoster(const std::wstring& path){
 if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))return {};
 struct ComScope{~ComScope(){CoUninitialize();}} com;
 if(FAILED(MFStartup(MF_VERSION)))return {};
 struct MfScope{~MfScope(){MFShutdown();}} mf;
 constexpr DWORD stream=MF_SOURCE_READER_FIRST_VIDEO_STREAM;
 ComPtr<IMFAttributes> attrs;ComPtr<IMFSourceReader> reader;ComPtr<IMFMediaType> type,actual;
 if(FAILED(MFCreateAttributes(&attrs,1))||FAILED(attrs->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING,TRUE))||
    FAILED(MFCreateSourceReaderFromURL(path.c_str(),attrs.Get(),&reader))||
    FAILED(reader->SetStreamSelection(MF_SOURCE_READER_ALL_STREAMS,FALSE))||
    FAILED(reader->SetStreamSelection(stream,TRUE))||
    FAILED(MFCreateMediaType(&type))||FAILED(type->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video))||
    FAILED(type->SetGUID(MF_MT_SUBTYPE,MFVideoFormat_RGB32))||
    FAILED(reader->SetCurrentMediaType(stream,nullptr,type.Get())))return {};
 ComPtr<IMFSample> sample;
 for(int i=0;i<12&&!sample;++i){
  DWORD flags=0;
  if(FAILED(reader->ReadSample(stream,0,nullptr,&flags,nullptr,&sample))||
     (flags&(MF_SOURCE_READERF_ENDOFSTREAM|MF_SOURCE_READERF_ERROR)))return {};
 }
 UINT32 width=0,height=0;
 if(!sample||FAILED(reader->GetCurrentMediaType(stream,&actual))||
    FAILED(MFGetAttributeSize(actual.Get(),MF_MT_FRAME_SIZE,&width,&height))||
    !width||!height||width>8192||height>8192)return {};
 ComPtr<IMFMediaBuffer> buffer;ComPtr<IMF2DBuffer> twoD;
 if(FAILED(sample->ConvertToContiguousBuffer(&buffer)))return {};
 BYTE* bits=nullptr;LONG pitch=0;DWORD size=0;
 bool locked2D=SUCCEEDED(buffer.As(&twoD))&&SUCCEEDED(twoD->Lock2D(&bits,&pitch));
 if(!locked2D){
  UINT32 rawPitch=0;
  if(SUCCEEDED(actual->GetUINT32(MF_MT_DEFAULT_STRIDE,&rawPitch)))pitch=static_cast<LONG>(rawPitch);
  else if(FAILED(MFGetStrideForBitmapInfoHeader(MFVideoFormat_RGB32.Data1,width,&pitch)))return {};
  if(FAILED(buffer->Lock(&bits,nullptr,&size)))return {};
 }
 struct BufferScope {
  IMFMediaBuffer* buffer;IMF2DBuffer* twoD;
  ~BufferScope(){if(twoD)twoD->Unlock2D();else buffer->Unlock();}
 } lock{buffer.Get(),locked2D?twoD.Get():nullptr};
 auto stride=pitch<0?-static_cast<int64_t>(pitch):static_cast<int64_t>(pitch);
 if(!bits||stride<width*4ll||(!locked2D&&static_cast<uint64_t>(stride)*height>size))return {};
 if(!locked2D&&pitch<0)bits+=stride*(height-1);
 // Decoders can return macroblock-padded frames (e.g. 320x192 for 320x180).
 UINT cropX=0,cropY=0,displayW=width,displayH=height;
 auto aperture=[&](IMFMediaType* mediaType,const GUID& attr){
  MFVideoArea area{};UINT32 length=0;
  if(!mediaType||FAILED(mediaType->GetBlob(attr,reinterpret_cast<UINT8*>(&area),sizeof area,&length))||length!=sizeof area)return false;
  auto x=area.OffsetX.value,y=area.OffsetY.value;
  if(x<0||y<0||area.Area.cx<=0||area.Area.cy<=0||
     static_cast<uint64_t>(x)+static_cast<UINT>(area.Area.cx)>width||
     static_cast<uint64_t>(y)+static_cast<UINT>(area.Area.cy)>height)return false;
  cropX=static_cast<UINT>(x);cropY=static_cast<UINT>(y);displayW=static_cast<UINT>(area.Area.cx);displayH=static_cast<UINT>(area.Area.cy);return true;
 };
 if(!aperture(actual.Get(),MF_MT_MINIMUM_DISPLAY_APERTURE)&&!aperture(actual.Get(),MF_MT_GEOMETRIC_APERTURE)){
  ComPtr<IMFMediaType> native;
  if(SUCCEEDED(reader->GetNativeMediaType(stream,0,&native))&&
     !aperture(native.Get(),MF_MT_MINIMUM_DISPLAY_APERTURE)&&!aperture(native.Get(),MF_MT_GEOMETRIC_APERTURE)){
   UINT32 nw=0,nh=0;
   if(SUCCEEDED(MFGetAttributeSize(native.Get(),MF_MT_FRAME_SIZE,&nw,&nh))&&nw>0&&nh>0&&nw<=width&&nh<=height){displayW=nw;displayH=nh;}
  }
 }
 VideoPoster out;
 double scale=std::min(1.,384./std::max(displayW,displayH));
 out.width=std::max(1u,static_cast<UINT>(displayW*scale));out.height=std::max(1u,static_cast<UINT>(displayH*scale));
 out.bgra.resize(static_cast<size_t>(out.width)*out.height*4);
 for(UINT y=0;y<out.height;++y){
  auto row=bits+static_cast<ptrdiff_t>(cropY+y*displayH/out.height)*pitch;
  for(UINT x=0;x<out.width;++x){
   auto src=row+(cropX+x*displayW/out.width)*4;auto dst=out.bgra.data()+(static_cast<size_t>(y)*out.width+x)*4;
   dst[0]=src[0];dst[1]=src[1];dst[2]=src[2];dst[3]=255;
  }
 }
 return out;
}

// Decode at most one visible video at a time; never decode inside a render callback.
struct VideoPosters {
 struct Entry{VideoPoster frame;ComPtr<ID2D1Bitmap> bitmap;};
 std::future<VideoPoster> job,expired;
 std::wstring pending;
 std::map<std::wstring,Entry> cache;
 std::deque<std::wstring> order;
 bool discard=false;
 std::chrono::steady_clock::time_point launched{};

 void reset(){cache.clear();order.clear();discard=job.valid();}
 void request(const std::wstring& path){
  if(job.valid()||cache.contains(path))return;
  pending=path;discard=false;
  std::promise<VideoPoster> completion;auto result=completion.get_future();
  std::thread worker([path,completion=std::move(completion)]()mutable{
   try{completion.set_value(decodeVideoPoster(path));}catch(...){completion.set_exception(std::current_exception());}
  });
  worker.detach();job=std::move(result);launched=std::chrono::steady_clock::now();
 }
 bool harvest(){
  if(expired.valid()&&expired.wait_for(std::chrono::seconds(0))==std::future_status::ready)expired={};
  if(!job.valid())return false;
  VideoPoster frame;
  if(job.wait_for(std::chrono::seconds(0))==std::future_status::ready){
   try{frame=job.get();}catch(...){}
  }else{
   if(expired.valid()||std::chrono::steady_clock::now()-launched<std::chrono::seconds(5))return false;
   expired=std::move(job); // Allow one replacement without tying exit to a codec callback.
  }
  if(!discard){
   if(order.size()>=32){cache.erase(order.front());order.pop_front();}
   order.push_back(pending);
   cache.insert_or_assign(pending,Entry{std::move(frame),{}});
  }
  pending.clear();return true;
 }
 bool unavailable(const std::wstring& path)const{return cache.contains(path);}
 bool picture(Canvas& c,const std::wstring& path,D2D1_RECT_F rect){
  auto it=cache.find(path);
  if(it==cache.end()){request(path);return false;}
  auto& e=it->second;
  if(!e.frame.width)return false;
  if(!e.bitmap){
   auto props=D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE),96,96);
   if(FAILED(static_cast<ID2D1RenderTarget*>(c.d.Get())->CreateBitmap(D2D1::SizeU(e.frame.width,e.frame.height),
      e.frame.bgra.data(),e.frame.width*4,props,&e.bitmap)))return false;
  }
  return c.drawPicture(e.bitmap.Get(),rect,11);
 }
};
