#ifndef ALLYPAD_VIDEO_HOST_H
#define ALLYPAD_VIDEO_HOST_H
typedef struct { int count,focus;unsigned num[4],w[4],h[4];HMONITOR chosen; } VideoOutputs;
static BOOL CALLBACK addScreen(HMONITOR mon,HDC h,LPRECT rect,LPARAM ctx){
    (void)h;(void)rect;
    MONITORINFOEXW mi={0};mi.cbSize=sizeof(mi);
    VideoOutputs *v=(VideoOutputs*)ctx;
    if(v->count==4)return FALSE;
    if(!GetMonitorInfoW(mon,(MONITORINFO*)&mi))return TRUE;
    const wchar_t *prefix=wcsstr(mi.szDevice,L"DISPLAY");
    if(!prefix)return TRUE;
    unsigned id=(unsigned)wcstoul(prefix+7,NULL,10);
    if(!id)return TRUE;
    int pos=v->count++;
    while(pos && id<v->num[pos-1]){
        v->num[pos]=v->num[pos-1];v->w[pos]=v->w[pos-1];v->h[pos]=v->h[pos-1];pos--;
    }
    v->num[pos]=id;
    DEVMODEW mode={.dmSize=sizeof(mode)};
    if(currentMode(mi.szDevice,&mode)){
        v->w[pos]=mode.dmPelsWidth;v->h[pos]=mode.dmPelsHeight;
    }else{
        v->w[pos]=mi.rcMonitor.right-mi.rcMonitor.left;v->h[pos]=mi.rcMonitor.bottom-mi.rcMonitor.top;
    }
    if(mon==v->chosen)v->focus=(int)id;
    return TRUE;
}
static VideoOutputs activeScreens(void){
    static HMONITOR lastGood;
    DWORD owner=0;HWND w=GetForegroundWindow();
    if(w && GetWindowThreadProcessId(w,&owner) && owner!=GetCurrentProcessId())
        lastGood=MonitorFromWindow(w,MONITOR_DEFAULTTOPRIMARY);
    VideoOutputs v={.chosen=lastGood?lastGood:MonitorFromPoint((POINT){0,0},MONITOR_DEFAULTTOPRIMARY)};
    EnumDisplayMonitors(NULL,NULL,addScreen,(LPARAM)&v);
    int ix=0;for(int i=0;i<v.count;i++)if(v.num[i]==(unsigned)v.focus)ix=i;
    v.focus=ix;
    return v;
}
static void tellScreens(VideoOutputs v){
    EnterCriticalSection(&guard);
    videoOut.count=(BYTE)v.count;videoOut.active=v.count?(BYTE)(v.focus+1):0;
    for(int i=0;i<v.count;i++){
        videoOut.displays[i].width=(uint16_t)v.w[i];videoOut.displays[i].height=(uint16_t)v.h[i];
    }
    LeaveCriticalSection(&guard);
}
static void previewScreens(void){
    VideoOutputs v=activeScreens();
    VideoWire next={.flags=MONITOR_INFO,.count=(BYTE)v.count,
        .active=v.count?(BYTE)(v.focus+1):0,.pad=PREVIEW_READY};
    for(int i=0;i<v.count;i++){
        next.displays[i].width=(uint16_t)v.w[i];next.displays[i].height=(uint16_t)v.h[i];
        ColorState c=readPanelColor(v.num[i]);
        next.pad|=(uint16_t)(previewFlags(c.known,c.capable,c.hdr)<<(i*3));
    }
    EnterCriticalSection(&guard);
    if(!videoOut.request)videoOut=next;
    LeaveCriticalSection(&guard);
}
static uint64_t fileStamp(const wchar_t *file){
    WIN32_FILE_ATTRIBUTE_DATA a={0};
    if(!GetFileAttributesExW(file,GetFileExInfoStandard,&a))return 0;
    return (((uint64_t)a.ftLastWriteTime.dwHighDateTime<<32)|a.ftLastWriteTime.dwLowDateTime);
}
static bool pairingConfirmed(const wchar_t *file){
    char *data=readTextPart(file,1048576);
    bool ok=data && strstr(data,"\"named_devices\"") && strstr(data,"BEGIN CERTIFICATE") && strstr(data,"END CERTIFICATE");
    free(data);return ok;
}
static bool hostConfig(const wchar_t *path,VideoJob *j,const char *id){
    char text[1664],profile[48];
    if(!WideCharToMultiByte(CP_UTF8,0,j->bond,-1,profile,sizeof(profile),NULL,NULL))return false;
    int n=sunOptions(text,sizeof(text),j->request.request,profile,id);
    return n>0 && n<(int)sizeof(text) && writeOwned(path,text,n);
}
static int sunServe(VideoJob *j,OwnedProcess *p){
    wchar_t cfg[MAX_PATH],conf[MAX_PATH],apps[MAX_PATH],log[MAX_PATH],creds[MAX_PATH],state[MAX_PATH],name[48];
    swprintf(name,48,L"%ls.json",j->bond);
    if(!appendPart(cfg,j->cwd,L"config") || !folderMake(cfg) ||
       !appendPart(conf,cfg,L"sunshine.conf") || !appendPart(log,cfg,L"relay.log") ||
       !appendPart(state,cfg,name) || !appendPart(apps,cfg,L"ally-apps.json") ||
       !appendPart(creds,cfg,L"guard.json"))return RE_WRITE;
    videoReport(VR_HOST,0,0);
    if(serverProbe(0x7f000001,j->request.request))return RE_PORT;
    if(!writeOwned(apps,desktopOnly,sizeof(desktopOnly)-1))return RE_WRITE;
    VideoOutputs output=activeScreens();
    if(!output.count || j->request.source>output.count)return RE_SCREEN;
    if(j->request.source)output.focus=j->request.source-1;
    tellScreens(output);
    unsigned screen=output.num[output.focus];
    char id[40]={0};bool select=output.count>1;
    if(select){
        char *prev=readTextPart(log,524288);
        if(prev){displayID(prev,screen,id);free(prev);}
    }
    if(!hostConfig(conf,j,id))return RE_WRITE;
    if(!ownFile(creds)){
        // This local-only instance does not expose a first-run admin portal.
        unsigned rnd[6];wchar_t line[152];
        if(BCryptGenRandom(NULL,(BYTE*)rnd,sizeof(rnd),BCRYPT_USE_SYSTEM_PREFERRED_RNG))return RE_SUN;
        swprintf(line,152,L"--creds AllyPad %08x%08x%08x%08x%08x%08x",rnd[0],rnd[1],rnd[2],rnd[3],rnd[4],rnd[5]);
        bool ok=shortCommand(j,SUN_INIT,line,13000);
        SecureZeroMemory(line,sizeof(line));SecureZeroMemory(rnd,sizeof(rnd));
        if(!ok || !ownFile(creds))return RE_SUN;
    }
    VideoWire desired=j->request;
    if(j->request.pad&COLOR_POLICY){
        // Wait until the Ally has finished loading and probed its output.
        uint64_t until=clockUs()+300000000ULL;
        while(!abortVideo() && clockUs()<until){
            desired=videoSnapshot(false);
            if(desired.request==j->request.request && desired.phase==VR_HOST)break;
            Sleep(90);
        }
        if(abortVideo() || clockUs()>=until)return RE_STOP;
        prepareHostPanel(screen,output.w[output.focus],output.h[output.focus],output.focus,desired);
    }
    for(int pass=0;pass<2;pass++){
        if(abortVideo())return RE_STOP;
        if(ownFile(log))DeleteFileW(log);
        if(!launchChild(j,p,SUN_RUN,L"-0"))return RE_SUN;
        uint64_t until=clockUs()+50000000;
        int status=0;
        while(!abortVideo() && childRunning(p) && clockUs()<until){
            panelPulse();Sleep(150);status=serverProbe(0x7f000001,j->request.request);
            if(status)break;
        }
        if(status<0)return RE_PORT;
        if(!status)return RE_SUN;
        if(!select)break;
        char fresh[40]={0};
        for(int i=0;i<20 && !abortVideo() && !*fresh;i++){
            char *txt=readTextPart(log,524288);
            if(txt){displayID(txt,screen,fresh);free(txt);}
            if(!*fresh)Sleep(80);
        }
        if(!*fresh)return RE_SCREEN;
        if(!strcmp(id,fresh))break;
        if(pass)return RE_SCREEN;
        childClose(p);strcpy(id,fresh);
        if(!hostConfig(conf,j,id))return RE_WRITE;
    }
    if((desired.pad&REQUEST_HDR) && !serverHas10 && !abortVideo()){
        // No second mode switch just to negotiate SDR. Respect independent
        // physical HDR settings and keep the already fitted game window.
        desired.pad&=~REQUEST_HDR;
        limitStreamColor();
    }
    uint64_t old=fileStamp(state),pinTime=0,nextProbe=0,start=clockUs();
    bool pairedNow=false,stream=false;
    uint64_t lastLog=0,lostAt=0,nextPanel=0;
    videoReport(VR_READY,100,0);
    while(!abortVideo()){
        panelPulse();
        if(!childRunning(p))return stream?RE_LOST:RE_SUN;
        uint64_t now=clockUs();
        VideoWire peer=videoSnapshot(false);
        if(!stream && now-start>300000000ULL)return RE_DISCONNECT;
        if(peer.request==j->request.request && peer.phase==VR_PAIR && !pinTime){
            // One fresh PIN for one authenticated request. Never send more
            // input on the pipe after the first pairing attempt.
            char code[12];DWORD used=0;
            snprintf(code,sizeof(code),"%04u\n",(unsigned)j->request.pin);
            bool wrote=WriteFile(p->input,code,5,&used,NULL) && used==5;
            SecureZeroMemory(code,sizeof(code));
            if(!wrote)return RE_PAIR;
            pinTime=now;videoReport(VR_PIN,0,0);
        }
        if(pinTime && !pairedNow && fileStamp(state)!=old && pairingConfirmed(state)){
            pairedNow=true;videoReport(VR_PAIRED,100,0);
        }
        if(!stream && peer.request==j->request.request && peer.phase==VR_CONNECT && now>=nextProbe){
            if(serverProbe(0x7f000001,j->request.request)==2){
                stream=true;videoReport(VR_PLAY,100,0);
            }
            nextProbe=now+350000;
        }
        if(stream && now>=nextPanel){
            refreshHostPanel(screen,output.focus,desired);
            nextPanel=now+1000000;
        }
        // A disconnected Qt session may leave a dialog instead of exiting.
        // Look only at our local log, on change, away from the input thread.
        if(stream && now>=nextProbe){
            uint64_t stamp=fileStamp(log);
            if(stamp && stamp!=lastLog){
                char *text=readLogBytes(log,65536,true);
                if(text){
                    if(!lostSessionLog(text))lostAt=0;
                    else if(!lostAt)lostAt=now;
                    lastLog=stamp;free(text);
                }
            }
            if(lostAt && now-lostAt>=1800000)return RE_LOST;
            nextProbe=now+600000;
        }
        Sleep(stream?100:60);
    }
    return RE_STOP;
}
#endif
