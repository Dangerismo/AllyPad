#ifndef ALLYPAD_LINK_H
#define ALLYPAD_LINK_H
#include "core.h"

// These bits are only in Data.mode, never in Data.flags. Existing clients
// ignore CAP_LINK. Timing information is sent only to a capable UDP peer.
enum { CAP_LINK=32, LINK_TIME=64, LINK_PAUSE=128 };
#define LINK_MASK UINT64_C(0x0000ffffffffffff)
typedef struct {
    uint64_t lastSeq,received;
    uint8_t missing;
    bool paused;
} RxClock;

static void linkReceive(RxClock *t,uint64_t seq,uint64_t at){
    if(t->lastSeq && seq>t->lastSeq){
        // Count only gaps in authenticated packets accepted by the receiver.
        // Late / reordered packets are deliberately ignored by the transport.
        uint64_t skipped=seq-t->lastSeq-1;
        t->missing+=(uint8_t)skipped;
        if(skipped>=32 || (at>t->received && at-t->received>12000))t->paused=true;
    }
    t->lastSeq=seq;t->received=at;
}
static void linkReply(Data *d,RxClock *t){
    // PC -> Ally never carries a key batch. Its unused length is a loss
    // counter modulo 256, so a missed status reply does not erase gaps.
    if(t->paused)d->mode|=LINK_PAUSE;
    t->paused=false;
    d->keys.count=t->missing;
    if(!d->echo || d->echo>LINK_MASK || !t->received || d->stamp<t->received)return;
    uint64_t dwell=d->stamp-t->received;
    if(dwell>65535)return;
    d->echo|=dwell<<48;
    d->mode|=LINK_TIME;
}
static uint32_t linkUnpack(Data *d){
    uint32_t elapsed=UINT32_MAX;
    if(d->mode&LINK_TIME){
        elapsed=(uint32_t)(d->echo>>48);
        d->echo&=LINK_MASK;
    }
    return elapsed; // Original timestamp restored before freshness checks.
}

enum { LINK_SLOTS=50, LINK_HISTORY=512, LINK_PERIOD=200000 };
enum { RATE_OFF,RATE_CHECK,RATE_STEADY,RATE_LIMITED };
typedef struct {
    uint16_t target,phase,samples;
    unsigned skipped,returns;
    bool capable,measured;
    double raw,jitter,p95,peak;
    uint32_t chart[LINK_SLOTS];  // peak microseconds in 200 ms
} LinkView;
typedef struct {
    uint64_t at;
    uint32_t us;
    uint16_t gaps,lost;
} LinkSample;
typedef struct {
    uint64_t started;
    unsigned sent,n,miss,down,stalls,prior;
    uint32_t us[80],changes;
} RateWindow;
typedef struct {
    unsigned hz,phase,good,bad,base95;
    uint64_t hold;
    RateWindow w;
} AutoRate;
typedef struct {
    LinkSample ring[LINK_HISTORY];
    unsigned index,count;
    uint64_t lastSeq,lastEcho,nextView;
    uint8_t remoteMiss;
    bool hasCount;
    double rtt,raw;
    AutoRate rate;
} Link;

