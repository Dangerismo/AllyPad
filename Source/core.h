#ifndef ALLYPAD_CORE_H
#define ALLYPAD_CORE_H
#include <stdint.h>
#include <string.h>
#include <stdbool.h>
#include <stdlib.h>
#include "keys.h"
#include "wake.h"

// Both endpoints run on little-endian Windows x64. No pointers on the wire.
#pragma pack(push,1)
typedef struct { uint16_t buttons; uint8_t lt,rt; int16_t lx,ly,rx,ry; } Pad;
enum { CLICK, RIGHT, LOUDER, QUIETER, MUTE, NUM_ACTIONS };
typedef struct {
    uint32_t x,y,wheel;
    uint16_t actions[NUM_ACTIONS];
    uint8_t hold;
} Touch;
typedef struct { uint8_t cpu,ram,gpu,temp; uint16_t vram,total; } Sensors;
typedef struct {
    uint32_t request;
    uint16_t pin;
    uint8_t protocol,phase,error,progress,source,flags,count,active;
    struct {uint16_t width,height;} displays[4];
    uint16_t pad;
} VideoWire;
_Static_assert(sizeof(VideoWire)==32,"Extra fields after the 15-character Windows computer name");
enum { DESKTOP_MODE=1, REQUEST_TEXT=2, GRAPH_MODE=4, VIDEO_MODE=8, FN_LINK=16 };
enum { FPS_OFF=0, FPS_START, FPS_READY, FPS_GRANT, FPS_ERROR, FPS_BUSY };
enum { APPROVE=1, FOUND=2, VIRTUAL=4, LEAVE=8, FOCUSED=16, RUMBLE=32 };
typedef struct {
    uint64_t stamp,echo;
    // Opposite directions use disjoint payloads, keeping the 1.0 frame size.
    union { Pad pad; struct { uint16_t fps; uint8_t pmState,textFocus,closeState,spare[7]; } info; };
    Touch touch;
    Sensors stats;
    uint8_t flags,large,small;
    // PC -> handheld: sample rate. Handheld -> PC: currently held F-key (1..12).
    union { uint16_t hz,fnHeld; };
    Keys keys;
    uint64_t radio;
    uint16_t name[32];
    uint8_t blocked;
    uint8_t volume,muted;
    WakeList wake; uint8_t power,mode;
} Data;
typedef struct { uint32_t id; uint64_t seq; uint8_t bytes[sizeof(Data)], tag[16]; } Frame;
#pragma pack(pop)
_Static_assert(sizeof(Pad)==12,"XInput format");
_Static_assert(sizeof(Data)==180 && sizeof(Frame)==208,"Frame size");

#define HELLO ((uint32_t)0x32485041)
#define SAMPLE ((uint32_t)0x32535041)
#define TIMEOUT_US 250000ULL

typedef struct { int dx,dy,wheel; uint8_t actions[NUM_ACTIONS],hold; } Diff;
static inline int bounded(uint32_t a, uint32_t b, int limit) {
    int32_t d=(int32_t)(a-b);
    return d < -limit ? -limit : (d>limit ? limit : d);
}
// Cumulative counters recover a lost tap even if Windows coalesces touch
// events or one UDP packet is lost. Never replay actions after reactivation.
static inline Diff delta(Touch before, Touch after, bool first) {
    Diff d={0};
    if(first) return d;
    d.hold=!!after.hold;
    d.dx=bounded(after.x,before.x,2048);
    d.dy=bounded(after.y,before.y,2048);
    d.wheel=bounded(after.wheel,before.wheel,8);
    for(int i=0;i<NUM_ACTIONS;i++){
        uint16_t n=(uint16_t)(after.actions[i]-before.actions[i]);
        d.actions[i]=(uint8_t)(n<=4 ? n : 0);
    }
    return d;
}
static inline bool local4(uint32_t ip) {
    return ip>>24==10 || ip>>20==0xac1 || ip>>16==0xc0a8 || ip>>16==0xa9fe;
}
static inline bool fresh(uint64_t now,uint64_t echo) {
    return echo && echo<=now && now-echo<TIMEOUT_US;
}
static inline bool active(uint64_t now, uint64_t last, bool here, int flags) {
    return here && (flags&APPROVE) && !(flags&LEAVE) && fresh(now,last);
}
static inline bool valid4(const char *s, uint32_t *value) {
    uint32_t v=0;
    for(int i=0;i<4;i++) {
        unsigned n=0, len=0;
        while(*s>='0' && *s<='9'){ n=10*n+(unsigned)(*s++-'0'); if(++len>3 || n>255) return false; }
        if(!len || (i<3 && *s++!='.')) return false;
        v=(v<<8)|n;
    }
    if(*s || !local4(v)) return false;
    *value=v; return true;
}
#endif
