#ifndef ALLYPAD_HANDOFF_H
#define ALLYPAD_HANDOFF_H
#include "core.h"
enum { VR_NONE,VR_ALLOW,VR_FILES,VR_VERIFY,VR_INSTALL,VR_HOST,VR_READY,VR_PAIR,VR_PIN,
       VR_PAIRED,VR_CHECK,VR_CONNECT,VR_PLAY,VR_STOP,VR_FAIL,VR_DONE };
enum { RE_OK,RE_BLOCKED,RE_DOWNLOAD,RE_UNTRUSTED,RE_WRITE,RE_SUN,RE_LAN,RE_MOON,
       RE_PAIR,RE_SCREEN,RE_LOST,RE_PORT,RE_DISCONNECT,RE_STOP,RE_BUSY,RE_RESTORE,RE_TOTAL };
enum { STREAM_PORT=48989, STREAM_PROTOCOL=3, SCREEN_SAFE=1, MONITOR_INFO=2, TV_SOUND=4,
       MATCH_PANEL=8, SCREEN_FALLBACK=16, VIEWER_STATS=32, SCREEN_TEMP=64, HIDE_PANEL=128 };
enum { COLOR_POLICY=1, REQUEST_HDR=2, HOST_HDR=4, SDR_LIMIT=8, HDR_UNAVAILABLE=16, VIEWER_WANTED_HDR=32,
       FORCE_HOST_ON=64, FORCE_HOST_OFF=128, HOST_HDR_CAP=256, HOST_HDR_ACTIVE=512,
       CLIENT_HDR_CAP=1024, CLIENT_HDR_ACTIVE=2048, ONLY_SDR=4096, CAN_HIDE=8192, PANEL_HIDDEN=16384, KEEP_PANEL=32768 };
