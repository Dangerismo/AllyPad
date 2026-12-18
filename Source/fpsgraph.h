#ifndef ALLYPAD_FPSGRAPH_H
#define ALLYPAD_FPSGRAPH_H
#include "core.h"
// Slots end at multiples of 250 ms on the PresentMon clock. Only the host's
// otherwise unused fields of a negotiated reply carry historical samples.
enum { GRAPH_BINS=120, GRAPH_STRIDE=5, GRAPH_PARTS=GRAPH_BINS/GRAPH_STRIDE };
#pragma pack(push,1)
typedef struct { uint16_t rate,peak10; } GraphPoint;
typedef struct {
    uint32_t slot,epoch;
    uint16_t frames,avg10,low10,tail10,peak10,duration10;
} GraphSummary;
typedef struct {
    GraphSummary summary;
    uint8_t part,version;
    GraphPoint latest,history[GRAPH_STRIDE];
} GraphReply;
#pragma pack(pop)
typedef struct { GraphSummary summary; GraphPoint samples[GRAPH_BINS]; } Graph;
_Static_assert(sizeof(GraphReply)==sizeof(((Data*)0)->info.spare)+sizeof(Touch)+sizeof(((Keys*)0)->key),"No new payload");
_Static_assert(GRAPH_PARTS*GRAPH_STRIDE==GRAPH_BINS,"Graph coverage");
static GraphReply graphReply(const Graph *g,unsigned part){
    GraphReply r={.summary=g->summary,.part=(uint8_t)(part%GRAPH_PARTS),.version=1};
    r.latest=g->samples[r.summary.slot%GRAPH_BINS];
    memcpy(r.history,g->samples+r.part*GRAPH_STRIDE,sizeof(r.history));
    return r;
}
static void packGraph(Data *d,GraphReply r){
    const uint8_t *p=(const uint8_t*)&r;
    d->mode|=GRAPH_MODE;
    memcpy(d->info.spare,p,sizeof(d->info.spare));p+=sizeof(d->info.spare);
    memcpy(&d->touch,p,sizeof(Touch));p+=sizeof(Touch);
    memcpy(d->keys.key,p,sizeof(d->keys.key));
}
static void receiveGraph(Graph *g,const Data *d){
    if(!(d->mode&GRAPH_MODE) || !d->info.fps || d->info.pmState!=FPS_READY){
        if(g->summary.epoch)memset(g,0,sizeof(*g));
        return;
    }
    GraphReply r;
    uint8_t *p=(uint8_t*)&r;
    memcpy(p,d->info.spare,sizeof(d->info.spare));p+=sizeof(d->info.spare);
    memcpy(p,&d->touch,sizeof(Touch));p+=sizeof(Touch);
    memcpy(p,d->keys.key,sizeof(d->keys.key));
    if(r.version!=1 || r.part>=GRAPH_PARTS || !r.summary.epoch || !r.summary.frames){
        if(g->summary.epoch)memset(g,0,sizeof(*g));
        return;
    }
    uint32_t age=r.summary.slot-g->summary.slot;
    if(g->summary.epoch!=r.summary.epoch || age>=GRAPH_BINS)
        memset(g->samples,0,sizeof(g->samples));
    else for(unsigned i=1;i<=age;i++)g->samples[(g->summary.slot+i)%GRAPH_BINS]=(GraphPoint){0};
    g->summary=r.summary;
    memcpy(g->samples+r.part*GRAPH_STRIDE,r.history,sizeof(r.history));
    g->samples[r.summary.slot%GRAPH_BINS]=r.latest;
}
#endif
