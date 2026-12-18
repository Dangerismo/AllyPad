#include "video_base.h"
#include "video_process.h"
#include "video_display.h"
#include "video_host.h"
#include "video_client.h"
static bool videoActive,videoClosing,reopenStream;
static VideoWire stageLocal;
static bool videoAccessible;
static wchar_t videoPreference[64];
static uint64_t videoHoldUntil;
static Recovery recovery;
static int clientRefresh(void){
    DEVMODEW mode={.dmSize=sizeof(mode)};
    return EnumDisplaySettingsW(NULL,ENUM_CURRENT_SETTINGS,&mode)?(int)mode.dmDisplayFrequency:60;
}
static void videoPreferences(void){
    preset=(int)min(2,preference(L"VideoQuality",1));
    selectedScreen=(int)min(4,preference(profile?L"Screen2":L"Screen1",0));
    hidePanel=!!preference(L"ExternalOnly",0);
    hdrChoice=hostChoice=COLOR_AUTO;sessionSource=0;
    matchPanel=!!preference(L"FollowAlly",1);
    viewerStats=!!preference(L"StreamStats",0);
    mirrorSound=!!preference(L"SoundTV",0);
}
static void identifyVideo(void){
    BYTE hash[32];
    videoAccessible=false;videoAllowed=false;videoQuick=false;
    if(!paired() || BCryptHash(BCRYPT_SHA256_ALG_HANDLE,NULL,0,pair.secret,32,hash,32))return;
    wchar_t bond[32]=L"remote-";
    for(unsigned i=0;i<10;i++)swprintf(bond+7+i*2,3,L"%02X",hash[i]);
    SecureZeroMemory(hash,sizeof(hash));
    swprintf(videoPreference,COUNT(videoPreference),L"%ls-%ls",HOST?L"Allow":L"Quick",bond);
    wcscpy(transfer.bond,bond);
    videoAccessible=true;
    if(HOST)videoAllowed=!!preference(videoPreference,0);
    else videoQuick=!!preference(videoPreference,0);
}
static void clearOffer(void){
    EnterCriticalSection(&guard);videoOut=(VideoWire){0};LeaveCriticalSection(&guard);
}
static void resetVideoLink(void){
    originalOnce=false;reopenStream=false;clearOffer();recovery=(Recovery){0};previousRequest=0;videoHoldUntil=0;videoLocalError=0;videoStop=0;videoPrompt=0;
    videoAccessible=videoAllowed=videoQuick=videoActive=videoClosing=false;
}
static void videoShutdown(void){
    InterlockedExchange(&videoStop,1);
    if(videoTask){WaitForSingleObject(videoTask,9900);CloseHandle(videoTask);videoTask=NULL;}
}
static void cancelStream(void){
    if(videoTask){InterlockedExchange(&videoStop,1);videoClosing=true;}
}
static void beginWorker(VideoWire req){
    if(videoTask || !videoAccessible)return;
    videoStop=0;videoLocalError=0;videoClosing=false;videoActive=true;
    transfer.host=HOST;transfer.request=req;
    transfer.ip=config.bluetooth?pair.ip:config.ip;
    transfer.color=hdrChoice;transfer.hostColor=hostChoice;transfer.sdr=hdrChoice==COLOR_SDR || hostChoice==COLOR_SDR;
    transfer.quality=preset;transfer.hz=clientRefresh();
    transfer.w=GetSystemMetrics(SM_CXSCREEN);transfer.h=GetSystemMetrics(SM_CYSCREEN);
    DEVMODEW mode={.dmSize=sizeof(mode)};
    if(!HOST && EnumDisplaySettingsW(NULL,ENUM_CURRENT_SETTINGS,&mode)){
        transfer.w=mode.dmPelsWidth;transfer.h=mode.dmPelsHeight;
    }
    if(!HOST){
        VideoWire peer=videoSnapshot(false);
        unsigned info=previewColor(peer,previewIndex(peer,req.source));
        if(hostChoice==COLOR_AUTO && (info&PREVIEW_KNOWN) && !(info&PREVIEW_HDR))transfer.sdr=true;
        req.pad=COLOR_POLICY;
        req.flags|=(hidePanel?HIDE_PANEL:0)|(matchPanel && !originalOnce?MATCH_PANEL:0)|(viewerStats?VIEWER_STATS:0);
        // In the request direction the first size is the Ally display mode.
        // On return each size describes an output on the laptop.
        req.displays[0].width=(uint16_t)transfer.w;
        req.displays[0].height=(uint16_t)transfer.h;
        transfer.request=req;
    }
    transfer.target=scaleVideo(transfer.w,transfer.h,preset,transfer.hz);
    EnterCriticalSection(&guard);
    videoOut=req;videoOut.phase=VR_VERIFY;videoOut.progress=0;videoOut.error=0;
    if(HOST)videoOut.pin=0;
    LeaveCriticalSection(&guard);
    videoTask=CreateThread(NULL,0,videoLoop,&transfer,0,NULL);
    if(!videoTask){
        videoActive=false;videoLocalError=RE_WRITE;
        if(HOST)videoReport(VR_FAIL,0,RE_WRITE);else clearOffer();
        SecureZeroMemory(&transfer.request,sizeof(transfer.request));
    }
}
static void launchVideo(void){
    if(HOST || videoTask || !videoAccessible)return;
    if(!local4(config.bluetooth?pair.ip:config.ip)){videoLocalError=RE_LAN;return;}
    uint32_t rnd[2];
    if(BCryptGenRandom(NULL,(BYTE*)rnd,sizeof(rnd),BCRYPT_USE_SYSTEM_PREFERRED_RNG)){
        videoLocalError=RE_PAIR;return;
    }
    VideoWire request={.protocol=STREAM_PROTOCOL,.request=rnd[0]?rnd[0]:1,.phase=VR_VERIFY,
        .source=(BYTE)sessionSource,.pin=(uint16_t)(1000+rnd[1]%9000),.flags=mirrorSound?TV_SOUND:0};
    beginWorker(request);SecureZeroMemory(rnd,sizeof(rnd));
}
static int videoDisplayW=1920,videoDisplayH=1080,videoDisplayHz=60;
