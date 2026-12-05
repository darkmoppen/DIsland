#pragma once
#include "win.hpp"
#include "transfer_core.hpp"
#include <ole2.h>
#include <shlwapi.h>
#include <new>

namespace transfer {
inline FORMATETC fmt(CLIPFORMAT type,DWORD tymed=TYMED_HGLOBAL){return {type,nullptr,DVASPECT_CONTENT,-1,tymed};}
struct Medium{STGMEDIUM value{};~Medium(){if(value.tymed!=TYMED_NULL)ReleaseStgMedium(&value);}};
struct Lock {
 HGLOBAL handle;
 const unsigned char* data;
 size_t size;
 explicit Lock(HGLOBAL h):handle(h),data(static_cast<const unsigned char*>(GlobalLock(h))),size(GlobalSize(h)){}
 ~Lock(){if(data)GlobalUnlock(handle);}
};
inline HGLOBAL storage(const std::vector<unsigned char>& bytes){
 if(bytes.empty())return nullptr;
 auto h=GlobalAlloc(GMEM_MOVEABLE,bytes.size());if(!h)return nullptr;
 if(auto p=GlobalLock(h)){memcpy(p,bytes.data(),bytes.size());GlobalUnlock(h);return h;}
 GlobalFree(h);return nullptr;
}
inline std::vector<unsigned char> fileBytes(const std::vector<std::wstring>& paths){
 if(paths.empty()||paths.size()>di::maxClipEntries*di::maxFilesPerClip)return {};
 size_t n=1;for(auto& p:paths){if(p.empty()||p.size()>32767||p.find(L'\0')!=p.npos)return {};n+=p.size()+1;}
 if((n-1)*sizeof(wchar_t)>di::maxClipBytes)return {};
 DROPFILES head{};head.pFiles=sizeof head;head.fWide=TRUE;
 std::vector<unsigned char> bytes(sizeof head+n*sizeof(wchar_t));memcpy(bytes.data(),&head,sizeof head);
 size_t pos=sizeof head;for(auto& p:paths){const auto count=(p.size()+1)*sizeof(wchar_t);memcpy(bytes.data()+pos,p.c_str(),count);pos+=count;}
 return bytes;
}
inline std::vector<std::wstring> paths(HDROP drop){
 std::vector<std::wstring> files;const UINT count=DragQueryFileW(drop,0xffffffff,nullptr,0);
 if(count>di::maxFilesPerClip)return {};
 for(UINT i=0;i<count;++i){const UINT n=DragQueryFileW(drop,i,nullptr,0);if(!n||n>32767)return {};
  std::wstring p(static_cast<size_t>(n)+1,L'\0');
  if(DragQueryFileW(drop,i,p.data(),n+1)!=n)return {};
  p.resize(n);files.push_back(std::move(p));
 }
 return files;
}
inline std::vector<std::wstring> readPaths(HGLOBAL h){
 Lock b(h);if(!b.data||b.size<sizeof(DROPFILES)||b.size>5*1024*1024)return {};
 DROPFILES f{};memcpy(&f,b.data,sizeof f);
 if(f.pFiles<sizeof f||f.pFiles>=b.size)return {};
 const size_t n=b.size-f.pFiles;
 if(f.fWide){if(f.pFiles%2||n<4)return {};
  auto p=reinterpret_cast<const wchar_t*>(b.data+f.pFiles);bool end=false;
  for(size_t i=1;i<n/2;++i)if(!p[i]&&!p[i-1]){end=true;break;}
  if(!end)return {};
 }else{
  bool end=false;for(size_t i=1;i<n;++i)if(!b.data[f.pFiles+i]&&!b.data[f.pFiles+i-1]){end=true;break;}
  if(!end)return {};
 }
 return paths(reinterpret_cast<HDROP>(h));
}
class Data final:public IDataObject {
 ULONG refs=1;CLIPFORMAT type;std::vector<unsigned char> bytes;
public:
 Data(CLIPFORMAT t,std::vector<unsigned char> b):type(t),bytes(std::move(b)){}
 HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** p)override{
  if(!p)return E_POINTER;*p=nullptr;
  if(id!=IID_IUnknown&&id!=IID_IDataObject)return E_NOINTERFACE;
  *p=static_cast<IDataObject*>(this);AddRef();return S_OK;
 }
 ULONG STDMETHODCALLTYPE AddRef()override{return ++refs;}
 ULONG STDMETHODCALLTYPE Release()override{const auto n=--refs;if(!n)delete this;return n;}
 HRESULT STDMETHODCALLTYPE QueryGetData(FORMATETC* f)override{
  if(!f)return E_POINTER;
  if(f->cfFormat!=type)return DV_E_FORMATETC;
  if(!(f->tymed&TYMED_HGLOBAL))return DV_E_TYMED;
  if(f->dwAspect!=DVASPECT_CONTENT)return DV_E_DVASPECT;
  if(f->lindex!=-1)return DV_E_LINDEX;
  return S_OK;
 }
 HRESULT STDMETHODCALLTYPE GetData(FORMATETC* f,STGMEDIUM* out)override{
  if(!out)return E_POINTER;*out={};auto hr=QueryGetData(f);if(FAILED(hr))return hr;
  auto h=storage(bytes);if(!h)return E_OUTOFMEMORY;
  out->tymed=TYMED_HGLOBAL;out->hGlobal=h;return S_OK;
 }
 HRESULT STDMETHODCALLTYPE GetDataHere(FORMATETC*,STGMEDIUM*)override{return DATA_E_FORMATETC;}
 HRESULT STDMETHODCALLTYPE GetCanonicalFormatEtc(FORMATETC*,FORMATETC* out)override{if(!out)return E_POINTER;out->ptd=nullptr;return DATA_S_SAMEFORMATETC;}
 HRESULT STDMETHODCALLTYPE SetData(FORMATETC*,STGMEDIUM*,BOOL)override{return E_NOTIMPL;}
 HRESULT STDMETHODCALLTYPE EnumFormatEtc(DWORD dir,IEnumFORMATETC** out)override{
  if(!out)return E_POINTER;*out=nullptr;if(dir!=DATADIR_GET)return E_NOTIMPL;auto f=fmt(type);return SHCreateStdEnumFmtEtc(1,&f,out);
 }
 HRESULT STDMETHODCALLTYPE DAdvise(FORMATETC*,DWORD,IAdviseSink*,DWORD*)override{return OLE_E_ADVISENOTSUPPORTED;}
 HRESULT STDMETHODCALLTYPE DUnadvise(DWORD)override{return OLE_E_ADVISENOTSUPPORTED;}
 HRESULT STDMETHODCALLTYPE EnumDAdvise(IEnumSTATDATA**)override{return OLE_E_ADVISENOTSUPPORTED;}
};
class DropSource final:public IDropSource{
 ULONG refs=1;
public:
 HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** p)override{
  if(!p)return E_POINTER;*p=nullptr;if(id!=IID_IUnknown&&id!=IID_IDropSource)return E_NOINTERFACE;
  *p=static_cast<IDropSource*>(this);AddRef();return S_OK;
 }
 ULONG STDMETHODCALLTYPE AddRef()override{return ++refs;}
 ULONG STDMETHODCALLTYPE Release()override{const auto n=--refs;if(!n)delete this;return n;}
 HRESULT STDMETHODCALLTYPE QueryContinueDrag(BOOL escape,DWORD keys)override{return escape?DRAGDROP_S_CANCEL:!(keys&MK_LBUTTON)?DRAGDROP_S_DROP:S_OK;}
 HRESULT STDMETHODCALLTYPE GiveFeedback(DWORD)override{return DRAGDROP_S_USEDEFAULTCURSORS;}
};
inline bool imageSizeFits(uint64_t w,uint64_t h){
 return w&&h&&w<=8192&&h<=8192&&w*h*4+sizeof(BITMAPINFOHEADER)<=di::maxClipImage;
}
inline std::vector<unsigned char> toDib(IWICBitmapSource& source,IWICImagingFactory& wic){
 UINT w=0,h=0;if(FAILED(source.GetSize(&w,&h))||!imageSizeFits(w,h))return {};
 const uint64_t size=uint64_t(w)*h*4;
 ComPtr<IWICFormatConverter> converter;
 if(FAILED(wic.CreateFormatConverter(&converter))||
    FAILED(converter->Initialize(&source,GUID_WICPixelFormat32bppBGR,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)))return {};
 BITMAPINFOHEADER info{};info.biSize=sizeof info;info.biWidth=static_cast<LONG>(w);info.biHeight=-static_cast<LONG>(h);
 info.biPlanes=1;info.biBitCount=32;info.biCompression=BI_RGB;info.biSizeImage=static_cast<DWORD>(size);
 std::vector<unsigned char> dib(sizeof info+static_cast<size_t>(size));memcpy(dib.data(),&info,sizeof info);
 if(FAILED(converter->CopyPixels(nullptr,w*4,info.biSizeImage,dib.data()+sizeof info)))return {};
 return dib;
}
inline std::vector<unsigned char> decode(const unsigned char* bytes,size_t size,IWICImagingFactory& wic){
 if(!bytes||!size||size>di::maxClipImage+sizeof(BITMAPFILEHEADER))return {};
 ComPtr<IStream> s;s.Attach(SHCreateMemStream(bytes,static_cast<UINT>(size)));if(!s)return {};
 ComPtr<IWICBitmapDecoder> decoder;ComPtr<IWICBitmapFrameDecode> frame;
 if(FAILED(wic.CreateDecoderFromStream(s.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&decoder))||FAILED(decoder->GetFrame(0,&frame)))return {};
 return toDib(*frame.Get(),wic);
}
inline std::vector<unsigned char> decodeDib(const Lock& b,IWICImagingFactory& wic){
 if(!b.data||b.size<sizeof(BITMAPINFOHEADER)||b.size>di::maxClipImage)return {};
 BITMAPINFOHEADER info{};memcpy(&info,b.data,sizeof info);
 if(info.biSize<sizeof info||info.biSize>b.size||info.biWidth<=0||info.biWidth>8192||
    !info.biHeight||info.biHeight< -8192||info.biHeight>8192||info.biPlanes!=1||
    (info.biCompression!=BI_RGB&&info.biCompression!=BI_BITFIELDS))return {};
 if(info.biBitCount!=1&&info.biBitCount!=4&&info.biBitCount!=8&&info.biBitCount!=16&&info.biBitCount!=24&&info.biBitCount!=32)return {};
 if(info.biCompression==BI_BITFIELDS&&info.biBitCount!=16&&info.biBitCount!=32)return {};
 const uint64_t w=static_cast<uint64_t>(info.biWidth),h=static_cast<uint64_t>(std::abs(info.biHeight));
 const uint64_t row=((w*info.biBitCount+31)/32)*4;
 const uint64_t table=info.biClrUsed?info.biClrUsed:info.biBitCount<=8?1u<<info.biBitCount:0u;
 const uint64_t offset=info.biSize+4*table+((info.biSize==sizeof info&&info.biCompression==BI_BITFIELDS)?12:0);
 if(offset+row*h>b.size||!imageSizeFits(w,h))return {};
 BITMAPFILEHEADER file{};file.bfType=0x4d42;file.bfSize=static_cast<DWORD>(sizeof file+offset+row*h);file.bfOffBits=static_cast<DWORD>(sizeof file+offset);
 std::vector<unsigned char> bmp(file.bfSize);memcpy(bmp.data(),&file,sizeof file);memcpy(bmp.data()+sizeof file,b.data,bmp.size()-sizeof file);
 return decode(bmp.data(),bmp.size(),wic);
}
}
inline std::optional<di::ClipItem> readClip(IDataObject& data,bool rich,IWICImagingFactory& wic){
 using namespace transfer;
 const auto png=static_cast<CLIPFORMAT>(RegisterClipboardFormatW(L"PNG"));
 auto available=[&](CLIPFORMAT id,DWORD medium=TYMED_HGLOBAL){auto f=fmt(id,medium);return id&&data.QueryGetData(&f)==S_OK;};
 const bool hasFiles=available(CF_HDROP),hasDib5=available(CF_DIBV5),hasDib=available(CF_DIB),hasPng=available(png),hasBitmap=available(CF_BITMAP,TYMED_GDI);
 if(!rich&&(hasFiles||hasDib5||hasDib||hasPng||hasBitmap))return {};
 auto get=[&](CLIPFORMAT id,Medium& m,DWORD t=TYMED_HGLOBAL){auto f=fmt(id,t);return id&&SUCCEEDED(data.GetData(&f,&m.value))&&m.value.tymed==t;};
 if(rich){
  if(hasFiles){Medium m;if(get(CF_HDROP,m)){auto files=readPaths(m.value.hGlobal);if(!files.empty())return di::ClipItem::fromFiles(std::move(files));}}
  for(CLIPFORMAT id:{static_cast<CLIPFORMAT>(CF_DIBV5),static_cast<CLIPFORMAT>(CF_DIB),png}){
   Medium m;if(get(id,m)){Lock b(m.value.hGlobal);auto dib=id==png?decode(b.data,b.size,wic):decodeDib(b,wic);if(!dib.empty())return di::ClipItem::fromDib(std::move(dib));}
  }
  if(hasBitmap){
   Medium m;BITMAP info{};
   if(get(CF_BITMAP,m,TYMED_GDI)&&GetObjectW(m.value.hBitmap,sizeof info,&info)==sizeof info&&
      info.bmWidth>0&&info.bmHeight>0&&imageSizeFits(static_cast<UINT>(info.bmWidth),static_cast<UINT>(info.bmHeight))){
    ComPtr<IWICBitmap> bitmap;
    if(SUCCEEDED(wic.CreateBitmapFromHBITMAP(m.value.hBitmap,nullptr,WICBitmapIgnoreAlpha,&bitmap))){
     auto dib=toDib(*bitmap.Get(),wic);if(!dib.empty())return di::ClipItem::fromDib(std::move(dib));
    }
   }
  }
 }
 Medium m;if(get(CF_UNICODETEXT,m)){
  Lock b(m.value.hGlobal);if(!b.data)return {};
  auto s=reinterpret_cast<const wchar_t*>(b.data);auto cap=std::min<size_t>(b.size/sizeof(wchar_t),5000),len=wcsnlen_s(s,cap);
  if(len&&len<cap)return di::ClipItem::fromText(std::wstring(s,len));
 }
 return {};
}
inline HRESULT clipDataObject(const di::ClipItem& item,IDataObject** out){
 using namespace transfer;
 if(!out)return E_POINTER;*out=nullptr;
 try{
  CLIPFORMAT type=CF_UNICODETEXT;std::vector<unsigned char> bytes;
  if(item.kind==di::ClipKind::Files){type=CF_HDROP;bytes=fileBytes(item.files);}
  else if(item.kind==di::ClipKind::Image){type=CF_DIB;if(item.dib.size()>di::maxClipImage)return E_INVALIDARG;bytes=item.dib;}
  else if(!item.text.empty()&&item.text.size()<5000){bytes.resize((item.text.size()+1)*sizeof(wchar_t));memcpy(bytes.data(),item.text.c_str(),bytes.size());}
  if(bytes.empty())return E_INVALIDARG;
  *out=new Data(type,std::move(bytes));return S_OK;
 }catch(const std::bad_alloc&){return E_OUTOFMEMORY;}
}
inline bool copyClip(HWND owner,const di::ClipItem& item){
 ComPtr<IDataObject> data;if(FAILED(clipDataObject(item,&data)))return false;
 const auto type=item.kind==di::ClipKind::Files?CF_HDROP:item.kind==di::ClipKind::Image?CF_DIB:CF_UNICODETEXT;
 auto format=transfer::fmt(static_cast<CLIPFORMAT>(type));transfer::Medium m;
 if(FAILED(data->GetData(&format,&m.value))||!OpenClipboard(owner))return false;
 const bool ok=EmptyClipboard()&&SetClipboardData(type,m.value.hGlobal);
 if(ok)m.value={};CloseClipboard();return ok;
}
inline HRESULT dragClip(const di::ClipItem& item,DWORD* effect){
 ComPtr<IDataObject> data;auto hr=clipDataObject(item,&data);if(FAILED(hr))return hr;
 ComPtr<IDropSource> source;source.Attach(new(std::nothrow) transfer::DropSource);if(!source)return E_OUTOFMEMORY;
 DWORD result=0;hr=DoDragDrop(data.Get(),source.Get(),DROPEFFECT_COPY,&result);if(effect)*effect=result;return hr;
}
