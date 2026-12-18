#ifndef ALLYPAD_VIDEO_CLIENT_H
#define ALLYPAD_VIDEO_CLIENT_H
static int waitHost(VideoJob *j,int want,uint64_t timeout){
    uint64_t end=clockUs()+timeout;
    while(!abortVideo() && clockUs()<end){
        panelPulse();VideoWire rx=videoSnapshot(false);
        if(rx.request==j->request.request){
            if(rx.phase==VR_FAIL)return rx.error?rx.error:RE_SUN;
            if(rx.phase==want || (want==VR_PIN && rx.phase==VR_PAIRED))return 0;
            if(rx.phase>=VR_STOP)return RE_STOP;
        }
        Sleep(70);
    }
    return abortVideo()?RE_STOP:want==VR_READY?RE_LAN:RE_PAIR;
}
static int moonRun(VideoJob *j,OwnedProcess *p){
    if(!local4(j->ip))return RE_LAN;
    prepareViewerColor(j);
    videoReport(VR_HOST,100,0);
    int err=waitHost(j,VR_READY,300000000ULL);if(err)return err;
    videoReport(VR_CHECK,0,0);
    int status=0;
    for(int i=0;i<14 && !abortVideo();i++){
        status=serverProbe(j->ip,j->request.request);
        if(status>0)break;
        Sleep(280);
    }
    if(status<=0)return RE_LAN;
    wchar_t addr[48],cmd[768],list[96];addressText(addr,j->ip,true);
    swprintf(list,96,L"list %ls",addr);
    if(!shortCommand(j,MOON_LIST,list,14000)){
        if(abortVideo())return RE_STOP;
        videoReport(VR_PAIR,0,0);
        err=waitHost(j,VR_PIN,6000000);if(err)return err;
        swprintf(cmd,768,L"pair %ls --pin %04u",addr,(unsigned)j->request.pin);
        if(!launchChild(j,p,MOON_PAIR,cmd))return RE_MOON;
        SecureZeroMemory(cmd,sizeof(cmd));
        err=waitHost(j,VR_PAIRED,26000000);
        if(err)return err;
        // Pair emits completion before Moonlight's settings thread flushes.
        // Leave time for the signed handshake, then request normal Qt shutdown.
        for(int i=0;i<19 && childRunning(p) && !abortVideo();i++)Sleep(75);
        childClose(p);
        if(abortVideo())return RE_STOP;
        videoReport(VR_CHECK,0,0);
        if(!shortCommand(j,MOON_LIST,list,14500))return RE_PAIR;
    }
    bool hdr=(j->request.pad&REQUEST_HDR) && (videoSnapshot(false).pad&HOST_HDR) && serverHas10;
    if(!streamLine(cmd,COUNT(cmd),j->ip,j->target,(j->request.flags&TV_SOUND)!=0,j->quality,hdr))return RE_MOON;
    if(j->request.flags&VIEWER_STATS)wcscat(cmd,L" --performance-overlay");
    videoReport(VR_CONNECT,0,0);
    if(!launchChild(j,p,MOON_PLAY,cmd))return RE_MOON;
    InterlockedExchange(&videoPID,(LONG)p->pid);
    uint64_t start=clockUs(),hung=0,nextCheck=0;
    bool started=false;
    while(!abortVideo()){
        if(!childRunning(p)){
            DWORD code=0;
            if(!GetExitCodeProcess(p->process,&code) || code)return RE_LOST;
            return started?RE_OK:RE_MOON;
        }
        uint64_t now=clockUs();
        if(now>=nextCheck){
            HWND h=GetForegroundWindow();DWORD pid=0;
            if(h && GetWindowThreadProcessId(h,&pid) && pid==p->pid && IsHungAppWindow(h)){
                if(!hung)hung=now;
                if(now-hung>=6000000)return RE_LOST;
            }else hung=0;
            nextCheck=now+700000;
        }
        panelPulse();VideoWire rx=videoSnapshot(false);
        if(rx.request==j->request.request && rx.phase==VR_FAIL)return rx.error?rx.error:RE_SUN;
        if(rx.request==j->request.request && rx.phase==VR_PLAY && !started){
            started=true;videoReport(VR_PLAY,100,0);
        }
        if(!started && clockUs()-start>36000000)return RE_MOON;
        Sleep(55);
    }
    return RE_STOP;
}
static DWORD WINAPI videoLoop(void *job){
    VideoJob *j=job;OwnedProcess p={0};
    int error=videoFiles(j);
    if(!error && !abortVideo())error=j->host?sunServe(j,&p):moonRun(j,&p);
    if(abortVideo())error=RE_STOP;
    // On a normal return, let the viewer disconnect first, so that Sunshine
    // can restore audio. Do not let a late server STOP mask a viewer crash.
    if(!j->host)childClose(&p);
    InterlockedExchange(&videoPID,0);
    if(error && error!=RE_STOP)videoReport(VR_FAIL,0,error);
    else videoReport(VR_STOP,0,0);
    if(j->host){
        childClose(&p);
    }
    if(!endPanel())error=RE_RESTORE;
    return error==RE_STOP?0:(DWORD)error;
}
#endif