enum { COLOR_AUTO, COLOR_HDR, COLOR_SDR };
// Idle replies use three bits per output. During a stream these bits belong
// exclusively to the normal HDR handshake. No new input traffic is needed.
enum { PREVIEW_KNOWN=1, PREVIEW_CAP=2, PREVIEW_HDR=4, PREVIEW_READY=0x8000 };
static unsigned previewFlags(bool known,bool cap,bool hdr){
    return (known?PREVIEW_KNOWN:0)|(cap?PREVIEW_CAP:0)|(hdr?PREVIEW_HDR:0);
}
static unsigned previewColor(VideoWire v,int index){
    if(v.request || !(v.flags&MONITOR_INFO) || !(v.pad&PREVIEW_READY) ||
       index<0 || index>=4 || index>=v.count)return 0;
    return (v.pad>>(index*3))&7u;
}
static bool wantsHdr(int choice,bool capable,bool active){
    return choice==COLOR_HDR?(active || capable):(choice==COLOR_AUTO && active);
}
// Stream format and each Windows display are distinct settings.
static unsigned colorRequest(int allyMode,int hostMode,bool onlySDR,bool capable,bool active){
    bool want=(active || allyMode==COLOR_HDR) && allyMode!=COLOR_SDR && !onlySDR && hostMode!=COLOR_SDR;
    return COLOR_POLICY | (want && active?REQUEST_HDR:0) | (want?VIEWER_WANTED_HDR:0) |
        (hostMode==COLOR_HDR?FORCE_HOST_ON:hostMode==COLOR_SDR?FORCE_HOST_OFF:0) |
        (capable?CLIENT_HDR_CAP:0) | (active?CLIENT_HDR_ACTIVE:0) | (onlySDR?ONLY_SDR:0);
}
// An untouched switch preserves that display's own Windows state. Never
// enable the host's HDR because another display happens to have HDR on.
static bool hostWantsHDR(unsigned p,bool sourceActive){
    if(p&FORCE_HOST_OFF)return false;
    if(p&FORCE_HOST_ON)return true;
    return sourceActive;
}
static int previewIndex(VideoWire peer,int requested){
    if(peer.request || !peer.count || peer.count>4)return -1;
    int index=requested?requested-1:peer.active?(int)peer.active-1:0;
    return index>=0 && index<peer.count?index:-1;
}
static int toggleHdr(int choice,bool enabled){
    return (choice==COLOR_HDR || (choice==COLOR_AUTO && enabled))?COLOR_SDR:COLOR_HDR;
}
static unsigned colorReply(unsigned p,bool capable,bool active){
    bool hdr=active && (p&REQUEST_HDR) && !(p&(ONLY_SDR|FORCE_HOST_OFF));
    return (capable?HOST_HDR_CAP:0) | (active?HOST_HDR_ACTIVE:0) |
        (hdr?HOST_HDR:0) | (active && !hdr?SDR_LIMIT:0) |
        ((p&VIEWER_WANTED_HDR) && !hdr && (!capable || (p&FORCE_HOST_ON) ||
          !(p&REQUEST_HDR))?HDR_UNAVAILABLE:0);
}
static bool codec10bit(unsigned flags){return (flags&(0x00000200u|0x00020000u))!=0;}
static uint32_t vWidth(int i){return i==0?1280:1920;}
typedef struct {
    int width,height,fps,rate;
} VideoPlan;
static VideoPlan scaleVideo(int sw,int sh,int quality,int refresh){
    // One scale factor, respecting the native display's aspect ratio. Sunshine
    // fits the entire desktop into this target. No display mode change required.
    int cap=(int)vWidth(quality);
    if(sw<320 || sh<240 || sw>16384 || sh>16384){sw=1920;sh=1080;}
    int w=sw,h=sh;
    if(w>cap){h=(int)(((int64_t)h*cap+w/2)/w);w=cap;}
    if(h>cap*10/16){int nh=cap*10/16;w=(int)(((int64_t)w*nh+h/2)/h);h=nh;}
    w&=~1;h&=~1;
    if(w<320 || h<240){w=1280;h=720;}
    int fps=(quality==2 && (refresh>=119 || refresh<=1))?120:60;
    return (VideoPlan){w,h,fps,quality==0?9000:fps==120?36000:22000};
}
typedef struct {int x,y,w,h;} Fit;
static Fit fitUI(int width,int height){
    Fit f={0,0,width,height};
    if(width<=0 || height<=0)return (Fit){0};
    if((int64_t)width*9>(int64_t)height*16)f.w=height*16/9;
    else f.h=width*9/16;
    f.x=(width-f.w)/2;f.y=(height-f.h)/2;
    return f;
}
static bool goodRequest(VideoWire v){
    return v.protocol==STREAM_PROTOCOL && v.request && v.pin>=1000 && v.pin<=9999 && v.source<=4 &&
        v.phase>VR_NONE && v.phase<VR_STOP;
}
static void writeVideo(Data *p,VideoWire wire){
    p->mode|=VIDEO_MODE;
    p->name[15]=0;
    wire.protocol=STREAM_PROTOCOL;
    memcpy(p->name+16,&wire,sizeof(wire));
}
static VideoWire readVideo(Data *p){
    VideoWire w={0};
    if(p->mode&VIDEO_MODE){
        memcpy(&w,p->name+16,sizeof(w));
        memset(p->name+16,0,32);p->name[15]=0;
        if(w.protocol!=STREAM_PROTOCOL || w.phase>VR_DONE || w.error>=RE_TOTAL ||
           w.progress>100 || w.count>4)return (VideoWire){0};
    }
    return w;
}
// Owned by the UI thread. One automatic attempt per explicit launch.
// The previous host job must have acknowledged shutdown before reuse.
typedef struct { uint64_t due,expires; bool tried;unsigned seconds; } Recovery;
static void recoveryArm(Recovery *r,uint64_t now){
    r->due=now+4000000;
    r->expires=now+16000000;
    r->seconds=4;r->tried=true;
}
static bool recoveryStep(Recovery *r,uint64_t now,bool ready,bool idle){
    if(!r->due)return false;
    r->seconds=now>=r->due?0:(unsigned)((r->due-now+999999)/1000000);
    if(now>=r->expires){r->due=0;return false;}
    if(now<r->due || !ready || !idle)return false;
    r->due=0;return true;
}
static bool lostSessionLog(const char *text){
    // A previous failed handshake does not override a later live client.
    const char *c=text,*found=NULL;
    while((found=strstr(c,"CLIENT CONNECTED")))c=found+16;
    return strstr(c,"CLIENT DISCONNECTED") || strstr(c,"Ping Timeout");
}
// View + Menu held together is a local escape. Suppress both buttons until release.
typedef struct {uint64_t since;bool armed;} ExitChord;
static bool takeExitChord(ExitChord *ch,Pad *pad,uint64_t now){
    unsigned v=pad->buttons&0x30u;
    if(v==0x30u){
        if(!ch->since)ch->since=now;
        ch->armed=true;
    }else{
        ch->since=0;
        if(!v)ch->armed=false;
    }
    if(ch->armed)pad->buttons&=(uint16_t)~0x30u;
    return ch->since && now-ch->since>=800000;
}
#endif
