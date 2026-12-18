#ifndef ALLYPAD_PACING_H
#define ALLYPAD_PACING_H
// One sender thread waits on both the absolute input schedule (converted to
// a relative high-resolution timer) and the socket. A reply can wake the
// thread without advancing the next send. No spin loop, no extra packets.
#ifdef _WIN32
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif
typedef struct {HANDLE timer;WSAEVENT incoming;SOCKET socket;} PadPace;
static PadPace pacingBegin(bool host){
    SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_ABOVE_NORMAL);
    PadPace p={0};
    if(!host)p.timer=CreateWaitableTimerExW(NULL,NULL,CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,TIMER_MODIFY_STATE|SYNCHRONIZE);
    return p;
}
static void pacingWatch(PadPace *p,SOCKET s){
    if(!p->timer)return;
    WSAEVENT e=WSACreateEvent();
    if(e==WSA_INVALID_EVENT)return;
    if(WSAEventSelect(s,e,FD_READ)==SOCKET_ERROR){WSACloseEvent(e);return;}
    p->socket=s;p->incoming=e;
}
static void pacingUnwatch(PadPace *p){
    if(!p->incoming)return;
    WSAEventSelect(p->socket,NULL,0);WSACloseEvent(p->incoming);p->incoming=NULL;
}
static void pacingWait(PadPace *p,uint64_t next,bool live){
    if(p->timer && live){
        uint64_t now=clockUs();
        if(next<=now)return;
        uint64_t left=next-now,cap=p->incoming?4000:1000;
        LARGE_INTEGER due;
        due.QuadPart=-(LONGLONG)(left>cap?cap:left)*10;
        if(SetWaitableTimer(p->timer,&due,0,NULL,NULL,FALSE)){
            HANDLE waits[2]={p->timer,p->incoming};
            DWORD r=WaitForMultipleObjects(p->incoming?2:1,waits,FALSE,p->incoming?5:2);
            if(r==WAIT_OBJECT_0+1){
                WSANETWORKEVENTS events;
                if(WSAEnumNetworkEvents(p->socket,p->incoming,&events)==SOCKET_ERROR)pacingUnwatch(p);
            }
            if(r!=WAIT_FAILED)return;
            pacingUnwatch(p);
        }
    }
    Sleep(1);
}
static void pacingEnd(PadPace *p){pacingUnwatch(p);if(p->timer)CloseHandle(p->timer);}
#else
typedef void *PadPace;
#define pacingBegin(host) NULL
#define pacingWatch(p,s) ((void)(p))
#define pacingWait(t,n,l) Sleep(1)
#define pacingEnd(t) ((void)(t))
#endif
#endif
