#ifndef ALLYPAD_VIDEO_LAYOUT_H
#define ALLYPAD_VIDEO_LAYOUT_H
static const wchar_t *failureText(int e){
    static const TextId errors[]={AP_StreamError,AP_StreamFailBlocked,AP_StreamFailDownload,AP_StreamFailDigest,AP_StreamFailWrite,
        AP_StreamFailSun,AP_StreamFailLAN,AP_StreamFailMoon,AP_StreamFailPair,AP_StreamFailScreen,AP_StreamFailLost,
        AP_StreamFailPort,AP_StreamFailLost,AP_StreamFailStop,AP_StreamFailBusy,AP_ScreenRestoreError};
    return tr(errors[(unsigned)e<COUNT(errors)?e:0]);
}
static const wchar_t *progressText(VideoWire v){
    static const TextId labels[]={AP_StreamWait,AP_StreamPermission,AP_StreamDownload,AP_StreamVerify,AP_StreamUnpack,AP_StreamHost,
        AP_StreamReady,AP_StreamPair,AP_StreamPair,AP_StreamPaired,AP_StreamCheck,AP_StreamConnect,AP_StreamActive,AP_StreamEnd,
        AP_StreamError,AP_StreamIdle};
    return tr(labels[v.phase<COUNT(labels)?v.phase:0]);
}
static void videoTile(int x,int y,int w,int h){
    unsigned color=down==VIDEO_TILE?ICE:JADE;
    box(x,y,w,h,13,down==VIDEO_TILE?RGB(28,48,75):RGB(24,61,59));
    int cx=x+w/2;
    box(cx-18,y+11,31,20,4,color);box(cx-16,y+13,27,16,2,INK);
    box(cx-10,y+33,14,2,1,color);
    box(cx+4,y+17,17,20,3,color);box(cx+6,y+19,13,14,1,INK);
    label(x+2,y+39,w-4,29,17,600,color,1,tr(AP_TakePicture));
    zone(x,y,w,h,VIDEO_TILE);
}
static void colorSwitch(int x,int id,bool host,bool known,bool capable,bool on){
    bool enabled=known && capable;
    unsigned color=enabled && down==id?EDGE:enabled?KEY:PLATE;
    box(x,341,408,68,13,color);
    label(x+17,341,200,68,22,650,enabled?WHITE:DIM,0,host?L"PC HDR":L"Ally HDR");
    if(!enabled){
        label(x+150,341,240,68,19,600,DIM,2,tr(known?AP_NoSourceHDR:AP_UnknownSourceHDR));
        return;
    }
    label(x+206,341,100,68,21,600,on?JADE:DIM,2,tr(on?AP_SwitchOn:AP_SwitchOff));
    box(x+323,356,68,38,19,on?JADE:EDGE);
    box(x+(on?356:328),361,29,28,14,on?INK:WHITE);
    zone(x,341,408,68,id);
}
static void displayCard(int x,const wchar_t *title,unsigned w,unsigned h,unsigned flags,bool absent){
    wchar_t text[88];
    box(x,78,539,78,14,PLATE);
    label(x+20,81,495,26,16,600,DIM,0,title);
    if(w && h)swprintf(text,88,L"%u × %u",w,h);
    else wcscpy(text,tr(absent?AP_PreviewAbsent:AP_PreviewWaiting));
    label(x+19,105,495,45,w && h?30:22,650,WHITE,0,text);
    if(!w || !h)return;
    const wchar_t *hdr=tr(flags&PREVIEW_HDR?AP_HdrActive:!(flags&PREVIEW_KNOWN)?AP_UnknownSourceHDR:
                      flags&PREVIEW_CAP?AP_HdrIdle:AP_NoSourceHDR);
    label(x+275,101,243,50,21,600,flags&PREVIEW_HDR?JADE:DIM,2,hdr);
}
static void setupChoice(int x,int id,const wchar_t *name,const wchar_t *value,bool selected){
    box(x,260,408,72,13,down==id?EDGE:selected?RGB(24,61,59):KEY);
    label(x+16,262,378,27,16,600,selected?JADE:DIM,0,name);
    label(x+16,286,376,40,22,650,WHITE,0,value);
    zone(x,260,408,72,id);
}
static void streamSetup(Status v){
    const VideoWire peer=v.video;
    bool available=!peer.request && peer.count && peer.count<=4;
    unsigned n=selectedScreen?(unsigned)selectedScreen:peer.active;
    if(!n && available)n=1;
    bool absent=available && n>peer.count;
    bool have=available && n && n<=peer.count;
    unsigned w=have?peer.displays[n-1].width:0,h=have?peer.displays[n-1].height:0;
    unsigned state=have?previewColor(peer,(int)n-1):0;
    wchar_t m[110];
    displayCard(18,tr(AP_PanelNow),videoDisplayW,videoDisplayH,
        previewFlags(panelHdrKnown,panelHdrCapable,panelHDR),false);
    if(n)swprintf(m,110,tr(AP_SourceNow),n);
    else wcscpy(m,tr(AP_ScreenSource));
    displayCard(567,m,w,h,state,absent);
    button(PAGE_BACK,1117,78,145,78,L"×",2);
    const wchar_t *reason=v.touchOnly?tr(AP_StreamGaming):peer.protocol!=STREAM_PROTOCOL?tr(AP_StreamUpdate):
               absent?tr(AP_PreviewAbsent):NULL;
    const TextId presets[]={AP_StreamQuiet,AP_StreamNormal,AP_StreamFast};
    int hz=videoDisplayHz;
    for(int i=0;i<3;i++){
        int x=18+418*i;
        bool on=preset==i;
        VideoPlan target=scaleVideo(videoDisplayW,videoDisplayH,i,hz);
        unsigned accent=on?JADE:DIM;
        box(x,165,408,86,15,down==VIDEO_LOW+i?EDGE:on?RGB(24,61,59):PLATE);
        swprintf(m,110,L"Stream  ·  %ls",tr(presets[i]));
        label(x+18,170,330,37,23,650,on?JADE:WHITE,0,m);
        box(x+359,179,23,23,12,accent);box(x+362,182,17,17,9,PLATE);
        if(on)box(x+366,186,9,9,5,JADE);
        swprintf(m,110,L"%d × %d   ·   %d FPS   ·   %d Mbit/s",target.width,target.height,target.fps,target.rate/1000);
        label(x+18,204,377,39,20,500,on?WHITE:DIM,0,m);
        zone(x,165,408,86,VIDEO_LOW+i);
    }
    if(selectedScreen && have)swprintf(m,110,tr(AP_StreamScreen),n,w,h);
    else if(selectedScreen)swprintf(m,110,L"Monitor %u   ·   —",n);
    else wcscpy(m,tr(AP_StreamAuto));
    setupChoice(18,VIDEO_SCREEN,tr(AP_ScreenSource),m,false);
    setupChoice(436,VIDEO_AUDIO,tr(AP_StreamAudio),mirrorSound?tr(AP_AudioBoth):tr(AP_AudioAlly),mirrorSound);
    if(matchPanel)swprintf(m,110,L"%ls  ·  %d × %d",tr(AP_ScreenAlly),videoDisplayW,videoDisplayH);
    else if(have)swprintf(m,110,L"%ls  ·  %u × %u",tr(AP_ScreenOrig),w,h);
    else wcscpy(m,tr(AP_ScreenOrig));
    setupChoice(854,VIDEO_FIT,tr(AP_ScreenSize),m,matchPanel);
    bool pcCap=!!(state&PREVIEW_CAP),pcActive=!!(state&PREVIEW_HDR);
    bool nextPC=pcCap && wantsHdr(hostChoice,pcCap,pcActive);
    bool nextAlly=panelHdrCapable && wantsHdr(hdrChoice,panelHdrCapable,panelHDR);
    colorSwitch(18,VIDEO_COLOR,false,panelHdrKnown,panelHdrCapable,nextAlly);
    colorSwitch(436,VIDEO_HOST_COLOR,true,!!(state&PREVIEW_KNOWN),pcCap,nextPC);
    box(854,341,408,68,13,PLATE);
    label(871,343,374,27,16,600,DIM,0,tr(AP_StreamTarget));
    bool uncertain=!(state&PREVIEW_KNOWN) || !panelHdrKnown;
    bool ten=nextAlly && nextPC;
    VideoPlan target=scaleVideo(videoDisplayW,videoDisplayH,preset,hz);
    swprintf(m,110,L"%d × %d  ·  %ls",target.width,target.height,uncertain?L"—":ten?L"HDR":L"SDR");
    label(871,367,372,38,23,650,ICE,0,m);
    compactButton(VIDEO_STATS,18,417,408,56,tr(viewerStats?AP_StreamStatsOn:AP_StreamStatsOff),viewerStats,20);
    compactButton(VIDEO_HIDE_PANEL,436,417,408,56,tr(hidePanel?AP_PanelOff:AP_PanelKeep),hidePanel,20);
    label(866,416,387,57,18,550,DIM,0,tr(AP_UntilStop));
    bool downsize=matchPanel && (w>(unsigned)videoDisplayW || h>(unsigned)videoDisplayH);
    const wchar_t *info=reason?reason:videoLocalError?failureText(videoLocalError):
        nextPC && !nextAlly?tr(AP_SdrWarning):!videoQuick?tr(AP_StreamFirst):
        !nextPC && nextAlly?tr(AP_SdrAlly):ten?tr(AP_HDRBoth):
        downsize?tr(AP_PreviewClipHelp):tr(matchPanel?AP_ScreenFit:AP_StreamScale);
    label(23,477,1235,41,19,600,reason || videoLocalError || (nextPC && !nextAlly)?WARN:DIM,0,info);
    button(PAGE_BACK,18,526,432,80,tr(AP_Back),0);
    button(reason?0:VIDEO_START,462,526,800,80,videoLocalError?tr(AP_StreamRetry):tr(AP_StreamOpen),reason?0:1);
}
static void requestScreen(void){
    nbox=0;box(0,0,1280,720,0,INK);
    label(44,40,1180,54,23,600,JADE,0,tr(AP_TakePicture));
    heading(tr(AP_StreamApproveTitle),tr(AP_StreamApproveDetail));
    box(44,249,1192,222,22,PLATE);
    label(75,263,1120,47,26,650,WHITE,0,peerName);
    label(75,314,1120,42,21,500,DIM,0,tr(AP_StreamLocal));
    label(75,356,1120,42,21,500,DIM,0,tr(AP_StreamPrivacy));
    label(75,398,1120,42,21,600,ICE,0,tr(AP_StreamRevoke));
    button(VIDEO_DENY,44,505,457,87,tr(AP_StreamDeny),0);
    button(VIDEO_ALLOW,514,505,722,87,tr(AP_StreamAllow),1);
    label(44,619,1188,44,21,600,WARN,0,tr(AP_StreamFirewall));
}
static void deviceProgress(int x,VideoWire phase,const wchar_t *name){
    box(x,254,573,172,18,PLATE);
    bool good=phase.phase==VR_READY || phase.phase==VR_PLAY || phase.phase==VR_PAIRED;
    unsigned tint=phase.phase==VR_FAIL?WARN:good?JADE:ICE;
    label(x+25,265,515,50,21,600,DIM,0,name);
    label(x+25,314,522,62,28,600,tint,0,progressText(phase));
    box(x+25,390,523,6,3,EDGE);
    if(phase.phase==VR_INSTALL || phase.phase==VR_FILES || good)
        box(x+25,390,good?523:phase.progress*523/100,6,3,tint);
    else box(x+25+abs(10-tickIndex%20)*42,390,103,6,3,tint);
}
static void connectionView(Status v){
    nbox=0;box(0,0,1280,720,0,INK);
    VideoWire peer=v.video;
    if(peer.request!=stageLocal.request)peer=(VideoWire){0};
    VideoWire pc=HOST?stageLocal:peer,ally=HOST?peer:stageLocal;
    bool live=pc.phase==VR_PLAY;
    label(45,28,720,56,23,600,JADE,0,tr(AP_TakePicture));
    button(VIDEO_CANCEL,1080,78,182,74,live?L"‹  TV":tr(AP_StreamCancel),2);
    label(44,106,1000,68,44,700,WHITE,0,videoClosing?tr(AP_StreamEnd):live?tr(AP_StreamActive):pc.phase==VR_ALLOW?tr(AP_StreamPermission):tr(AP_StreamConnect));
    label(46,180,1188,40,23,500,DIM,0,live?tr(AP_StreamKeep):tr(AP_StreamClientNote));
    deviceProgress(44,pc,L"Laptop   ·   Sunshine");
    deviceProgress(663,ally,L"Ally   ·   Moonlight");
    label(45,453,1180,48,21,600,ICE,0,live?tr(AP_StreamClose):tr(AP_StreamFirewall));
    if(HOST)button(VIDEO_REVOKE,44,537,540,80,tr(AP_StreamRemove),4);
    else if(live)button(VIDEO_RESUME,44,537,540,80,tr(AP_StreamContinue),1);
    if(!HOST && !live)label(44,538,590,80,20,600,DIM,0,tr(AP_StreamLANShort));
    button(VIDEO_CANCEL,644,537,592,80,live?tr(AP_StreamStop):tr(AP_StreamCancel),0);
}
#endif
