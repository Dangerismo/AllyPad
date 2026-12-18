#ifndef ALLYPAD_DESKTOP_H
#define ALLYPAD_DESKTOP_H
#include "core.h"
#include <math.h>
// All conversion is on the handheld. The physical controller remains in XInput mode.
// Use elapsed time and accumulate fractional deltas so BT and WLAN feel the same.
typedef struct {
    uint64_t stamp,repeat[6];
    double dx,dy,wheel;
    uint32_t buttons;
    bool desktop,ready,hold;
} Mapper;
static double axisSpeed(int value){
    double a=(fabs((double)value)-7200.0)/25568.0;
    return a<=0 ? 0 : (value<0?-1:1)*a*a;
}
// The only values suppressed on returning from desktop mode are those
// digital buttons which were already held there, until their first release.
// Analog axes and both triggers always retain their full XInput bit pattern.
static Pad gamepadSample(Mapper *m,Pad p,uint64_t now){
    if(m->desktop || !m->stamp){
        uint16_t carry=m->desktop?(uint16_t)m->buttons:0;
        *m=(Mapper){.ready=true,.buttons=carry};
    }
    m->stamp=now;
    m->buttons&=p.buttons;
    p.buttons&=(uint16_t)~m->buttons;
    return p;
}
static bool mapDesktop(Mapper *m,Pad p,bool desktop,uint64_t now,int sensitivity,Touch *t,KeyQueue *q){
    if(!desktop){(void)gamepadSample(m,p,now);return false;}
    const uint32_t lt=0x10000,rt=0x20000;
    uint32_t btn=p.buttons|(p.lt>((m->buttons & lt)?55:95)?lt:0)|(p.rt>((m->buttons&rt)?55:95)?rt:0);
    if(!m->stamp || !m->desktop || now-m->stamp>100000)
        *m=(Mapper){.stamp=now,.desktop=true};
    double dt=(now-m->stamp)*0.000001;
    if(dt>0.025)dt=0.025;
    m->stamp=now;
    // Do not turn a trigger or button held across a change into a new press.
    if(!m->ready) {
        if(btn || abs(p.rx)>9000 || abs(p.ry)>9000 || abs(p.ly)>9000 || abs(p.lx)>9000)return false;
        m->ready=true;
    }

    double x=p.rx,y=p.ry,r=sqrt(x*x+y*y);
    double gain=sensitivity==0?720:sensitivity==2?2080:1280;
    if(r>6200){
        double f=(r-6200.0)/26568.0;
        if(f>1) f=1;
        double scale=(0.12*f+0.88*f*f)*gain*dt/r;
        m->dx+=x*scale;m->dy-=y*scale;
    }
    m->wheel+=axisSpeed(p.ly)*dt*17.0;
    if(abs(p.ly)<7000)m->wheel=0;
    int dx=(int)m->dx,dy=(int)m->dy,w=(int)m->wheel;
    m->dx-=dx;m->dy-=dy;m->wheel-=w;
    t->x+=(uint32_t)dx;t->y+=(uint32_t)dy;t->wheel+=(uint32_t)w;
    uint32_t edge=btn&~m->buttons;
    m->hold=!!(btn&0x200); // RB, including hold and drag
    if(edge&rt)t->actions[RIGHT]++;
    if(edge&0x80)t->actions[CLICK]++; // click right stick
    const uint32_t repeaters[]={1,2,4,8,256,lt};
    const uint16_t actions[]={KC_UP,KC_DOWN,KC_LEFT,KC_RIGHT,KC_TAB,KC_PREVTAB};
    for(int i=0;i<6;i++)if((btn&repeaters[i]) && ((edge&repeaters[i]) || now>=m->repeat[i])){
        pushKey(q,actions[i]);m->repeat[i]=now+((edge&repeaters[i])?410000:93000);
    }
    if(edge&0x1000)pushKey(q,KC_RETURN);
    if(edge&0x2000)pushKey(q,KC_ESCAPE);
    if(edge&0x8000)pushKey(q,KC_SWITCH);
    if(edge&0x20)pushKey(q,KC_START);
    if(edge&0x10)pushKey(q,KC_DESKTOP);
    m->buttons=btn;
    return !!(edge&0x4000); // X toggles keyboard on the handheld
}
#endif
