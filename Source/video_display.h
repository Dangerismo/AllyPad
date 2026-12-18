#ifndef ALLYPAD_VIDEO_DISPLAY_H
#define ALLYPAD_VIDEO_DISPLAY_H
#include "screen_mode.h"
#include "display_color.h"
#include "display_paths.h"
#include "display_mode.h"
#include "display_game.h"
// The same binary can run as an independent, short-lived display guard. The
// private mapping is the only inherited handle. Never persist monitor settings.
typedef struct {
    DWORD magic,owner,index,width,height;
    int color,solo,match;volatile LONG hidden,started,safeMode;
    volatile LONG state,release,pulse;
} PanelLease;
static struct {HANDLE process;PanelLease *shared;} panelLease;
enum { LEASE_MAGIC=0x41534436 };
enum { LEASE_WAIT, LEASE_OK, LEASE_KEEP, LEASE_RESTORED, LEASE_RESIDUAL };
static bool findTiming(const wchar_t *device,const DEVMODEW *base,unsigned width,unsigned height,DEVMODEW *best){
    int score=3000;
    for(DWORD i=0;i<8192;i++){
        DEVMODEW m={.dmSize=sizeof(m)};
        if(!EnumDisplaySettingsW(device,i,&m))break;
        if(m.dmPelsWidth!=width || m.dmPelsHeight!=height || m.dmBitsPerPel!=base->dmBitsPerPel ||
           m.dmDisplayOrientation!=base->dmDisplayOrientation || (m.dmDisplayFlags&DM_INTERLACED))continue;
        int rank=modeRank(m.dmDisplayFrequency,base->dmDisplayFrequency);
        if(rank>=score)continue;
        m.dmPosition=base->dmPosition;
        m.dmFields=DM_BITSPERPEL|DM_PELSWIDTH|DM_PELSHEIGHT|DM_DISPLAYFREQUENCY|(base->dmFields&DM_POSITION);
        if(ChangeDisplaySettingsExW(device,&m,NULL,CDS_TEST,NULL)!=DISP_CHANGE_SUCCESSFUL)continue;
        *best=m;score=rank;if(!score)break;
    }
    return score!=3000;
}
static bool leaseAlive(PanelLease *s,HANDLE parent){
    return !s->release && WaitForSingleObject(parent,0)==WAIT_TIMEOUT &&
        (DWORD)(GetTickCount()-(DWORD)s->pulse)<30000u;
}
static bool atSize(const DEVMODEW *m,unsigned w,unsigned h){
    return m->dmPelsWidth==w && m->dmPelsHeight==h;
}
static bool waitSize(const wchar_t *device,unsigned w,unsigned h){
    for(int i=0;i<6;i++){
        Sleep(85);
        DEVMODEW now;
        if(currentMode(device,&now) && atSize(&now,w,h))return true;
    }
    return false;
}
static DWORD timingFields(const DEVMODEW *m){
    return DM_PELSWIDTH|DM_PELSHEIGHT|(m->dmFields&DM_POSITION)|
        (m->dmBitsPerPel?DM_BITSPERPEL:0)|(m->dmDisplayFrequency>1?DM_DISPLAYFREQUENCY:0);
}
static bool modeRequest(const wchar_t *device,DEVMODEW m,bool sizeOnly){
    m.dmFields=sizeOnly?(DM_PELSWIDTH|DM_PELSHEIGHT):timingFields(&m);
    return ChangeDisplaySettingsExW(device,&m,NULL,CDS_TEST,NULL)==DISP_CHANGE_SUCCESSFUL &&
           ChangeDisplaySettingsExW(device,&m,NULL,CDS_FULLSCREEN,NULL)==DISP_CHANGE_SUCCESSFUL;
}
typedef struct {
    DEVMODEW base,applied;
    OutputPaths oldLayout,newLayout;
    bool owns;
} ModeLease;
// A driver can accept a request without actually changing the desktop.
// Read back the source after every accepted change. Do not chase an unrelated
// user change or a new monitor which reused the same DISPLAY number.
static bool setPanelSize(PanelLease *s,HANDLE parent,const wchar_t *device,const wchar_t *id,ModeLease *m){
    for(int k=0;k<3;k++){
        DEVMODEW now,mode;
        if(!leaseAlive(s,parent) || !isSameMonitor(device,id) || !currentMode(device,&now))return false;
        if(atSize(&now,s->width,s->height))return true;
        if(!atSize(&now,m->base.dmPelsWidth,m->base.dmPelsHeight))return false;
        mode=now;mode.dmPelsWidth=s->width;mode.dmPelsHeight=s->height;
        if(!k && !findTiming(device,&now,s->width,s->height,&mode))continue;
        if(!leaseAlive(s,parent) || !isSameMonitor(device,id))return false;
        bool sent=k==2?desktopSwitch(device,id,s->width,s->height):modeRequest(device,mode,k==1);
        if(!sent)continue;
        m->owns=true;m->applied=mode;m->newLayout=(OutputPaths){0};
        bool reached=waitSize(device,s->width,s->height);
        if(currentMode(device,&now)){
            if(!atSize(&now,m->base.dmPelsWidth,m->base.dmPelsHeight)){
                m->applied=now;
                if(!queryPaths(&m->newLayout))m->newLayout.np=0;
                return atSize(&now,s->width,s->height);
            }
        }else if(reached)return true;
    }
    return false;
}
static bool restorePriorMode(const wchar_t *device,const wchar_t *id,ModeLease *m){
    DEVMODEW orig=m->base;
    for(int k=0;k<6;k++){
        DEVMODEW now;
        if(currentMode(device,&now) && isSameMonitor(device,id)){
            if(!shouldRestore(orig.dmPelsWidth,orig.dmPelsHeight,m->applied.dmPelsWidth,m->applied.dmPelsHeight,
                              now.dmPelsWidth,now.dmPelsHeight,true))return true;
            bool sent=false;
            OutputPaths d={0};
            if(!k && m->oldLayout.np && m->newLayout.np && queryPaths(&d) && sameLayout(&d,&m->newLayout))
                sent=setPaths(m->oldLayout.np,m->oldLayout.paths,m->oldLayout.nm,m->oldLayout.modes,false);
            if(!sent)sent=k==2 || k==4?desktopSwitch(device,id,orig.dmPelsWidth,orig.dmPelsHeight):
                modeRequest(device,orig,k>=3);
            if(sent && waitSize(device,orig.dmPelsWidth,orig.dmPelsHeight))return true;
        }
        Sleep(150);
    }
    return false;
}
static int runPanelLease(PanelLease *s,HANDLE parent){
    wchar_t device[48],id[128];DEVMODEW original;
    swprintf(device,COUNT(device),L"\\\\.\\DISPLAY%u",(unsigned)s->index);
    if(!leaseAlive(s,parent) || !currentMode(device,&original) || !displayIdentity(device,id))return LEASE_KEEP;
    GameFrame game=s->match?followGame(s->owner,&original,true):(GameFrame){0};
    ColorState before=colorState(device);
    OutputPaths saved={0};
    bool single=s->solo && externalAvailable(&saved,device) && leaseAlive(s,parent) && soloExternal(&saved);
    if(single){
        Sleep(400);
        if(!isSameMonitor(device,id))return restorePaths(&saved)?LEASE_KEEP:LEASE_RESIDUAL;
        InterlockedExchange(&s->hidden,1);
    }
    ModeLease mode={.base=original};
    if(single && !currentMode(device,&mode.base))return restorePaths(&saved)?LEASE_KEEP:LEASE_RESIDUAL;
    if(!queryPaths(&mode.oldLayout))mode.oldLayout.np=0;
    bool different=!atSize(&mode.base,s->width,s->height);
    bool matched=different && setPanelSize(s,parent,device,id,&mode);
    bool colorAttempt=false;
    if(s->color>=0 && before.known && leaseAlive(s,parent) && isSameMonitor(device,id)){
        ColorState active=colorState(device);
        if(active.known && active.hdr!=(s->color!=0) && active.capable){
            colorAttempt=true;changeColor(device,s->color!=0);
            Sleep(150);
            if(different && leaseAlive(s,parent))matched=setPanelSize(s,parent,device,id,&mode);
        }
    }
    if(game.window && (matched || game.oversized) && leaseAlive(s,parent) && isSameMonitor(device,id)){
        DEVMODEW after;
        if(currentMode(device,&after) && atSize(&after,s->width,s->height) && !fitGameFrame(&game,&after)){
            InterlockedExchange(&s->safeMode,1);
            if(mode.owns && restorePriorMode(device,id,&mode)){
                mode.owns=false;matched=false;
                if(currentMode(device,&after))fitGameFrame(&game,&after);
            }
        }
    }
    if(!single && !mode.owns && !colorAttempt && !s->safeMode)return LEASE_KEEP;
    // If a flexible driver substituted an unrelated size, undo it now.
    if(!matched && mode.owns && !atSize(&mode.applied,s->width,s->height)){
        if(restorePriorMode(device,id,&mode))mode.owns=false;
    }
    InterlockedExchange(&s->state,LEASE_OK);
    // Retry once only after two readings of the original mode during startup.
    // Once play has settled, the user's own changes always take priority.
    DWORD start=GetTickCount(),live=0,last=start;
    bool retried=false,playing=false,wasReset=false,checked=false;
    while(leaseAlive(s,parent)){
        Sleep(80);
        if(!matched || !mode.owns || s->safeMode || !leaseAlive(s,parent))continue;
        DWORD t=GetTickCount();
        if(s->started && !playing){live=t;playing=true;wasReset=false;}
        if((DWORD)(t-last)<550 || (DWORD)(t-(playing?live:start))>(playing?5500u:11000u))continue;
        last=t;
        DEVMODEW now;
        if(!isSameMonitor(device,id) || !currentMode(device,&now)){wasReset=false;continue;}
        if(atSize(&now,s->width,s->height)){
            wasReset=false;
            if(playing && !checked && (DWORD)(t-live)>900){
                checked=true;
                if(!fitGameFrame(&game,&now)){
                    InterlockedExchange(&s->safeMode,1);
                    if(restorePriorMode(device,id,&mode)){
                        mode.owns=false;
                        if(currentMode(device,&now))fitGameFrame(&game,&now);
                    }
                }
            }
            continue;
        }
        if(retried)continue;
        if(!atSize(&now,mode.base.dmPelsWidth,mode.base.dmPelsHeight)){retried=true;continue;}
        if(!wasReset){wasReset=true;continue;}
        retried=true;
        if(setPanelSize(s,parent,device,id,&mode) && game.window &&
           currentMode(device,&now) && atSize(&now,s->width,s->height) && !fitGameFrame(&game,&now)){
            InterlockedExchange(&s->safeMode,1);
            if(restorePriorMode(device,id,&mode)){
                mode.owns=false;
                if(currentMode(device,&now))fitGameFrame(&game,&now);
            }
        }
    }
    bool restored=true;
    DEVMODEW final;
    bool fitBack=mode.owns && s->match && isSameMonitor(device,id) &&
        currentMode(device,&final) && atSize(&final,s->width,s->height);
    // Also cover a game first launched while the stream was running.
    GameFrame runningGame=fitBack?followGame(s->owner,&final,false):(GameFrame){0};
    if(mode.owns)restored=restorePriorMode(device,id,&mode);
    if(single)restored=restorePaths(&saved) && restored;
    if(before.known && isSameMonitor(device,id)){
        ColorState currentColor=colorState(device);
        if(!currentColor.known || currentColor.hdr!=before.hdr){
            bool ok=changeColor(device,before.hdr);
            if(!ok){Sleep(400);ok=isSameMonitor(device,id) && changeColor(device,before.hdr);}
            restored&=ok;
        }
    }
    if(fitBack && isSameMonitor(device,id) && currentMode(device,&final) &&
       atSize(&final,original.dmPelsWidth,original.dmPelsHeight)){
        bool fit=fitGameFrame(&game,&final);
        if(runningGame.window!=game.window)fit=fitGameFrame(&runningGame,&final) && fit;
        restored=fit && restored;
    }
    return restored?LEASE_RESTORED:LEASE_RESIDUAL;
}
static int displayGuard(const char *arg){
    // Window geometry and display modes must both be in physical pixels.
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    char *end=NULL;
    HANDLE map=(HANDLE)(uintptr_t)strtoull(arg,&end,10);
    if(!map || !end || *end)return 1;
    PanelLease *s=MapViewOfFile(map,FILE_MAP_READ|FILE_MAP_WRITE,0,0,sizeof(*s));CloseHandle(map);
    if(!s)return 1;
    int result=LEASE_KEEP;
    if(s->magic==LEASE_MAGIC && s->index && s->index<=65535 && panelSize(s->width,s->height)){
        HANDLE parent=OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,s->owner);
        if(parent){
            wchar_t a[1024],b[1024];DWORD len=COUNT(a);
            DWORD n=GetModuleFileNameW(NULL,b,COUNT(b));
            if(n && n<COUNT(b) && QueryFullProcessImageNameW(parent,0,a,&len) && !_wcsicmp(a,b))
                result=runPanelLease(s,parent);
            CloseHandle(parent);
        }
    }
    InterlockedExchange(&s->state,result);
    UnmapViewOfFile(s);
    return result==LEASE_RESIDUAL?1:0;
}
static bool launchGuard(HANDLE map){
    wchar_t exe[1024],cmd[1120];
    DWORD n=GetModuleFileNameW(NULL,exe,COUNT(exe));if(!n || n>=COUNT(exe))return false;
    swprintf(cmd,COUNT(cmd),L"\"%ls\" --display-session %llu",exe,(unsigned long long)(uintptr_t)map);
    STARTUPINFOEXW si={0};si.StartupInfo.cb=sizeof(si);SIZE_T bytes=0;
    InitializeProcThreadAttributeList(NULL,1,0,&bytes);
    if(!bytes || !(si.lpAttributeList=malloc(bytes)))return false;
    PROCESS_INFORMATION pi={0};bool ok=false;
    if(InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&bytes)){
        ok=UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,&map,sizeof(map),NULL,NULL) &&
            CreateProcessW(exe,cmd,NULL,NULL,TRUE,EXTENDED_STARTUPINFO_PRESENT,NULL,NULL,&si.StartupInfo,&pi);
        DeleteProcThreadAttributeList(si.lpAttributeList);
    }
    free(si.lpAttributeList);
    if(ok){CloseHandle(pi.hThread);panelLease.process=pi.hProcess;}
    return ok;
}
static void panelPulse(void){
    if(panelLease.shared)InterlockedExchange(&panelLease.shared->pulse,(LONG)GetTickCount());
}
static bool endPanel(void){
    if(!panelLease.shared)return true;
    InterlockedExchange(&panelLease.shared->release,1);
    bool ok=true;
    if(panelLease.process){
        ok=WaitForSingleObject(panelLease.process,8800)==WAIT_OBJECT_0 &&
            (panelLease.shared->state==LEASE_RESTORED || panelLease.shared->state==LEASE_KEEP);
        CloseHandle(panelLease.process);panelLease.process=NULL;
    }
    UnmapViewOfFile(panelLease.shared);panelLease.shared=NULL;
    return ok;
}
static bool beginPanel(unsigned index,unsigned width,unsigned height,int color,bool solo,bool match){
    if(!panelSize(width,height) || panelLease.shared || abortVideo())return false;
    SECURITY_ATTRIBUTES sa={sizeof(sa),NULL,TRUE};
    HANDLE map=CreateFileMappingW(INVALID_HANDLE_VALUE,&sa,PAGE_READWRITE,0,sizeof(PanelLease),NULL);
    if(!map)return false;
    PanelLease *s=MapViewOfFile(map,FILE_MAP_ALL_ACCESS,0,0,sizeof(*s));
    if(!s){CloseHandle(map);return false;}
    *s=(PanelLease){.magic=LEASE_MAGIC,.owner=GetCurrentProcessId(),.index=index,
          .width=width,.height=height,.solo=solo,.match=match,.color=color,.state=LEASE_WAIT,.pulse=(LONG)GetTickCount()};
    panelLease.shared=s;
    bool started=launchGuard(map);CloseHandle(map);
    if(started){
        uint64_t deadline=clockUs()+10500000;
        while(!abortVideo() && clockUs()<deadline && WaitForSingleObject(panelLease.process,30)==WAIT_TIMEOUT){
            if(s->state==LEASE_OK)return true;
            if(s->state!=LEASE_WAIT)break;
        }
    }
    endPanel();return false;
}
static void prepareViewerColor(VideoJob *j){
    unsigned index=primaryIndex();
    ColorState c=readPanelColor(index);
    bool want=wantsHdr(j->color,c.capable,c.hdr);
    if(index && c.capable && want!=c.hdr && j->color!=COLOR_AUTO){
        beginPanel(index,j->w,j->h,want?1:0,false,false);
        c=readPanelColor(index);
    }
    j->request.pad=(uint16_t)colorRequest(j->color,j->hostColor,j->sdr,c.capable,c.hdr);
    EnterCriticalSection(&guard);videoOut.pad=j->request.pad;LeaveCriticalSection(&guard);
}
// No new network messages. Reuse the same display slots in our authenticated
// status frame. Display driver calls run on the video worker outside the lock.
static void publishHostSize(int slot,unsigned width,unsigned height,VideoWire peer){
    if(slot<0 || slot>=4)return;
    videoOut.displays[slot].width=(uint16_t)width;
    videoOut.displays[slot].height=(uint16_t)height;
    videoOut.flags&=~(SCREEN_FALLBACK|SCREEN_SAFE);
    if(panelLease.shared && panelLease.shared->safeMode)videoOut.flags|=SCREEN_SAFE;
    if((peer.flags&MATCH_PANEL) && (!width || !height || width!=peer.displays[0].width ||
       height!=peer.displays[0].height))videoOut.flags|=SCREEN_FALLBACK;
}
static void limitStreamColor(void){
    EnterCriticalSection(&guard);
    videoOut.pad&=~HOST_HDR;
    videoOut.pad|=HDR_UNAVAILABLE;
    if(videoOut.pad&HOST_HDR_ACTIVE)videoOut.pad|=SDR_LIMIT;
    LeaveCriticalSection(&guard);
}
static void refreshHostPanel(unsigned screen,int slot,VideoWire peer){
    if(panelLease.shared && !panelLease.shared->started)InterlockedExchange(&panelLease.shared->started,1);
    wchar_t device[48];swprintf(device,COUNT(device),L"\\\\.\\DISPLAY%u",screen);
    DEVMODEW mode;
    bool ok=currentMode(device,&mode);
    ColorState c=readPanelColor(screen);
    EnterCriticalSection(&guard);
    if(videoOut.request==peer.request){
        publishHostSize(slot,ok?mode.dmPelsWidth:0,ok?mode.dmPelsHeight:0,peer);
        if(c.known){
            // The negotiated format stays fixed for the duration of a stream.
            videoOut.pad&=~(HOST_HDR_ACTIVE|HOST_HDR_CAP|SDR_LIMIT);
            videoOut.pad|=(c.hdr?HOST_HDR_ACTIVE:0)|(c.capable?HOST_HDR_CAP:0);
            if(c.hdr && !(videoOut.pad&HOST_HDR))videoOut.pad|=SDR_LIMIT;
        }
    }
    LeaveCriticalSection(&guard);
}
static void prepareHostPanel(unsigned screen,unsigned beforeW,unsigned beforeH,int slot,VideoWire peer){
    bool match=!!(peer.flags&MATCH_PANEL);
    unsigned w=match?peer.displays[0].width:beforeW,h=match?peer.displays[0].height:beforeH;
    ColorState c=readPanelColor(screen);
    bool hdr=hostWantsHDR(peer.pad,c.hdr);
    wchar_t device[48];swprintf(device,COUNT(device),L"\\\\.\\DISPLAY%u",screen);
    OutputPaths paths={0};bool canHide=externalAvailable(&paths,device);
    bool hide=canHide && (peer.flags&HIDE_PANEL);
    if(hide || match || w!=beforeW || h!=beforeH || (c.known && c.capable && c.hdr!=hdr))
        beginPanel(screen,w,h,hdr?1:0,hide,match);
    bool hidden=panelLease.shared && panelLease.shared->hidden;
    DEVMODEW mode;
    unsigned actualW=0,actualH=0;
    if(currentMode(device,&mode)){actualW=mode.dmPelsWidth;actualH=mode.dmPelsHeight;}
    c=readPanelColor(screen);
    EnterCriticalSection(&guard);
    publishHostSize(slot,actualW,actualH,peer);
    videoOut.flags&=~SCREEN_TEMP;
    if(!(videoOut.flags&SCREEN_FALLBACK) && actualW && actualH &&
       (beforeW!=actualW || beforeH!=actualH))videoOut.flags|=SCREEN_TEMP;
    videoOut.pad=(uint16_t)colorReply(peer.pad,c.capable,c.hdr);
    if(canHide)videoOut.pad|=CAN_HIDE;
    if(hidden)videoOut.pad|=PANEL_HIDDEN;
    else if(peer.flags&HIDE_PANEL)videoOut.pad|=KEEP_PANEL;
    LeaveCriticalSection(&guard);
}
#endif
