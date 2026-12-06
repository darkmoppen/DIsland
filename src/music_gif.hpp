#pragma once
#include <algorithm>
#include <cwctype>
#include <filesystem>
#include <random>
#include <vector>

namespace di {
struct MusicGifChoice {
 std::filesystem::path source, selected;
 std::wstring track;
 template<class Pick> const std::filesystem::path& update(const std::filesystem::path& path,const std::wstring& key,Pick pick){
  if(path==source&&key==track)return selected;
  auto previous=source==path?selected:std::filesystem::path{};
  source=path;track=key;selected.clear();
  std::error_code ec;
  if(std::filesystem::is_regular_file(path,ec)){selected=path;return selected;}
  std::vector<std::filesystem::path> files;
  for(std::filesystem::directory_iterator it(path,ec),end;!ec&&it!=end;it.increment(ec)){
   auto ext=it->path().extension().wstring();std::transform(ext.begin(),ext.end(),ext.begin(),::towlower);
   std::error_code entryError;if(ext==L".gif"&&it->is_regular_file(entryError))files.push_back(it->path());
  }
  if(files.size()>1)std::erase(files,previous);
  if(!files.empty())selected=files[files.size()==1?0:pick(files.size())];
  return selected;
 }
};
}
