#pragma once
#include <audiopolicy.h>
#include <appmodel.h>
#include <wrl/implements.h>
#include "music_source.hpp"
#if __has_include(<audioclientactivationparams.h>)
#include <audioclientactivationparams.h>
#endif
#pragma comment(lib,"Mmdevapi.lib")

namespace player_audio {
inline bool matches(DWORD pid,const std::wstring& source){
 auto image=processImage(pid);
 if(image.empty()||di::browserSource(image))return false;
 if(di::playerImage(source,image))return true;
 HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
 if(!process)return false;
 wchar_t app[512]{};UINT32 size=static_cast<UINT32>(std::size(app));
 const auto result=GetApplicationUserModelId(process,&size,app);
 CloseHandle(process);
 return result==ERROR_SUCCESS&&!source.empty()&&di::lower(app)==di::lower(source);
}
// Resolve the player from active render sessions, including background players.
// A missing or ambiguous match must never fall back to the system mix.
inline DWORD find(IMMDevice* device,const std::wstring& source){
 ComPtr<IAudioSessionManager2> manager;
 ComPtr<IAudioSessionEnumerator> sessions;
 if(FAILED(device->Activate(__uuidof(IAudioSessionManager2),CLSCTX_ALL,nullptr,
     reinterpret_cast<void**>(manager.GetAddressOf())))||FAILED(manager->GetSessionEnumerator(&sessions)))return 0;
 int count=0;DWORD result=0;
 if(FAILED(sessions->GetCount(&count)))return 0;
 for(int i=0;i<count;i++){
  ComPtr<IAudioSessionControl> control;ComPtr<IAudioSessionControl2> detail;
  AudioSessionState state{};DWORD pid=0;
  if(FAILED(sessions->GetSession(i,&control))||FAILED(control->GetState(&state))||
     state!=AudioSessionStateActive||FAILED(control.As(&detail))||
     detail->GetProcessId(&pid)!=S_OK||!pid||!matches(pid,source))continue;
  if(result&&result!=pid)return 0;
  result=pid;
 }
 return result;
}
#ifdef VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK
class Completion:public Microsoft::WRL::RuntimeClass<
 Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
 IActivateAudioInterfaceCompletionHandler,Microsoft::WRL::FtmBase>{
public:
 HANDLE ready=CreateEventW(nullptr,TRUE,FALSE,nullptr);
 ComPtr<IAudioClient> client;
 ~Completion(){if(ready)CloseHandle(ready);}
 HRESULT STDMETHODCALLTYPE ActivateCompleted(IActivateAudioInterfaceAsyncOperation* operation)override{
  HRESULT result=E_FAIL;ComPtr<IUnknown> active;
  if(SUCCEEDED(operation->GetActivateResult(&result,&active))&&SUCCEEDED(result)&&active)active.As(&client);
  SetEvent(ready);return S_OK;
 }
};
#endif
inline bool activate(DWORD pid,ComPtr<IAudioClient>& client){
#ifdef VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK
 auto done=Microsoft::WRL::Make<Completion>();
 if(!pid||!done||!done->ready)return false;
 AUDIOCLIENT_ACTIVATION_PARAMS params{};
 params.ActivationType=AUDIOCLIENT_ACTIVATION_TYPE_PROCESS_LOOPBACK;
 params.ProcessLoopbackParams.TargetProcessId=pid;
 params.ProcessLoopbackParams.ProcessLoopbackMode=PROCESS_LOOPBACK_MODE_INCLUDE_TARGET_PROCESS_TREE;
 PROPVARIANT options{};options.vt=VT_BLOB;
 options.blob.cbSize=sizeof(params);options.blob.pBlobData=reinterpret_cast<BYTE*>(&params);
 ComPtr<IActivateAudioInterfaceAsyncOperation> op;
 if(FAILED(ActivateAudioInterfaceAsync(VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK,__uuidof(IAudioClient),
    &options,done.Get(),&op))||WaitForSingleObject(done->ready,1200)!=WAIT_OBJECT_0||!done->client)return false;
 client=done->client;
 WAVEFORMATEX format{WAVE_FORMAT_PCM,2,44100,176400,4,16,0};
 return SUCCEEDED(client->Initialize(AUDCLNT_SHAREMODE_SHARED,AUDCLNT_STREAMFLAGS_LOOPBACK|
    AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM,1000000,0,&format,nullptr));
#else
 return false;
#endif
}
}
