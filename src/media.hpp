#pragma once
#include "win.hpp"
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Media.h>
#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.Storage.Streams.h>
#include <deque>
#include "music_timing.hpp"
#include "music_source.hpp"
#include <condition_variable>
#include <utility>
#include <UIAutomation.h>
using namespace winrt::Windows::Media::Control;
inline std::wstring urlEncode(const std::wstring&s){std::wstring out;const wchar_t*h=L"0123456789ABCDEF";for(unsigned char c:utf8(s)){if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.'||c=='~')out+=wchar_t(c);else{out+=L'%';out+=h[c>>4];out+=h[c&15];}}return out;}
inline std::wstring httpGet(const std::wstring& host,const std::wstring& path){struct H{HINTERNET h{};~H(){if(h)WinHttpCloseHandle(h);}};H s{WinHttpOpen(L"DIsland/0.1 (local desktop shell)",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,nullptr,nullptr,0)};if(!s.h)return {};WinHttpSetTimeouts(s.h,2500,2500,3500,3500);H c{WinHttpConnect(s.h,host.c_str(),INTERNET_DEFAULT_HTTPS_PORT,0)};if(!c.h)return {};H r{WinHttpOpenRequest(c.h,L"GET",path.c_str(),nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE)};if(!r.h||!WinHttpSendRequest(r.h,WINHTTP_NO_ADDITIONAL_HEADERS,0,WINHTTP_NO_REQUEST_DATA,0,0,0)||!WinHttpReceiveResponse(r.h,nullptr))return {};DWORD status=0,n=sizeof status;WinHttpQueryHeaders(r.h,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&status,&n,nullptr);if(status!=200)return {};std::string data;char b[4096];DWORD got;while(WinHttpReadData(r.h,b,sizeof b,&got)&&got){data.append(b,got);if(data.size()>1024*1024)return {};}return utf8(data);}
struct MediaState{std::wstring source,title,artist,album,art,status=L"Waiting for Windows media session",plain;std::shared_ptr<const std::vector<di::Line>> timed;const std::vector<di::Line>& lines()const{static const std::vector<di::Line> empty;return timed?*timed:empty;}double pos=0,duration=0;bool playing=false,shuffle=false,shuffleSupported=false,repeatSupported=false;int repeatMode=0;std::chrono::steady_clock::time_point stamp=std::chrono::steady_clock::now();double now()const{return std::clamp(pos+(playing?std::chrono::duration<double>(std::chrono::steady_clock::now()-stamp).count():0.),0.,std::max(0.,duration));}};
class Media {
 std::mutex lock;MediaState state;std::deque<std::pair<int,double>> commands;std::atomic<bool> lookup{false},retry{false};
 di::ArtworkSchedule artSchedule;std::vector<uint8_t> lastArtBytes;unsigned artGeneration=0;std::deque<std::filesystem::path> artFiles;
#include "media_controls.inl"
std::atomic<bool> refreshSource{false};
std::jthread worker;
#include "music_art.inl"
 void run(std::stop_token stop){try{winrt::init_apartment(winrt::apartment_type::multi_threaded);auto manager=GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get();std::wstring prev;MediaState s;double lastRaw=-1;while(!stop.stop_requested()){try{const bool filtered=onlyMusic.load();
 auto session=selectSession(manager,filtered);
 std::deque<std::pair<int,double>> jobs;std::wstring requestedSource;
 {std::lock_guard g(lock);jobs.swap(commands);requestedSource=commandSource;}
 if(!session){s=MediaState{};prev.clear();lastRaw=-1;}else{
 const auto source=std::wstring(session.SourceAppUserModelId());
 if(requestedSource!=source||filtered!=onlyMusic.load())jobs.clear();
 s.source=source;
 for(auto [cmd,value]:jobs){if(cmd==0)session.TryTogglePlayPauseAsync().get();if(cmd==1)session.TrySkipPreviousAsync().get();if(cmd==2)session.TrySkipNextAsync().get();if(cmd==3)session.TryChangePlaybackPositionAsync((int64_t)(value*10000000)).get();if(cmd==4||cmd==5)changeMode(session,source,cmd,value);}auto p=session.TryGetMediaPropertiesAsync().get();auto title=std::wstring(p.Title()),artist=std::wstring(p.Artist()),album=std::wstring(p.AlbumTitle());auto key=source+L"\n"+title+L"\n"+artist+L"\n"+album;auto timeline=session.GetTimelineProperties();double raw=timeline.Position().count()/10000000.;s.duration=std::max(0.,timeline.EndTime().count()/10000000.);const auto playback=session.GetPlaybackInfo();const auto buttons=playback.Controls();const auto repeat=playback.AutoRepeatMode();const auto shuffle=playback.IsShuffleActive();s.shuffleSupported=buttons&&buttons.IsShuffleEnabled();s.repeatSupported=buttons&&buttons.IsRepeatEnabled();s.repeatMode=repeat?int(repeat.Value()):0;s.shuffle=shuffle&&shuffle.Value();bool playing=playback.PlaybackStatus()==GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing;bool changed=key!=prev;auto now=std::chrono::steady_clock::now();if(changed||raw!=lastRaw||playing!=s.playing||!jobs.empty()){s.pos=raw;s.stamp=now;lastRaw=raw;}s.playing=playing;s.title=title;s.artist=artist;s.album=album;if(changed){prev=key;s.timed.reset();s.plain.clear();s.status=L"Lyrics lookup disabled";s.art.clear();artSchedule.reset();}double seconds=std::chrono::duration<double>(now.time_since_epoch()).count();if(!title.empty()&&artSchedule.due(seconds)){bool ready=readArt(p,s);artSchedule.finish(seconds,ready);}{std::lock_guard g(lock);if(filtered==onlyMusic.load())state=s;}bool requested=retry.exchange(false);if(lookup&&filtered==onlyMusic.load()&&(changed||requested)){s.timed.reset();s.plain.clear();s.status=L"Looking up lyrics...";{std::lock_guard g(lock);if(filtered==onlyMusic.load())state=s;}try{auto path=L"/api/get?track_name="+urlEncode(title)+L"&artist_name="+urlEncode(artist);if(!album.empty())path+=L"&album_name="+urlEncode(album);if(s.duration>0)path+=L"&duration="+std::to_wstring((int)std::round(s.duration));auto data=httpGet(L"lrclib.net",path);if(data.empty())data=httpGet(L"lrclib.net",L"/api/search?track_name="+urlEncode(title)+L"&artist_name="+urlEncode(artist));using namespace winrt::Windows::Data::Json;JsonObject o{nullptr};if(!data.empty()&&data.front()==L'['){auto a=JsonArray::Parse(data);for(uint32_t i=0;i<a.Size();++i){auto cand=a.GetObjectAt(i);if(di::lower(std::wstring(cand.GetNamedString(L"trackName",L"")))==di::lower(title)&&di::lower(std::wstring(cand.GetNamedString(L"artistName",L"")))==di::lower(artist)){o=cand;break;}}}else if(!data.empty())o=JsonObject::Parse(data);if(o){auto read=[&](const wchar_t* key){if(!o.HasKey(key))return std::wstring{};auto v=o.GetNamedValue(key);return v&&v.ValueType()==JsonValueType::String?std::wstring(v.GetString()):std::wstring{};};s.timed=std::make_shared<const std::vector<di::Line>>(di::parseLrc(read(L"syncedLyrics")));s.plain=read(L"plainLyrics");}s.status=!s.lines().empty()?L"Synced lyrics · LRCLIB":!s.plain.empty()?L"Plain lyrics · LRCLIB":L"No matching lyrics — retry or load .lrc";}catch(...){s.status=L"Lyrics request failed — retry";}}}{std::lock_guard g(lock);if(filtered==onlyMusic.load())state=s;}}catch(...){std::lock_guard g(lock);state.status=L"Windows media session unavailable";}{std::unique_lock waitLock(lock);wake.wait_for(waitLock,500ms,[&]{return stop.stop_requested()||!commands.empty()||refreshSource.load();});refreshSource=false;}}winrt::uninit_apartment();}catch(...){std::lock_guard g(lock);state.status=L"Could not initialize Windows media service";}}

 public:
 void filterMusic(bool enabled){
  std::lock_guard g(lock);
  if(onlyMusic.exchange(enabled)==enabled)return;
  state={};commands.clear();notice.clear();refreshSource=true;wake.notify_one();
 }
 std::wstring controlNotice(){return takeNotice();}
 Media():worker([this](std::stop_token s){run(s);}){}~Media(){worker.request_stop();wake.notify_one();if(worker.joinable())worker.join();for(auto& p:artFiles){std::error_code ec;std::filesystem::remove(p,ec);}}MediaState get(){std::lock_guard g(lock);return state;}void command(int n,double v=0){std::lock_guard g(lock);if(commands.size()<16){
  if(!commands.empty()&&commandSource!=state.source)commands.clear();
  commandSource=state.source;commands.emplace_back(n,v);wake.notify_one();
 }}void lyrics(bool b){lookup=b;if(b)retry=true;}void refresh(){retry=true;}
};
