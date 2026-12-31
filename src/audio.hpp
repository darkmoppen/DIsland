#pragma once
#include "win.hpp"
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <audioclient.h>
#include <mmreg.h>
#include <cstring>
#include <mutex>
#include <condition_variable>
#include "spectrum.hpp"
#include "player_audio.hpp"
struct AudioInfo{int volume=-1;bool muted=false;};
inline ComPtr<IAudioEndpointVolume> endpoint(EDataFlow flow=eRender){ComPtr<IMMDeviceEnumerator> e;ComPtr<IMMDevice> d;ComPtr<IAudioEndpointVolume> v;if(SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,IID_PPV_ARGS(&e)))&&SUCCEEDED(e->GetDefaultAudioEndpoint(flow,eMultimedia,&d)))d->Activate(__uuidof(IAudioEndpointVolume),CLSCTX_ALL,nullptr,reinterpret_cast<void**>(v.GetAddressOf()));return v;}
inline AudioInfo audioInfo(EDataFlow flow=eRender){auto a=endpoint(flow);AudioInfo o;if(a){float s;BOOL m;if(SUCCEEDED(a->GetMasterVolumeLevelScalar(&s)))o.volume=(int)std::round(s*100);if(SUCCEEDED(a->GetMute(&m)))o.muted=m!=FALSE;}return o;}
inline void audioAdjust(int delta){auto a=endpoint();if(!a)return;float s;if(SUCCEEDED(a->GetMasterVolumeLevelScalar(&s)))a->SetMasterVolumeLevelScalar(std::clamp(s+delta/100.f,0.f,1.f),nullptr);}
inline void audioMute(EDataFlow flow=eRender){auto a=endpoint(flow);if(!a)return;BOOL m;if(SUCCEEDED(a->GetMute(&m)))a->SetMute(!m,nullptr);}

 // Playback samples stay in memory. The capture client and FFT are worker-only.
 struct AudioSpectrum {
  private:
  std::atomic<bool> enabled{false};
  std::mutex mutex,waitMutex;
  std::wstring requestedPlayer;
  std::atomic<unsigned> generation{0};
  std::condition_variable_any changedState;
  di::SpectrumBands latest{};
  di::StringBands strings{};
  std::atomic<bool> wantStrings{false};

  std::jthread worker;
 public:
  AudioSpectrum():worker([this](std::stop_token stop){run(stop);}){}
  ~AudioSpectrum(){worker.request_stop();if(worker.joinable())worker.join();}
  void setEnabled(bool active,const std::wstring& player={}){
   if(!active&&!enabled)return;
   {
    std::scoped_lock lock(waitMutex,mutex);
    if(enabled==active&&player==requestedPlayer)return;
    requestedPlayer=player;enabled=active;++generation;latest={};strings={};
   }
   changedState.notify_all();
  }
  void enableStrings(bool on){wantStrings=on;}
  di::StringBands stringBands(){std::lock_guard lock(mutex);return strings;}
  di::SpectrumBands bands(){std::lock_guard lock(mutex);return latest;}

 private:
  struct Mixer{
   ComPtr<IAudioClient> client;ComPtr<IAudioCaptureClient> capture;
   ComPtr<IMMDeviceEnumerator> enumerator;
   std::wstring id,source;DWORD playerPid=0;
   unsigned rate=0,channels=0,bytes=0,stride=0;
   bool ieee=false,started=false;
   ~Mixer(){if(started)client->Stop();}
   static std::wstring deviceId(IMMDevice* device){
    PWSTR key=nullptr;if(FAILED(device->GetId(&key)))return {};
    std::wstring result(key);CoTaskMemFree(key);return result;
   }
   bool stillDefault(){
    ComPtr<IMMDevice> device;
    return SUCCEEDED(enumerator->GetDefaultAudioEndpoint(eRender,eMultimedia,&device))&&deviceId(device.Get())==id&&
     (!playerPid||player_audio::find(device.Get(),source)==playerPid);
   }
   bool open(const std::wstring& player){
    ComPtr<IMMDevice> device;
    if(FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,IID_PPV_ARGS(&enumerator)))||
       FAILED(enumerator->GetDefaultAudioEndpoint(eRender,eMultimedia,&device)))return false;
    id=deviceId(device.Get());if(id.empty())return false;
    if(!player.empty()){
     source=player;playerPid=player_audio::find(device.Get(),source);
     if(!playerPid||!player_audio::activate(playerPid,client)||FAILED(client->GetService(IID_PPV_ARGS(&capture))))return false;
     rate=44100;channels=2;bytes=2;stride=4;
     started=SUCCEEDED(client->Start());return started;
    }
    if(FAILED(device->Activate(__uuidof(IAudioClient),CLSCTX_ALL,nullptr,reinterpret_cast<void**>(client.GetAddressOf()))))return false;
    WAVEFORMATEX* mix=nullptr;if(FAILED(client->GetMixFormat(&mix)))return false;
    auto tag=static_cast<DWORD>(mix->wFormatTag);
    if(tag==WAVE_FORMAT_EXTENSIBLE&&mix->cbSize>=22)tag=reinterpret_cast<WAVEFORMATEXTENSIBLE*>(mix)->SubFormat.Data1;
    ieee=tag==WAVE_FORMAT_IEEE_FLOAT;rate=mix->nSamplesPerSec;channels=mix->nChannels;bytes=mix->wBitsPerSample/8;stride=mix->nBlockAlign;
    bool valid=rate>=1000&&channels&&stride>=channels*bytes&&
      ((ieee&&bytes==4)||(tag==WAVE_FORMAT_PCM&&(bytes==2||bytes==3||bytes==4)));
    HRESULT result=valid?client->Initialize(AUDCLNT_SHAREMODE_SHARED,AUDCLNT_STREAMFLAGS_LOOPBACK,1000000,0,mix,nullptr):E_FAIL;
    CoTaskMemFree(mix);
    if(FAILED(result)||FAILED(client->GetService(IID_PPV_ARGS(&capture))))return false;
    started=SUCCEEDED(client->Start());return started;
   }
   float read(const BYTE* p)const{
    if(ieee){float v=0;std::memcpy(&v,p,4);return std::isfinite(v)?std::clamp(v,-1.f,1.f):0.f;}
    if(bytes==2){int16_t v=0;std::memcpy(&v,p,2);return static_cast<float>(v)/32768.f;}
    if(bytes==3){int value=p[0]|p[1]<<8|p[2]<<16;if(value&0x800000)value-=0x1000000;return static_cast<float>(value)/8388608.f;}
    int32_t v=0;std::memcpy(&v,p,4);return static_cast<float>(v)/2147483648.f;
   }
   bool pump(di::StringFrame& ring,size_t& index,bool& changed,size_t& pending){
    for(;;){
     UINT32 packets=0,frames=0;BYTE* data=nullptr;DWORD flags=0;
     if(FAILED(capture->GetNextPacketSize(&packets)))return false;
     if(!packets)return true;
     if(FAILED(capture->GetBuffer(&data,&frames,&flags,nullptr,nullptr)))return false;
     if(flags&AUDCLNT_BUFFERFLAGS_DATA_DISCONTINUITY){ring.fill(0);index=0;pending=0;}
     bool silent=!data||(flags&AUDCLNT_BUFFERFLAGS_SILENT);
     for(UINT32 i=0;i<frames;++i){
      float mono=0;
      if(!silent){
       const BYTE* frame=data+static_cast<size_t>(i)*stride;
       for(unsigned channel=0;channel<channels;++channel)mono+=read(frame+channel*bytes);
       mono/=static_cast<float>(channels);
      }
      ++pending;ring[index]=mono;index=(index+1)%ring.size();
     }
     changed|=frames>0;
     capture->ReleaseBuffer(frames);
    }
   }
  };
  void publish(unsigned epoch,di::SpectrumBands values={}){std::lock_guard lock(mutex);if(epoch==generation)latest=values;}
  void waitUntilDisabled(std::stop_token stop,int milliseconds,unsigned epoch){
   std::unique_lock lock(waitMutex);
   changedState.wait_for(lock,stop,std::chrono::milliseconds(milliseconds),[this,epoch]{return !enabled||epoch!=generation;});
  }
  void run(std::stop_token stop){
   if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))return;
   while(!stop.stop_requested()){
    if(!enabled){std::unique_lock lock(waitMutex);changedState.wait(lock,stop,[this]{return enabled.load();});continue;}
    unsigned epoch;std::wstring player;
    {std::lock_guard lock(waitMutex);if(!enabled)continue;epoch=generation;player=requestedPlayer;}
    Mixer endpoint;
    if(!endpoint.open(player)){publish(epoch);waitUntilDisabled(stop,player.empty()?150:1200,epoch);continue;}
    di::StringFrame ring{},ordered{};di::SpectrumFrame recent{};di::StringBands attack{};size_t pending=0;size_t cursor=0;unsigned quiet=0;int deviceCheck=0;
    while(enabled&&epoch==generation&&!stop.stop_requested()){
     if(++deviceCheck==90){deviceCheck=0;if(!endpoint.stillDefault())break;}
     bool changed=false;if(!endpoint.pump(ring,cursor,changed,pending))break;
     if(changed){
      quiet=0;std::copy(ring.begin()+cursor,ring.end(),ordered.begin());
      std::copy(ring.begin(),ring.begin()+cursor,ordered.begin()+(ring.size()-cursor));
      std::copy_n(ordered.begin()+4096,4096,recent.begin());
      publish(epoch,di::analyzeSpectrum(recent,endpoint.rate));
      if(!wantStrings){pending=0;attack={};}
      else if(pending>=4096){
       pending%=4096;
       const auto next=di::analyzeSpectrum(ordered,endpoint.rate);
       const float rise=1-std::exp(-4096.f/(.1f*endpoint.rate));
       for(size_t i=0;i<attack.size();++i)
        attack[i]=next[i]<attack[i]?next[i]:std::lerp(attack[i],next[i],rise);
       std::lock_guard lock(mutex);if(epoch==generation)strings=attack;
      }
     }else if(++quiet==5){ring.fill(0);publish(epoch);attack={};std::lock_guard lock(mutex);if(epoch==generation)strings={};}
     waitUntilDisabled(stop,16,epoch);
    }
    publish(epoch);
    if(enabled)waitUntilDisabled(stop,150,epoch);
   }
   CoUninitialize();
  }
 };
