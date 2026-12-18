#include "fpscalc.h"
#include "desktop.h"
#include <assert.h>
#include <stdio.h>
#include <time.h>
#include <limits.h>
static PMReader r;
static Graph g;
static double dt[HISTORY];
static int compare(const void *p, const void *q){
    return (*(const double*)q>*(const double*)p)-(*(const double*)q<*(const double*)p);
}
static unsigned refLow(unsigned n,unsigned scale) {
    if(n<scale)return 0;
    unsigned k=(n+scale-1)/scale;
    double sum=0;
    for(unsigned i=0;i<k;i++)sum+=dt[i];
    return (unsigned)(10000.*k/sum+.5);
}
static void verify(const SwapHistory *c){
    pmGraph(c,&g);
    unsigned n=0;
    double end=floor((frameStamp(c,0)+.000001)/250.)*250.+.000001;
    double sum=0;
    for(int i=c->count-1;i>0;i--){
        double ts=frameStamp(c,i-1);
        if(ts>end || ts<=end-30000)continue;
        dt[n++]=ts-frameStamp(c,i);sum+=dt[n-1];
    }
    assert(n==g.summary.frames);
    if(!n)return;
    qsort(dt,n,sizeof(*dt),compare);
    assert(g.summary.avg10==(unsigned)(10000*n/sum+.5));
    assert(g.summary.peak10==(unsigned)(dt[0]*10+.5));
    assert(g.summary.low10==refLow(n,100));
    assert(g.summary.tail10==refLow(n,1000));
}
static void graphTest(void){
    static char header[]="Application,ProcessID,SwapChainAddress,PresentRuntime,SyncInterval,PresentFlags,AllowsTearing,PresentMode,FrameType,CPUStartTime,FrameTime,CPUBusy,CPUWait\n";
    pmFeed(&r,header,strlen(header),1);
    selectProcess(&r,123);
    const SwapHistory *c=NULL;
    for(int i=0;i<=7200;i++){
        char row[128];int n=snprintf(row,sizeof(row),"Game,123,0xf,DXGI,0,0,0,Flip,%s,%.6f,1,1,1\n",i%2?"Intel XeSS-FG":"Application",i*1000./120.);
        pmFeed(&r,row,n,12+i*1000/120);
    }
    assert(pmBest(&r,60015,&c)==60);assert(c);
    verify(c);
    assert(g.summary.frames==1800 && g.summary.avg10==600 && g.summary.low10==600 && g.summary.tail10==600 && g.summary.duration10==300);
    for(int i=0;i<GRAPH_BINS;i++){assert(g.samples[i].rate==60 && g.samples[i].peak10==167);}
    pmGraph(NULL,&g);assert(!g.summary.frames);
    uint32_t prevEpoch=c->epoch;
    selectProcess(&r,456);assert(pmBest(&r,60019,&c)==0 && !c);
    char row[120];double t=0;
    for(int i=0;i<130000;i++){
        if(i>0)t+=i%719==3?118:i%50==1?3:(0.50+(i%11)*0.02);
        int n=snprintf(row,sizeof(row),"Game,456,0xf,DXGI,0,0,0,Flip,Application,%.5f,1,1,1\n",t);
        pmFeed(&r,row,n,(uint64_t)t);
        if(i%1703==0 && pmBest(&r,(uint64_t)t,&c)>0){
            assert(c && c->epoch!=prevEpoch);
            verify(c);
        }
    }
    assert(pmBest(&r,(uint64_t)t,&c)>0 && c);
    verify(c);
    assert(g.summary.peak10==1180);
    printf("PASS: native 60 FPS + marked FG, 30s ring wrap, randomized timing vs independent sort, multi-stutter (%d frames).\n",g.summary.frames);
    static SwapHistory q;
    for(unsigned n=99;n<=1001;n++){
        q.cursor=q.count=n+1;q.epoch=n+88;
        for(unsigned j=0;j<=n;j++)q.stamp[j]=30000-10*(n-j);
        pmGraph(&q,&g);
        assert(g.summary.frames==n && g.summary.low10==(n>=100?1000:0) && g.summary.tail10==(n>=1000?1000:0));
    }
    q.epoch=54321;
    for(int j=0;j<60001;j++)q.stamp[j]=j*.5;
    q.cursor=q.count=60001;
    verify(&q);
    assert(g.summary.frames==60000 && g.summary.avg10==20000);
    printf("PASS: 99/100 and 999/1000 thresholds, 2000 FPS maximum, all buckets, zero/empty reset.\n");
    clock_t start=clock();
    for(int j=0;j<120;j++){q.epoch++;pmGraph(&q,&g);}
    printf("Synthetic 60k-frame aggregation time per snapshot on build machine %.3f ms\n",1000.*(clock()-start)/CLOCKS_PER_SEC/120.);
}
static void transportTest(void){
    Graph source={0},dest={0};
    for(int i=0;i<GRAPH_BINS;i++)source.samples[i]=(GraphPoint){30+i,233+i};
    source.summary=(GraphSummary){.slot=239,.epoch=13,.frames=678,.low10=512,.tail10=334,.avg10=678,.peak10=499,.duration10=300};
    Data d={0};d.info.textFocus=1;d.info.closeState=CW_READY;d.info.pmState=FPS_READY;d.info.fps=74;
    d.keys.base=12345;d.mode=DESKTOP_MODE;d.large=255;d.small=125;d.power=2;d.stats.gpu=88;d.stamp=5543;
    for(int i=0;i<GRAPH_PARTS*2;i++){
        if(i%11==1)continue;
        packGraph(&d,graphReply(&source,i));receiveGraph(&dest,&d);
        assert(d.keys.base==12345 && d.keys.count==0 && d.large==255 && d.small==125 && d.power==2 && d.info.textFocus==1);
        assert(d.info.closeState==CW_READY && d.stats.gpu==88 && d.info.pmState==FPS_READY && d.info.fps==74 && d.stamp==5543);
        assert(d.mode==(GRAPH_MODE|DESKTOP_MODE));
    }
    assert(!memcmp(&source,&dest,sizeof(source)));
    source.summary.slot+=5;source.samples[4]=(GraphPoint){31,321};
    packGraph(&d,graphReply(&source,8));receiveGraph(&dest,&d);
    assert(!dest.samples[0].rate && !dest.samples[3].rate && dest.samples[4].rate==31);
    source.summary.epoch=21;source.summary.slot=240;packGraph(&d,graphReply(&source,5));receiveGraph(&dest,&d);
    assert(!dest.samples[6].rate && dest.samples[0].rate==30);
    d.mode=0;receiveGraph(&dest,&d);assert(dest.summary.frames==0);
    printf("PASS: loss, old clients, graph restart, acknowledgements, unchanged packet %zu bytes.\n",sizeof(Frame));
}
static void allAxes(void){
    Mapper m={0};Touch t={0};KeyQueue q={0};
    for(int i=0;i<=65535;i++){
        Pad p={.lx=INT16_MIN+i,.ly=INT16_MAX-i,.rx=(int16_t)i,.ry=(int16_t)(65535-i),.lt=i%256,.rt=255-(i%256),.buttons=(uint16_t)i};
        Pad out=gamepadSample(&m,p,10000ULL+i*4000);
        assert(!memcmp(&out,&p,sizeof(Pad)));
    }
    mapDesktop(&m,(Pad){0},true,900000000,1,&t,&q);
    mapDesktop(&m,(Pad){.buttons=4096},true,900003000,1,&t,&q);
    Pad x={.buttons=4096,.rx=-1,.ry=1,.lx=-32768,.ly=32767,.lt=1,.rt=255};
    Pad a=gamepadSample(&m,x,900004000);x.buttons=0;
    assert(!memcmp(&a,&x,sizeof(x)));
    a=gamepadSample(&m,x,900008000);
    x.buttons=4096;
    a=gamepadSample(&m,x,900012000);assert(!memcmp(&a,&x,sizeof(x)));
    puts("PASS: each stick axis 65536/65536, both triggers 256/256, digital carry and full axes on mode change.");
}
int main(void){allAxes();transportTest();graphTest();}
