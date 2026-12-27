#include "../src/transfer_win.hpp"
#include "../src/startup.hpp"
#include <iostream>
#include <stdexcept>
#define REQUIRE(x) do{if(!(x))throw std::runtime_error(#x);}while(0)
// In-process clipboard source advertising rich data and its text fallback.
struct FixtureFormats final : IDataObject {
 ComPtr<IDataObject> primary, fallback;
 int richReads=0;
 HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out)override{
  if(!out)return E_POINTER;*out=nullptr;
  if(id!=IID_IUnknown&&id!=IID_IDataObject)return E_NOINTERFACE;
  *out=static_cast<IDataObject*>(this);AddRef();return S_OK;
 }
 ULONG STDMETHODCALLTYPE AddRef()override{return 1;}
 ULONG STDMETHODCALLTYPE Release()override{return 1;}
 HRESULT STDMETHODCALLTYPE QueryGetData(FORMATETC* f)override{
  return primary->QueryGetData(f)==S_OK?S_OK:fallback->QueryGetData(f);
 }
 HRESULT STDMETHODCALLTYPE GetData(FORMATETC* f,STGMEDIUM* m)override{
  if(primary->QueryGetData(f)==S_OK){++richReads;return primary->GetData(f,m);}
  return fallback->GetData(f,m);
 }
 HRESULT STDMETHODCALLTYPE GetDataHere(FORMATETC*,STGMEDIUM*)override{return E_NOTIMPL;}
 HRESULT STDMETHODCALLTYPE GetCanonicalFormatEtc(FORMATETC*,FORMATETC*)override{return E_NOTIMPL;}
 HRESULT STDMETHODCALLTYPE SetData(FORMATETC*,STGMEDIUM*,BOOL)override{return E_NOTIMPL;}
 HRESULT STDMETHODCALLTYPE EnumFormatEtc(DWORD,IEnumFORMATETC**)override{return E_NOTIMPL;}
 HRESULT STDMETHODCALLTYPE DAdvise(FORMATETC*,DWORD,IAdviseSink*,DWORD*)override{return E_NOTIMPL;}
 HRESULT STDMETHODCALLTYPE DUnadvise(DWORD)override{return E_NOTIMPL;}
 HRESULT STDMETHODCALLTYPE EnumDAdvise(IEnumSTATDATA**)override{return E_NOTIMPL;}
};
int main(){
 if(FAILED(OleInitialize(nullptr)))return 1;
 struct Uninit{~Uninit(){OleUninitialize();}} uninit;
 try{
  ComPtr<IWICImagingFactory> wic;
  REQUIRE(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic))));
  auto roundTrip=[&](const di::ClipItem& value,CLIPFORMAT id){
   ComPtr<IDataObject> data;REQUIRE(SUCCEEDED(clipDataObject(value,&data)));
   ComPtr<IEnumFORMATETC> formats;REQUIRE(SUCCEEDED(data->EnumFormatEtc(DATADIR_GET,&formats)));
   FORMATETC format{};REQUIRE(formats->Next(1,&format,nullptr)==S_OK&&format.cfFormat==id);
   STGMEDIUM first{},second{};
   REQUIRE(SUCCEEDED(data->GetData(&format,&first)));REQUIRE(SUCCEEDED(data->GetData(&format,&second)));
   REQUIRE(first.hGlobal!=second.hGlobal);ReleaseStgMedium(&first);ReleaseStgMedium(&second);
   auto item=readClip(*data.Get(),true,*wic.Get());REQUIRE(item&&item->kind==value.kind);
   if(value.kind==di::ClipKind::Files){REQUIRE(item->files==value.files);REQUIRE(!readClip(*data.Get(),false,*wic.Get()));}
   if(value.kind==di::ClipKind::Text)REQUIRE(item->text==value.text);
   if(value.kind==di::ClipKind::Image)REQUIRE(!item->dib.empty());
  };
  roundTrip(di::ClipItem::fromText(L"日本語 café"),CF_UNICODETEXT);
   roundTrip(di::ClipItem::fromFiles({L"C:\\test\\日本語.txt",L"C:\\test\\one two\\x.txt"}),CF_HDROP);
   {
    std::vector<std::wstring> files;
    for(int i=0;i<80;++i)files.push_back(L"C:\\test\\file"+std::to_wstring(i)+L".txt");
    ComPtr<IDataObject> data;REQUIRE(SUCCEEDED(clipDataObject(di::ClipItem::fromFiles(files),&data)));
    transfer::Medium medium;auto format=transfer::fmt(CF_HDROP);
    REQUIRE(SUCCEEDED(data->GetData(&format,&medium.value)));
    const auto drop=reinterpret_cast<HDROP>(medium.value.hGlobal);
    REQUIRE(DragQueryFileW(drop,0xffffffff,nullptr,0)==80);
    wchar_t last[64]{};REQUIRE(DragQueryFileW(drop,79,last,64)>0&&files.back()==last);
   }
  BITMAPINFOHEADER h{sizeof h,1,1,1,32,BI_RGB,4};
  std::vector<unsigned char> dib(sizeof h+4,0);memcpy(dib.data(),&h,sizeof h);dib[sizeof h+2]=255;
   roundTrip(di::ClipItem::fromDib(std::move(dib)),CF_DIB);
   const auto png=static_cast<CLIPFORMAT>(RegisterClipboardFormatW(L"PNG"));
   ComPtr<IDataObject> pngOnly;
   pngOnly.Attach(new transfer::Data(png,{
    137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,1,0,0,0,1,8,2,0,0,0,
    144,119,83,222,0,0,0,12,73,68,65,84,120,156,99,168,214,189,3,0,2,171,1,133,
    34,242,242,160,0,0,0,0,73,69,78,68,174,66,96,130
   }));
   auto image=readClip(*pngOnly.Get(),true,*wic.Get());REQUIRE(image&&image->kind==di::ClipKind::Image);
   REQUIRE(image->dib.size()==sizeof(BITMAPINFOHEADER)+4);
   REQUIRE(image->dib[sizeof(BITMAPINFOHEADER)]==220);
   REQUIRE(!readClip(*pngOnly.Get(),false,*wic.Get()));
   ComPtr<IDataObject> emptyFiles;
   REQUIRE(FAILED(clipDataObject(di::ClipItem::fromFiles({}),&emptyFiles)));

   FixtureFormats combined;
   REQUIRE(SUCCEEDED(clipDataObject(di::ClipItem::fromText(L"source fallback"),&combined.fallback)));
   REQUIRE(SUCCEEDED(clipDataObject(di::ClipItem::fromFiles({L"C:\\private.txt"}),&combined.primary)));
   REQUIRE(!readClip(combined,false,*wic.Get())&&combined.richReads==0);
   auto files=readClip(combined,true,*wic.Get());REQUIRE(files&&files->kind==di::ClipKind::Files);
   combined.primary.Reset();combined.primary.Attach(new transfer::Data(CF_DIB,{1,2,3,4}));
   auto fallback=readClip(combined,true,*wic.Get());REQUIRE(fallback&&fallback->text==L"source fallback");

  const auto dir=std::filesystem::temp_directory_path()/(L"disland-startup-test-"+std::to_wstring(std::chrono::steady_clock::now().time_since_epoch().count()));
  struct Cleanup{std::filesystem::path p;~Cleanup(){std::error_code ec;std::filesystem::remove_all(p,ec);}} cleanup{dir};
  std::filesystem::create_directory(dir);
  const auto path=dir/L"DIsland Test.exe",other=dir/L"Other App.exe";
  REQUIRE(di::startupState(dir,path)==di::StartupState::Off);
  REQUIRE(!di::migrateStartup(dir,path));
  REQUIRE(!std::filesystem::exists(dir/L"DIsland.lnk"));
  REQUIRE(SUCCEEDED(di::setStartup(dir,path,true)));
  REQUIRE(di::startupState(dir,path)==di::StartupState::On);
  REQUIRE(di::startupState(dir,other)==di::StartupState::Conflict);
  REQUIRE(FAILED(di::setStartup(dir,other,true)));
  REQUIRE(FAILED(di::setStartup(dir,other,false)));
  REQUIRE(di::migrateStartup(dir,other));
  REQUIRE(di::startupState(dir,other)==di::StartupState::On);
  REQUIRE(di::migrateStartup(dir,path));
  REQUIRE(di::startupState(dir,path)==di::StartupState::On);
   REQUIRE(SUCCEEDED(di::setStartup(dir,path,false)));
   REQUIRE(!std::filesystem::exists(dir/L"DIsland.lnk"));
   REQUIRE(SUCCEEDED(di::setStartup(dir,path,false)));
   REQUIRE(!std::filesystem::exists(dir/L"DIsland.lnk"));
   {
    ComPtr<IShellLinkW> foreign;ComPtr<IPersistFile> persist;
    REQUIRE(SUCCEEDED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&foreign))));
    REQUIRE(SUCCEEDED(foreign->SetPath(path.c_str())));
    REQUIRE(SUCCEEDED(foreign.As(&persist)));
    REQUIRE(SUCCEEDED(persist->Save((dir/L"DIsland.lnk").c_str(),TRUE)));
   }
   REQUIRE(di::startupState(dir,path)==di::StartupState::Conflict);
   REQUIRE(!di::migrateStartup(dir,other));
   REQUIRE(FAILED(di::setStartup(dir,path,false))&&std::filesystem::exists(dir/L"DIsland.lnk"));
   REQUIRE(FAILED(di::setStartup(dir,path,true))&&di::startupState(dir,path)==di::StartupState::Conflict);
   REQUIRE(FAILED(di::setStartup(dir/L"absent",path,true)));
  std::cout<<"Windows release tests passed\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
