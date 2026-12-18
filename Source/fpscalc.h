#ifndef ALLYPAD_FPSCALC_H
#define ALLYPAD_FPSCALC_H
#include "fpsgraph.h"
#include <math.h>
// Only the active process, using the most active swap chain. No aggregation
// across apps or overlays. Time is PresentMon's CPUStartTime (v2, milliseconds).
enum { HISTORY=65536, CHAINS=8 };
typedef struct {
    uint64_t id,tick;
    double stamp[HISTORY];
    unsigned cursor,count;
    uint32_t epoch;
} SwapHistory;
typedef struct {
    uint32_t pid,sequence;
    SwapHistory chain[CHAINS];
    int process,swap,type,start;
    bool header;
    char line[3072];
    unsigned used;
    bool overflow;
} PMReader;
static void selectProcess(PMReader *r,uint32_t pid){
    if(pid!=r->pid){
        r->pid=pid;for(int i=0;i<CHAINS;i++)r->chain[i].count=0;
    }
}
static void pmRow(PMReader *r,char *line,uint64_t tick){
    int n=0;char *cols[64],*p=line;
    for(;;){
        if(n==64)return;
        cols[n++]=p;
        p=strchr(p,',');if(!p)break;
        *p++=0;
    }
    if(n<10)return;
    if(!strcmp(cols[1],"ProcessID")){
        r->swap=r->type=r->start=r->process=-1;
        for(int i=1;i<n;i++){
            if(!strcmp(cols[i],"ProcessID"))r->process=i;
            if(!strcmp(cols[i],"SwapChainAddress"))r->swap=i;
            if(!strcmp(cols[i],"FrameType"))r->type=i;
            if(!strcmp(cols[i],"CPUStartTime"))r->start=i;
        }
        r->header=r->start>0 && r->swap>0 && r->type>0 && r->process>0;
        return;
    }
    if(!r->pid || !r->header || n<=r->process || n<=r->swap || n<=r->type || n<=r->start)return;
    if(strcmp(cols[r->type],"Application"))return;
    char *end=NULL;
    unsigned long pid=strtoul(cols[r->process],&end,10);
    if(*end || pid!=r->pid)return;
    uint64_t id=strtoull(cols[r->swap],&end,0);
    if(*end || end==cols[r->swap])return;
    double ts=strtod(cols[r->start],&end);
    if(*end || end==cols[r->start] || !isfinite(ts) || ts<0 || ts>1e14)return;
    SwapHistory *c=&r->chain[0];
    for(int i=0;i<CHAINS;i++){
        SwapHistory *a=&r->chain[i];
        if(a->count && a->id==id){c=a;break;}
        if(!a->count || a->tick<c->tick)c=a;
    }
    if(!c->count || c->id!=id || tick-c->tick>1600){
        c->id=id;c->count=0;c->cursor=0;
    }
    if(c->count){
        double last=c->stamp[(c->cursor+HISTORY-1)%HISTORY];
        if(ts<=last)return;
        if(ts-last>1500)c->count=0;
    }
    if(!c->count){
        if(!++r->sequence)++r->sequence;
        c->epoch=r->sequence;
    }
    c->stamp[c->cursor]=ts;c->cursor=(c->cursor+1)%HISTORY;c->tick=tick;
    if(c->count<HISTORY)c->count++;
    while(c->count>2 && ts-c->stamp[(c->cursor+HISTORY-c->count+1)%HISTORY]>=30500)c->count--;
}
static void pmFeed(PMReader *r,const char *buf,unsigned len,uint64_t tick){
    for(unsigned i=0;i<len;i++){
        char ch=buf[i];
        if(!ch || ch=='\r')continue;
        if(ch=='\n'){
            if(!r->overflow){r->line[r->used]=0;pmRow(r,r->line,tick);}
            r->used=0;r->overflow=false;
        }else if(r->used<sizeof(r->line)-1)r->line[r->used++]=ch;
        else r->overflow=true;
    }
}
static double frameStamp(const SwapHistory *c,unsigned back){
    return c->stamp[(c->cursor-1-back)&(HISTORY-1)];
}
static unsigned pmBest(const PMReader *r,uint64_t tick,const SwapHistory **chosen){
    unsigned best=0;
    *chosen=NULL;
    for(int i=0;i<CHAINS;i++){
        const SwapHistory *s=&r->chain[i];
        if(s->count<3 || tick-s->tick>1250)continue;
        double last=frameStamp(s,0);
        unsigned n=1;
        while(n+1<s->count && last-frameStamp(s,n)<1000.0)n++;
        double span=last-frameStamp(s,n);
        if(span<375)continue;
        double fps=1000.0*n/span;
        if(fps>0 && fps<=2000 && (unsigned)(fps+0.5)>best){
            best=(unsigned)(fps+0.5);*chosen=s;
        }
    }
    return best;
}
static unsigned pmReading(const PMReader *r,uint64_t tick){
    const SwapHistory *c;return pmBest(r,tick,&c);
}
// Keep only the longest k intervals in a bounded min-heap. No sort, allocation
// or percentile calculation runs on the input thread. Sub-100 / sub-1000
// frame runs have no 1% / 0.1% reading. Values use tenths of FPS.
static void keepSlow(double *heap,unsigned *count,unsigned k,double x){
    if(!k)return;
    if(*count<k){
        unsigned i=(*count)++;
        while(i && heap[(i-1)/2]>x){heap[i]=heap[(i-1)/2];i=(i-1)/2;}
        heap[i]=x;
    }else if(x>heap[0]){
        unsigned i=0;
        while(2*i+1<k){
            unsigned j=2*i+1;
            if(j+1<k && heap[j+1]<heap[j])j++;
            if(heap[j]>=x)break;
            heap[i]=heap[j];i=j;
        }
        heap[i]=x;
    }
}
static uint16_t value16(double x){
    return x>=65535?65535:x>0?(uint16_t)(x+0.5):0;
}
static uint16_t lowRate(double *heap,unsigned n){
    double sum=0;
    for(unsigned i=0;i<n;i++)sum+=heap[i];
    return n && sum>0?value16(10000.0*n/sum):0;
}
static void pmGraph(const SwapHistory *s,Graph *g){
    if(!s || s->count<2){memset(g,0,sizeof(*g));return;}
    uint64_t slot=(uint64_t)((frameStamp(s,0)+0.000001)/250.);
    if(s->epoch==g->summary.epoch && (uint32_t)slot==g->summary.slot)return;
    memset(g,0,sizeof(*g));
    double end=slot*250.+0.000001;
    unsigned first=0;
    while(first<s->count && frameStamp(s,first)>end)first++;
    unsigned last=first;
    while(last+1<s->count && frameStamp(s,last)>end-30000.)last++;
    unsigned n=last-first;
    if(!n)return;
    unsigned k=n<100?0:(n+99)/100,j=n<1000?0:(n+999)/1000,slow=0,tail=0;
    double h1[(HISTORY+99)/100],h01[(HISTORY+999)/1000];
    double totals[GRAPH_BINS]={0},peak=0;
    unsigned counts[GRAPH_BINS]={0};
    for(unsigned i=first;i<last;i++){
        double t=frameStamp(s,i),dt=t-frameStamp(s,i+1);
        unsigned age=(unsigned)((end-t)/250.);
        if(age>=GRAPH_BINS)age=GRAPH_BINS-1;
        unsigned bin=(unsigned)((slot+GRAPH_BINS-age)%GRAPH_BINS);
        totals[bin]+=dt;counts[bin]++;
        uint16_t ms=value16(dt*10);
        if(ms>g->samples[bin].peak10)g->samples[bin].peak10=ms;
        if(dt>peak)peak=dt;
        keepSlow(h1,&slow,k,dt);keepSlow(h01,&tail,j,dt);
    }
    for(unsigned i=0;i<GRAPH_BINS;i++){
        if(counts[i])g->samples[i].rate=value16(1000.*counts[i]/totals[i]);
    }
    double duration=frameStamp(s,first)-frameStamp(s,last);
    g->summary=(GraphSummary){
        .slot=(uint32_t)slot,.epoch=s->epoch,.frames=(uint16_t)n,
        .avg10=value16(10000.*n/duration),.low10=lowRate(h1,slow),.tail10=lowRate(h01,tail),
        .peak10=value16(peak*10),.duration10=value16((duration>30000?30000:duration)/100.)
    };
}
#endif