static int linkLess(const void *a,const void *b){
    uint32_t v=*(const uint32_t*)a,w=*(const uint32_t*)b;
    return (v>w)-(v<w);
}
static unsigned linkPercentile(uint32_t *p,unsigned n){
    if(!n)return 0;
    qsort(p,n,sizeof(*p),linkLess);
    return p[(n*95+99)/100-1];
}
static void rateSample(RateWindow *w,unsigned us,unsigned miss,unsigned down,bool stall){
    if(!w->started)return;
    w->miss+=miss;w->down+=down;w->stalls+=stall;
    if(!us || w->n>=sizeof(w->us)/sizeof(w->us[0]))return;
    if(w->n)w->changes+=w->prior>us?w->prior-us:us-w->prior;
    w->prior=us;w->us[w->n++]=us;
}
// Live input is the probe. A one-second trial must carry the higher
// rate without substantially worsening end-to-end network timing.
static void rateStep(AutoRate *a,uint64_t now){
    RateWindow *w=&a->w;
    uint64_t dt=now-w->started;
    if(!w->started || dt<1000000)return;
    unsigned p95=linkPercentile(w->us,w->n);
    unsigned jitter=w->n>1?w->changes/(w->n-1):UINT32_MAX;
    unsigned delivered=(unsigned)((uint64_t)(w->sent>w->miss?w->sent-w->miss:0)*1000000/dt);
    unsigned perThousand=w->sent?(unsigned)((uint64_t)w->miss*1000/w->sent):1000;
    bool clean=w->n>=40 && delivered*100>=a->hz*93 && perThousand<=3 &&
        w->down<=1 && w->stalls<=1 && p95<=6500 && jitter<=1800;
    bool severe=perThousand>=50 || w->down>=8 || w->n<20 || delivered*100<a->hz*66;
    bool poor=severe || perThousand>=12 || w->n<33 || w->down>=3 ||
        w->stalls>=4 || delivered*100<a->hz*84 || jitter>3600 || p95>13500;
    bool trial=a->phase==RATE_CHECK;
    a->good=clean?a->good+1:0;
    a->bad=poor?a->bad+1:0;
    if(trial && a->hz==1000 && (!clean || (a->base95 && p95>a->base95+2300 && p95>4000))){
        a->hz=500;a->phase=RATE_LIMITED;a->hold=now+20000000;a->good=a->bad=0;
    }else if(a->hz>250 && (severe || a->bad>=2)){
        a->hz/=2;a->phase=RATE_LIMITED;a->hold=now+12000000;a->good=a->bad=0;
    }else if(a->hz<1000 && now>=a->hold && clean && (trial || a->good>=5)){
        a->base95=p95;a->hz*=2;a->phase=RATE_CHECK;a->good=a->bad=0;
        // A recovery from 250 gets a full stable period at 500 before another probe.
        if(a->hz==500){a->phase=RATE_STEADY;a->hold=now+6000000;}
    }else if(trial || (a->phase==RATE_LIMITED && now>=a->hold && clean)){
        a->phase=RATE_STEADY;
    }
    *w=(RateWindow){.started=now};
}
static unsigned rateSend(AutoRate *a,uint64_t now,bool activePad,bool bt){
    if(!activePad || bt){
        if(a->hz)*a=(AutoRate){0};
        return bt?125:250;
    }
    if(!a->hz)*a=(AutoRate){.hz=500,.phase=RATE_CHECK,.w={.started=now}};
    rateStep(a,now);
    a->w.sent++;
    return a->hz;
}
static double linkAverage(double old,double sample){return old>0?old*.85+sample*.15:sample;}
static void linkSample(Link *l,const Data *d,uint64_t seq,uint64_t at,uint32_t dwell,bool timed){
    if(!fresh(at,d->echo))return;
    uint32_t raw=(uint32_t)(at-d->echo);
    l->raw=linkAverage(l->raw,raw/1000.);
    if(!timed){
        if(!raw)return;
        l->ring[l->index]=(LinkSample){at,raw,0,0};
        l->index=(l->index+1)%LINK_HISTORY;
        if(l->count<LINK_HISTORY)l->count++;
        return;
    }
    unsigned miss=l->hasCount?(uint8_t)(d->keys.count-l->remoteMiss):0;
    l->remoteMiss=d->keys.count;l->hasCount=true;
    uint64_t skips=l->lastSeq && seq>l->lastSeq?seq-l->lastSeq-1:0;
    unsigned down=skips>255?255:(unsigned)skips;
    l->lastSeq=seq;
    // Both differences are local to one machine: no clock sync required.
    // Repeated echoes during a stall are not fresh network measurements.
    bool usable=dwell<raw && d->echo!=l->lastEcho;
    unsigned us=usable?raw-dwell:0;
    l->lastEcho=d->echo;
    rateSample(&l->rate.w,us,miss,down,!usable || (d->mode&LINK_PAUSE));
    if(us)l->rtt=linkAverage(l->rtt,us/1000.);
    l->ring[l->index]=(LinkSample){at,us,(uint16_t)miss,(uint16_t)down};
    l->index=(l->index+1)%LINK_HISTORY;
    if(l->count<LINK_HISTORY)l->count++;
}
static void linkView(Link *l,LinkView *v,uint64_t now,unsigned target,bool capable){
    v->capable=capable;v->target=(uint16_t)target;v->phase=(uint16_t)l->rate.phase;
    v->raw=l->raw;v->measured=capable && l->rtt>0;
    if(now<l->nextView)return;
    l->nextView=now+LINK_PERIOD;
    v->skipped=v->returns=v->samples=0;v->p95=v->peak=v->jitter=0;
    memset(v->chart,0,sizeof(v->chart));
    uint32_t times[LINK_HISTORY],last=0;
    uint64_t movement=0;
    for(unsigned i=0;i<l->count;i++){
        LinkSample p=l->ring[(l->index+LINK_HISTORY-1-i)%LINK_HISTORY];
        uint64_t age=now>=p.at?now-p.at:0;
        if(age>=LINK_SLOTS*(uint64_t)LINK_PERIOD)break;
        v->skipped+=p.gaps;v->returns+=p.lost;
        if(!p.us)continue;
        unsigned bin=LINK_SLOTS-1-(unsigned)(age/LINK_PERIOD);
        if(p.us>v->chart[bin])v->chart[bin]=p.us;
        if(last)movement+=p.us>last?p.us-last:last-p.us;
        last=p.us;times[v->samples++]=last;
    }
    v->p95=linkPercentile(times,v->samples)/1000.;
    if(v->samples)v->peak=times[v->samples-1]/1000.;
    if(v->samples>1)v->jitter=movement/1000./(v->samples-1);
}
#endif
