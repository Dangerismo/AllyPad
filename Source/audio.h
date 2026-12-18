// The audio worker obtains the current default device repeatedly, since a
// connected TV can become the audio endpoint after the app has started.
#include <initguid.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
static volatile LONG currentVolume=255,soundMute,stepVolume,toggleMute;
static void requestSound(Diff d){
    if(d.actions[LOUDER] || d.actions[QUIETER])
        InterlockedExchangeAdd(&stepVolume,(LONG)d.actions[LOUDER]-(LONG)d.actions[QUIETER]);
    if(d.actions[MUTE]&1)InterlockedIncrement(&toggleMute);
}
static DWORD WINAPI soundLoop(void *unused) {
    (void)unused;
    HRESULT com=CoInitializeEx(NULL,COINIT_MULTITHREADED);
    IMMDeviceEnumerator *list=NULL;
    if(SUCCEEDED(com)) CoCreateInstance(&CLSID_MMDeviceEnumerator,NULL,CLSCTX_INPROC_SERVER,&IID_IMMDeviceEnumerator,(void**)&list);
    uint64_t next=0;
    while(WaitForSingleObject(quit,24)==WAIT_TIMEOUT){
        LONG steps=InterlockedExchange(&stepVolume,0);
        bool flip=(InterlockedExchange(&toggleMute,0)&1)!=0;
        uint64_t now=clockUs();
        if(!flip && !steps && now<next)continue;
        next=now+360000;
        IMMDevice *dev=NULL;IAudioEndpointVolume *volume=NULL;
        if(list && SUCCEEDED(IMMDeviceEnumerator_GetDefaultAudioEndpoint(list,eRender,eMultimedia,&dev))){
            IMMDevice_Activate(dev,&IID_IAudioEndpointVolume,CLSCTX_ALL,NULL,(void**)&volume);
            IMMDevice_Release(dev);
        }
        float level=0;BOOL mute=FALSE;bool volumeDone=!steps,flipDone=!flip;
        if(volume && SUCCEEDED(IAudioEndpointVolume_GetMasterVolumeLevelScalar(volume,&level))
                  && SUCCEEDED(IAudioEndpointVolume_GetMute(volume,&mute))){
            if(steps){
                float want=level+0.02f*steps;
                if(want<0)want=0;
                if(want>1)want=1;
                volumeDone=SUCCEEDED(IAudioEndpointVolume_SetMasterVolumeLevelScalar(volume,want,NULL));
                if(mute && !flip && volumeDone)IAudioEndpointVolume_SetMute(volume,FALSE,NULL);
            }
            if(flip)flipDone=SUCCEEDED(IAudioEndpointVolume_SetMute(volume,!mute,NULL));
            IAudioEndpointVolume_GetMasterVolumeLevelScalar(volume,&level);
            IAudioEndpointVolume_GetMute(volume,&mute);
            InterlockedExchange(&currentVolume,(LONG)(100*level+0.5f));
            InterlockedExchange(&soundMute,mute);
        } else InterlockedExchange(&currentVolume,255);
        if(volume)IAudioEndpointVolume_Release(volume);
        if(!volumeDone)for(int i=0;i<min(10,labs(steps));i++)media(steps>0?VK_VOLUME_UP:VK_VOLUME_DOWN);
        if(!flipDone)media(VK_VOLUME_MUTE);
    }
    if(list)IMMDeviceEnumerator_Release(list);
    if(SUCCEEDED(com))CoUninitialize();
    return 0;
}
