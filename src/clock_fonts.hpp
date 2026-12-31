#pragma once
#include <dwrite_3.h>
#include <filesystem>
#include <fstream>
#include <vector>
#include <wrl/client.h>

namespace di {
inline bool unpackAnurati(IDWriteFactory* factory,const std::filesystem::path& dir){
 using Microsoft::WRL::ComPtr;
 ComPtr<IDWriteFactory5> unpacker;
 if(FAILED(factory->QueryInterface(IID_PPV_ARGS(&unpacker))))return false;
 std::ifstream input(dir/L"Anurati-Regular.woff",std::ios::binary|std::ios::ate);
 auto length=input.tellg();
 if(length<=0||length>2*1024*1024)return false;
 std::vector<char> bytes(static_cast<size_t>(length));
 input.seekg(0);if(!input.read(bytes.data(),bytes.size()))return false;
 ComPtr<IDWriteFontFileStream> stream;
 if(FAILED(unpacker->UnpackFontFile(DWRITE_CONTAINER_TYPE_WOFF,bytes.data(),UINT32(bytes.size()),&stream)))return false;
 UINT64 size=0;const void* data=nullptr;void* context=nullptr;
 if(FAILED(stream->GetFileSize(&size))||!size||size>2*1024*1024||FAILED(stream->ReadFileFragment(&data,0,size,&context)))return false;
 auto temporary=dir/L"Anurati-Regular.tmp";
 std::ofstream out(temporary,std::ios::binary);out.write(static_cast<const char*>(data),size);out.close();
 stream->ReleaseFileFragment(context);
 return out&&MoveFileExW(temporary.c_str(),(dir/L"Anurati-Regular.otf").c_str(),MOVEFILE_REPLACE_EXISTING);
}
inline Microsoft::WRL::ComPtr<IDWriteFontCollection1> clockFonts(IDWriteFactory* factory,const std::filesystem::path& directory,const std::filesystem::path& account){
 using Microsoft::WRL::ComPtr;
 ComPtr<IDWriteFactory3> dw;
 ComPtr<IDWriteFontSetBuilder> builder;
 if(FAILED(factory->QueryInterface(IID_PPV_ARGS(&dw)))||FAILED(dw->CreateFontSetBuilder(&builder)))return {};
 for(auto file:{L"Anurati-Regular.otf",L"Amanojaku Demo.otf",L"OnsenJapanDemoRegular.ttf"}){
  ComPtr<IDWriteFontFaceReference> face;
  for(auto root:{&account,&directory}){
   if(SUCCEEDED(dw->CreateFontFaceReference((*root/file).c_str(),nullptr,0,DWRITE_FONT_SIMULATIONS_NONE,&face))&&
      SUCCEEDED(builder->AddFontFaceReference(face.Get())))break;
  }
 }
 ComPtr<IDWriteFontSet> set;
 ComPtr<IDWriteFontCollection1> fonts;
 if(FAILED(builder->CreateFontSet(&set))||FAILED(dw->CreateFontCollectionFromFontSet(set.Get(),&fonts)))return {};
 return fonts;
}
}
