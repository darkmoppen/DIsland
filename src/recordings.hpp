#pragma once
#include <algorithm>
#include <filesystem>
#include <string_view>
#include <vector>

namespace di {
inline bool recordingFilename(std::wstring_view name){
 if(name.ends_with(L"-video.mp4"))name.remove_suffix(10);
 else if(name.ends_with(L".mp4"))name.remove_suffix(4);
 else return false;
 if(!name.starts_with(L"DIsland-"))return false;
 name.remove_prefix(8);
 if(name.size()!=19||name[8]!=L'-'||name[15]!=L'-')return false;
 for(size_t i=0;i<name.size();++i)if(i!=8&&i!=15&&(name[i]<L'0'||name[i]>L'9'))return false;
 return true;
}
inline std::vector<std::filesystem::path> recentRecordings(const std::vector<std::filesystem::path>& folders,size_t limit){
 namespace fs=std::filesystem;
 struct Entry{fs::file_time_type time;fs::path path;};
 std::vector<Entry> files;
 for(const auto& folder:folders){
  if(folder.empty())continue;
  std::error_code error;
  for(fs::directory_iterator it(folder,fs::directory_options::skip_permission_denied,error),end;
      !error&&it!=end;it.increment(error)){
   std::error_code statusError;
   if(!recordingFilename(it->path().filename().wstring())||!fs::is_regular_file(it->symlink_status(statusError)))continue;
   const auto time=it->last_write_time(statusError);
   if(!statusError)files.push_back({time,it->path()});
  }
 }
 std::sort(files.begin(),files.end(),[](const auto& a,const auto& b){return a.time!=b.time?a.time>b.time:a.path>b.path;});
 std::vector<fs::path> result;
 for(auto& file:files){
  if(result.size()==limit)break;
  if(std::find(result.begin(),result.end(),file.path)==result.end())result.push_back(std::move(file.path));
 }
 return result;
}
}
