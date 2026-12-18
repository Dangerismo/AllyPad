#include "desktop.h"
#include "fpscalc.h"
#include "shortcut.h"
#include <assert.h>
#include <stdio.h>
static void testDesk(void){
    Pad p={.buttons=0x1000,.rt=98};
    Touch t={0};KeyQueue q={0};Mapper m={0};
    uint64_t now=1000;
    #define FRAME(mode) mapDesktop(&m,p,mode,now+=4000,1,&t,&q)
    assert(!FRAME(0) && m.ready && q.sent==0);
    assert(!FRAME(1) && !m.ready && !t.actions[RIGHT]);
    p=(Pad){0};assert(!FRAME(1) && m.ready);
    p=(Pad){.buttons=0x4000|512,.rx=32767,.ly=32767,.rt=255};
    assert(FRAME(1) && m.hold && t.actions[RIGHT]==1);
    for(int i=1;i<250;i++)assert(!FRAME(1));
    assert(t.x>=1278 && t.x<=1281 && !t.y && (t.wheel==16||t.wheel==17) && t.actions[RIGHT]==1);
    p.buttons=4096|8192|32768|256|8;p.lt=255;
    assert(!FRAME(1) && !m.hold && q.sent==6);
    assert(q.buf[0]==KC_RIGHT && q.buf[1]==KC_TAB && q.buf[2]==KC_PREVTAB);
    assert(q.buf[3]==KC_RETURN && q.buf[4]==KC_ESCAPE && q.buf[5]==KC_SWITCH);
    for(int i=0;i<110;i++)FRAME(1);
    assert(q.sent==9);
    p.buttons=512;FRAME(1);assert(m.hold);
    FRAME(0);assert(!m.hold && m.ready);
    p=(Pad){0};FRAME(0);assert(m.ready);
    uint32_t save=t.x;p.rx=30000;
    for(int i=0;i<120;i++)FRAME(0);
    assert(save==t.x && !m.hold);
    FRAME(1);assert(!m.ready);
    p=(Pad){.rx=35,.ry=-3,.ly=-25};FRAME(1);
    assert(m.ready && t.x==save);
    p.buttons=512;FRAME(1);assert(m.hold);now+=600000;FRAME(1);
    assert(!m.hold && !m.ready);
    puts("PASS: button edges, neutral transitions, repeat, pointer, wheel, drag, loss of input.");
}
static PMReader r;
static void testRate(void){
    char *header="Application,ProcessID,SwapChainAddress,PresentRuntime,SyncInterval,PresentFlags,AllowsTearing,PresentMode,FrameType,CPUStartTime,FrameTime,CPUBusy,CPUWait\r\n";
    for(unsigned i=0;i<strlen(header);i++)pmFeed(&r,header+i,1,1);
    assert(r.header);
    selectProcess(&r,832);
    for(int i=0;i<7200;i++){
        char s[400];int n=snprintf(s,sizeof(s),
          "game.exe,832,0xF,DXGI,0,0,0,Flip,%s,%.4f,1,1,1\r\n"
          "other.exe,461,0xF,DXGI,0,0,0,Flip,Application,%.4f,1,1,1\r\n",
          i%2?i%4==1?"Intel XeSS-FG":"AMD AFMF":"Application",i*1000./120,i*1000./120);
        uint64_t tick=10+(uint64_t)i*1000/120;
        pmFeed(&r,s,41,tick);pmFeed(&r,s+41,n-41,tick);
        if(!(i%4)){
            n=snprintf(s,sizeof(s),"game.exe,832,0xC,DXGI,0,0,0,Flip,Application,%.4f,1,1,1\n",i*1000./120);
            pmFeed(&r,s,n,tick);
        }
        if(i>75)assert(pmReading(&r,tick)==60);
    }
    assert(!pmReading(&r,62000));
    selectProcess(&r,293);assert(!pmReading(&r,60010));
    for(int j=0;j<68;j++){
        char s[300];int n=snprintf(s,sizeof(s),"X,293,0xF,D3D9,0,0,0,Flip,Application,%.4f,1,1,1\n",j*1000./144);
        for(int i=0;i<n;i++){char pair[2]={s[i],0};pmFeed(&r,pair,2,60100+j*7);}
    }
    assert(pmReading(&r,60600)==144);
    puts("PASS: 120 rows/s with alternate FG -> 60 FPS, multiple swapchains, split lines, focus and timeout, 144 FPS.");
}
static void testSteam(void){
    unsigned char out[8192],out2[8192];VResult result;
    const char *path="\"C:\\Users\\Testbüro\\AllyPad-Steam.exe\"";
    const char *dir="\"C:\\Users\\Testbüro\"";
    size_t n=appendVDF(vEmpty,sizeof(vEmpty),path,dir,out,sizeof(out));
    assert(n>160 && inspectVDF(out,n,path,&result) && result.index==1 && result.found);
    assert(!appendVDF(out,n,path,dir,out2,sizeof(out2)));
    for(unsigned i=0;i<n;i++)assert(!inspectVDF(out,i,path,&result));
    for(size_t i=0;i<n;i++)assert(!appendVDF(vEmpty,sizeof(vEmpty),path,dir,out2,i));
    for(size_t i=0;i+8<n;i++)if(!memcmp(out+i,"AllyPad",8))out[i]='T';
    size_t m=appendVDF(out,n,"\"C:\\AllyPad.exe\"",dir,out2,sizeof(out2));
    assert(m>n && !memcmp(out,out2,n-2));
    unsigned seed=765;
    for(int i=0;i<35000;i++){
        unsigned char bad[512];memcpy(bad,out,n);
        seed=1664525u*seed+1013904223u;bad[seed%n]=(unsigned char)(seed>>24);
        inspectVDF(bad,n,path,&result);
    }
    puts("PASS: Steam KeyValues append, malformed data, existing entries, duplicates, Unicode.");
}
int main(void){testDesk();testRate();testSteam();return 0;}
