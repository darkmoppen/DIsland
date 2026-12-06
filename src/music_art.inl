 // Called only on the existing SMTC worker. Check that WIC can decode a pixel
 // before publishing a path, and never overwrite a bitmap the UI cached.
 template<class Properties> bool readArt(const Properties& properties,MediaState& s){
  try{
   auto thumb=properties.Thumbnail();if(!thumb)return false;
   auto stream=thumb.OpenReadAsync().get();const auto size=stream.Size();if(!size||size>8*1024*1024)return false;
   winrt::Windows::Storage::Streams::DataReader reader(stream.GetInputStreamAt(0));
   std::vector<uint8_t> bytes(static_cast<size_t>(size));uint32_t off=0;
   while(off<bytes.size()){auto n=reader.LoadAsync(static_cast<uint32_t>(bytes.size()-off)).get();if(!n)return false;
    reader.ReadBytes(winrt::array_view<uint8_t>(bytes.data()+off,bytes.data()+off+n));off+=n;}
   if(!s.art.empty()&&lastArtBytes==bytes)return true;
   ComPtr<IWICImagingFactory> wic;ComPtr<IWICStream> mem;ComPtr<IWICBitmapDecoder> dec;ComPtr<IWICBitmapFrameDecode> frame;
   if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic)))||
      FAILED(wic->CreateStream(&mem))||FAILED(mem->InitializeFromMemory(bytes.data(),off))||
      FAILED(wic->CreateDecoderFromStream(mem.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&dec))||FAILED(dec->GetFrame(0,&frame)))return false;
   UINT w=0,h=0;if(FAILED(frame->GetSize(&w,&h))||!w||!h||w>16384||h>16384)return false;
   WICRect pixel{0,0,1,1};BYTE probe[32]{};if(FAILED(frame->CopyPixels(&pixel,32,32,probe)))return false;
   auto path=std::filesystem::path(configdir())/(L"art-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(++artGeneration)+L".bin");
   {std::ofstream f(path,std::ios::binary);f.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());f.close();if(!f){std::error_code ec;std::filesystem::remove(path,ec);return false;}}
   artFiles.push_back(path);s.art=path.wstring();lastArtBytes=std::move(bytes);
   if(artFiles.size()>3){std::error_code ec;std::filesystem::remove(artFiles.front(),ec);artFiles.pop_front();}return true;
  }catch(...){return false;}
 }
