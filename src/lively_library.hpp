#pragma once
#include "core.hpp"
#include <array>
#include <cstdint>
namespace di::lively {
// Zero is a mute state, never a restore target.
struct Volume {
 bool muted=false;
 int audible=50;
 bool observe(int value){
  if(value<0||value>100)return false;
  const bool changed=muted!=(value==0)||(value>0&&audible!=value);
  muted=value==0;if(value)audible=value;
  return changed;
 }
 template<class Send> bool toggle(Send send){
  const int target=muted?std::clamp(audible,1,100):0;
  if(!send(L"app --volume "+std::to_wstring(target)))return false;
  observe(target);return true;
 }
};
inline std::wstring identity(const fs::path& path){
 auto s=lower(path.lexically_normal().wstring());
 std::replace(s.begin(),s.end(),L'/',L'\\');
 return s;
}
// The full source path is also stored and checked before using this index.
inline std::wstring key(const fs::path& path){
 std::uint64_t n=14695981039346656037ull;
 for(wchar_t ch:identity(path)){n^=std::uint64_t(ch);n*=1099511628211ull;}
 return L"live_"+std::to_wstring(n);
}
inline bool sameVideo(const fs::path& source,const fs::path& candidate){
 std::error_code ec;
 if(!fs::is_regular_file(candidate,ec))return false;
 if(identity(source)==identity(candidate)||fs::equivalent(source,candidate,ec))return true;
 // Lively can copy files into its project. A name alone is ambiguous.
 if(lower(source.filename().wstring())!=lower(candidate.filename().wstring()))return false;
 const auto size=fs::file_size(source,ec);
 if(ec||!size||fs::file_size(candidate,ec)!=size||ec)return false;
 std::ifstream a(source,std::ios::binary),b(candidate,std::ios::binary);
 std::array<char,32768> left{},right{};
 for(std::uintmax_t done=0;done<size;){
  const auto n=static_cast<std::streamsize>(std::min<std::uintmax_t>(size-done,left.size()));
  if(!a.read(left.data(),n)||!b.read(right.data(),n)||!std::equal(left.begin(),left.begin()+n,right.begin()))return false;
  done+=n;
 }
 return true;
}
template<class Read>
fs::path locate(const fs::path& source,const fs::path& cached,const std::vector<fs::path>& roots,Read read){
 auto match=[&](const fs::path& dir){
  if(dir.empty())return false;
  const auto name=read(dir/L"LivelyInfo.json",L"FileName");
  if(name.empty())return false;
  fs::path file(name);
  if(file.is_relative())file=dir/file;
  return sameVideo(source,file.lexically_normal());
 };
 if(match(cached))return cached;
 for(const auto& root:roots){
  if(root.empty())continue;
  if(match(root))return root;
  for(const auto& path:{root/L"wallpapers",root/L"SaveData"/L"wptmp",root}){
   std::error_code ec;
   for(fs::directory_iterator it(path,fs::directory_options::skip_permission_denied,ec),end;!ec&&it!=end;it.increment(ec)){
    if(it->is_directory(ec)&&match(it->path()))return it->path();
   }
  }
 }
 return {};
}
inline std::wstring commandPath(const fs::path& project,const fs::path& store,const fs::path& local){
 const auto relative=project.lexically_relative(store);
 if(!relative.empty()&&*relative.begin()!=L"..")return (local/relative).wstring();
 return project.wstring();
}
enum class Action{Reuse,Import,Unresolved};
inline Action decide(bool found,bool known,bool explicitRetry){
 return found?Action::Reuse:known&&!explicitRetry?Action::Unresolved:Action::Import;
}
}
