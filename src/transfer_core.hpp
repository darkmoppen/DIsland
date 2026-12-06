#pragma once
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace di {
enum class ShelfKind { Folders, Images, Video, Audio, Documents, Other };
inline ShelfKind shelfKind(const std::filesystem::path& p,bool directory){
 if(directory)return ShelfKind::Folders;
 auto e=p.extension().wstring();
 for(auto& c:e)if(c>=L'A'&&c<=L'Z')c+=L'a'-L'A';
 auto oneOf=[&](std::initializer_list<std::wstring_view> types){return std::find(types.begin(),types.end(),e)!=types.end();};
 if(oneOf({L".png",L".jpg",L".jpeg",L".gif",L".webp",L".avif",L".bmp",L".tiff",L".tif",L".heic",L".svg",L".ico"}))return ShelfKind::Images;
 if(oneOf({L".mp4",L".mkv",L".mov",L".avi",L".webm",L".wmv",L".m4v",L".mpeg",L".mpg"}))return ShelfKind::Video;
 if(oneOf({L".wav",L".mp3",L".flac",L".aac",L".m4a",L".ogg",L".opus",L".wma"}))return ShelfKind::Audio;
 if(oneOf({L".txt",L".md",L".pdf",L".doc",L".docx",L".odt",L".rtf",L".csv",L".xls",L".xlsx",L".ppt",L".pptx",L".epub"}))return ShelfKind::Documents;
 return ShelfKind::Other;
}
enum class ClipKind { Text, Link, Image, Files };
inline constexpr size_t maxClipImage=16*1024*1024, maxClipBytes=32*1024*1024;
inline constexpr size_t maxClipEntries=20, maxFilesPerClip=64;
struct ClipItem {
 ClipKind kind=ClipKind::Text;std::wstring text;std::vector<std::wstring> files;std::vector<unsigned char> dib;
 bool operator==(const ClipItem&) const=default;
 static ClipItem fromText(std::wstring value){
  ClipItem item;item.text=std::move(value);
  std::wstring_view s=item.text;const auto a=s.find_first_not_of(L" \t\r\n");
  if(a!=s.npos){s=s.substr(a,s.find_last_not_of(L" \t\r\n")-a+1);
   auto prefix=[&](std::wstring_view p){return s.size()>p.size()&&std::equal(p.begin(),p.end(),s.begin(),[](wchar_t a,wchar_t b){return a==b||(b>=L'A'&&b<=L'Z'&&a==b+(L'a'-L'A'));});};
   const size_t start=prefix(L"https://")?8:prefix(L"http://")?7:0;
   if(start&&s.find_first_of(L" \t\r\n")==s.npos&&s.find_first_of(L"/?#",start)!=start)item.kind=ClipKind::Link;
  }
  return item;
 }
 static ClipItem fromFiles(std::vector<std::wstring> paths){ClipItem i;i.kind=ClipKind::Files;i.files=std::move(paths);return i;}
 static ClipItem fromDib(std::vector<unsigned char> bytes){ClipItem i;i.kind=ClipKind::Image;i.dib=std::move(bytes);return i;}
 bool rich()const{return kind==ClipKind::Image||kind==ClipKind::Files;}
 size_t bytes()const{size_t n=dib.size()+text.size()*sizeof(wchar_t);for(auto& f:files)n+=(f.size()+1)*sizeof(wchar_t);return n;}
};
class ClipHistory {
 bool enabled_=false,rich_=false;std::vector<ClipItem> entries_;
public:
 void setEnabled(bool on){enabled_=on;if(!on)clear();}
 void setRichEnabled(bool on){rich_=on;if(!on)std::erase_if(entries_,[](const ClipItem& i){return i.rich();});}
 bool enabled()const{return enabled_;}
 bool richEnabled()const{return rich_;}
 void clear(){entries_.clear();}
 const auto& items()const{return entries_;}
 std::vector<std::wstring> filePaths()const{
  std::vector<std::wstring> paths;std::set<std::wstring> seen;
  for(auto& item:entries_)if(item.kind==ClipKind::Files)
   for(auto& p:item.files)if(seen.insert(p).second)paths.push_back(p);
  return paths;
 }
 bool removeFiles(const std::vector<std::wstring>& paths){
  const std::set<std::wstring> remove(paths.begin(),paths.end());bool changed=false;
  for(auto& item:entries_)if(item.kind==ClipKind::Files)
   changed|=std::erase_if(item.files,[&](const auto& p){return remove.contains(p);})!=0;
  std::erase_if(entries_,[](const auto& i){return i.kind==ClipKind::Files&&i.files.empty();});
  return changed;
 }
 bool restoreFiles(const std::vector<std::wstring>& paths){
  if(!enabled_||!rich_)return false;
  auto existing=filePaths();std::set<std::wstring> seen(existing.begin(),existing.end());
  std::vector<std::wstring> pending;size_t bytes=0;
  for(const auto& i:entries_)bytes+=i.bytes();
  for(const auto& p:paths)if(!p.empty()&&p.size()<=32767&&seen.insert(p).second){
   bytes+=(p.size()+1)*sizeof(wchar_t);if(bytes>maxClipBytes)return false;
   pending.push_back(p);
  }
  if(pending.empty())return true;
  size_t room=(maxClipEntries-entries_.size())*maxFilesPerClip;
  for(const auto& item:entries_)if(item.kind==ClipKind::Files)room+=maxFilesPerClip-item.files.size();
  if(room<pending.size())return false;
  // Prepare an entire replacement before committing so an allocation failure
  // cannot leave partial restoration or evict a more recent Clipboard entry.
  auto next=entries_;size_t at=0;
  auto fill=[&](auto& files){
   while(at<pending.size()&&files.size()<maxFilesPerClip)files.push_back(std::move(pending[at++]));
  };
  for(auto& item:next)if(item.kind==ClipKind::Files)fill(item.files);
  while(at<pending.size()){
   std::vector<std::wstring> files;fill(files);next.push_back(ClipItem::fromFiles(std::move(files)));
  }
  entries_.swap(next);return true;
 }
 bool remember(ClipItem i){
  const auto bytes=i.bytes();
  if(!enabled_||(!rich_&&i.rich())||!bytes||bytes>maxClipImage||
      (!i.rich()&&i.text.size()>=5000)||(i.kind==ClipKind::Files&&i.files.size()>maxFilesPerClip))return false;
  std::erase(entries_,i);entries_.insert(entries_.begin(),std::move(i));
   size_t total=0, keep=0;for(;keep<entries_.size()&&keep<maxClipEntries;++keep){total+=entries_[keep].bytes();if(total>maxClipBytes)break;}
  entries_.resize(keep);return true;
 }
};
}
