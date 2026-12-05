#pragma once
#include <chrono>
#include <filesystem>
#include <optional>
#include <string>

namespace di {
enum class PersonalAsset { Profile, MusicGif };
inline std::wstring personalPrefix(PersonalAsset kind){return kind==PersonalAsset::Profile?L"profile-":L"music-gif-";}
inline bool managedPersonalAsset(const std::filesystem::path& p,const std::filesystem::path& dir,PersonalAsset kind){
 std::error_code ec;
 if(!p.filename().wstring().starts_with(personalPrefix(kind))||!std::filesystem::equivalent(p.parent_path(),dir,ec))return false;
 return std::filesystem::is_regular_file(std::filesystem::symlink_status(p,ec));
}
inline std::optional<std::filesystem::path> importPersonalAsset(const std::filesystem::path& source,const std::filesystem::path& dir,PersonalAsset kind){
 namespace fs=std::filesystem;std::error_code ec;
 if(!fs::is_regular_file(source,ec))return {};
 if(managedPersonalAsset(source,dir,kind))return source;
 fs::create_directories(dir,ec);if(ec)return {};
 auto ext=source.extension().wstring();
 if(ext.size()>12||ext.find_first_not_of(L".abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789")!=ext.npos)ext.clear();
 const auto stamp=std::to_wstring(std::chrono::steady_clock::now().time_since_epoch().count());
 for(int i=0;i<16;++i){
  auto dest=dir/(personalPrefix(kind)+stamp+L"-"+std::to_wstring(i)+ext);
  if(fs::copy_file(source,dest,fs::copy_options::none,ec))return dest;
  if(ec!=std::errc::file_exists)return {};
 }
 return {};
}
}
