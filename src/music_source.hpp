#pragma once
#include "core.hpp"
namespace di {
inline bool browserSource(std::wstring id){
 id=lower(id);
 for(auto part:{L"chrome",L"chromium",L"msedge",L"microsoftedge",L"microsoft.edge",L"firefox",L"mozilla",L"brave",L"vivaldi",L"opera",L"browser",L"waterfox",L"floorp",L"librewolf",L"zen.exe",L"arc.exe",L"webview",L"http://",L"https://"})
  if(id.find(part)!=id.npos)return true;
 return false;
}
inline bool musicSource(std::wstring id,bool music,bool video){
 if(id.empty()||video||browserSource(id))return false;
 if(music)return true;
 id=lower(id);
 for(auto part:{L"metrolist",L"spotify",L"applemusic",L"musicbee",L"foobar2000",L"tidal",L"deezer",L"aimp",L"winamp",L"itunes",L"qobuz",L"audacious"})
  if(id.find(part)!=id.npos)return true;
 return false;
}
inline bool playerImage(std::wstring source,std::wstring image){
 source=lower(source);image=lower(image);
 if(image.empty()||browserSource(image)||browserSource(source))return false;
 if(source==image||source==fs::path(image).stem().wstring())return true;
 for(auto name:{L"metrolist",L"spotify",L"musicbee",L"foobar2000",L"applemusic",L"tidal",L"deezer",L"itunes",L"aimp",L"winamp",L"qobuz",L"audacious",L"vlc"})
  if(image==std::wstring(name)+L".exe"&&source.find(name)!=source.npos)return true;
 return false;
}
inline bool transportLabel(const std::wstring& name,bool shuffle){
 if(shuffle)return name==L"shuffle"||name==L"toggle shuffle"||name==L"shuffle on"||name==L"shuffle off"||name==L"enable shuffle"||name==L"disable shuffle";
 return name==L"repeat"||name==L"loop"||name==L"repeat one"||name==L"repeat all"||name==L"repeat off"||name==L"toggle repeat"||name==L"repeat mode"||name==L"cycle repeat mode";
}
}
