_Static_assert(sizeof(XINPUT_GAMEPAD)==sizeof(Pad),"XInput layout");
_Static_assert(offsetof(XINPUT_GAMEPAD,wButtons)==offsetof(Pad,buttons) &&
    offsetof(XINPUT_GAMEPAD,bLeftTrigger)==offsetof(Pad,lt) && offsetof(XINPUT_GAMEPAD,bRightTrigger)==offsetof(Pad,rt) &&
    offsetof(XINPUT_GAMEPAD,sThumbLX)==offsetof(Pad,lx) && offsetof(XINPUT_GAMEPAD,sThumbLY)==offsetof(Pad,ly) &&
    offsetof(XINPUT_GAMEPAD,sThumbRX)==offsetof(Pad,rx) && offsetof(XINPUT_GAMEPAD,sThumbRY)==offsetof(Pad,ry),"Raw axis offsets");
#define VG_OK 0x20000000u
typedef void (CALLBACK *Feedback)(void*,void*,BYTE,BYTE,BYTE,void*);
typedef struct {
    void *client,*target;
    void *(*alloc)(void);
    unsigned (*connect)(void*);
    void (*disconnect)(void*);
    void (*free)(void*);
    void *(*target_x360_alloc)(void);
    unsigned (*target_add)(void*,void*);
    unsigned (*target_remove)(void*,void*);
    void (*target_free)(void*);
    unsigned (*target_x360_update)(void*,void*,Pad);
    unsigned (*target_x360_register_notification)(void*,void*,Feedback,void*);
    void (*target_x360_unregister_notification)(void*);
    bool connected,attached,notifications;
} VG;
static VG vg;
static volatile LONG motors,virtualReady,vgError;
static void CALLBACK feedback(void *a,void *b,BYTE large,BYTE small,BYTE led,void *context) {
    (void)a;(void)b;(void)led;(void)context;
    InterlockedExchange(&motors,(LONG)large+((LONG)small<<8));
}
static HMODULE controllerLib;
static void openVG(void) {
    memset(&vg,0,sizeof(vg));
    if(!HOST || role!=GAMING)return;
    HMODULE h=controllerLib?controllerLib:localLibrary();
    controllerLib=h;vgError=1;
    if(!h) return;
#define GETVG(fn) vg.fn=(__typeof__(vg.fn))(void*)GetProcAddress(h,"vigem_" #fn); if(!vg.fn) return;
    GETVG(alloc) GETVG(connect) GETVG(free) GETVG(disconnect)
    GETVG(target_x360_alloc) GETVG(target_add) GETVG(target_remove) GETVG(target_free)
    GETVG(target_x360_update) GETVG(target_x360_register_notification) GETVG(target_x360_unregister_notification)
#undef GETVG
    vgError=2; vg.client=vg.alloc();
    if(!vg.client || vg.connect(vg.client)!=VG_OK) return;
    vg.connected=true; vgError=3; vg.target=vg.target_x360_alloc();
    if(!vg.target || vg.target_add(vg.client,vg.target)!=VG_OK) return;
    vg.attached=true;
    vg.notifications=vg.target_x360_register_notification(vg.client,vg.target,feedback,NULL)==VG_OK;
    vgError=0; InterlockedExchange(&virtualReady,1);
}
static void submit(Pad p) {
    if(vg.attached) {
        bool ok=vg.target_x360_update(vg.client,vg.target,p)==VG_OK;
        InterlockedExchange(&vgError,ok?0:4);
        InterlockedExchange(&virtualReady,ok);
    }
}
static void closeVG(void) {
    if(vg.attached){
        submit((Pad){0});
        if(vg.notifications) vg.target_x360_unregister_notification(vg.target);
        vg.target_remove(vg.client,vg.target);
    }
    if(vg.target) vg.target_free(vg.target);
    if(vg.connected) vg.disconnect(vg.client);
    if(vg.client) vg.free(vg.client);
    memset(&vg,0,sizeof(vg));InterlockedExchange(&virtualReady,0);InterlockedExchange(&motors,0);
}
static void mouseInput(DWORD flags,int a,int b,int z) {
    INPUT i={0}; i.type=INPUT_MOUSE;
    i.mi.dwFlags=flags; i.mi.dx=a; i.mi.dy=b; i.mi.mouseData=(DWORD)z;
    SendInput(1,&i,sizeof(i));
}
static void media(WORD vk) {
    INPUT key[2]={0};
    key[0].type=key[1].type=INPUT_KEYBOARD;
    key[0].ki.wVk=key[1].ki.wVk=vk;
    key[0].ki.dwFlags=KEYEVENTF_EXTENDEDKEY;
    key[1].ki.dwFlags=KEYEVENTF_EXTENDEDKEY|KEYEVENTF_KEYUP;
    SendInput(2,key,sizeof(INPUT));
}
#include "audio.h"
static bool held;
static void apply(Diff d) {
    if(d.hold!=held){
        mouseInput(d.hold?MOUSEEVENTF_LEFTDOWN:MOUSEEVENTF_LEFTUP,0,0,0); held=d.hold;
    }
    if(d.dx||d.dy) mouseInput(MOUSEEVENTF_MOVE,d.dx,d.dy,0);
    if(d.wheel) mouseInput(MOUSEEVENTF_WHEEL,0,0,d.wheel*WHEEL_DELTA);
    if(!held) for(int i=0;i<d.actions[CLICK];i++){
        mouseInput(MOUSEEVENTF_LEFTDOWN,0,0,0); mouseInput(MOUSEEVENTF_LEFTUP,0,0,0);
    }
    for(int i=0;i<d.actions[RIGHT];i++){
        mouseInput(MOUSEEVENTF_RIGHTDOWN,0,0,0); mouseInput(MOUSEEVENTF_RIGHTUP,0,0,0);
    }
    requestSound(d);
}
static int slot=-1;
static uint64_t nextSearch;
static bool pollPad(Pad *p, uint64_t now) {
    XINPUT_STATE s={0};
    if(slot>=0 && XInputGetState((DWORD)slot,&s)!=ERROR_SUCCESS) slot=-1;
    if(slot<0 && now>=nextSearch) {
        nextSearch=now+700000;
        for(int i=0;i<4;i++) if(XInputGetState(i,&s)==ERROR_SUCCESS){ slot=i; break; }
    }
    if(slot>=0) memcpy(p,&s.Gamepad,sizeof(*p)); else memset(p,0,sizeof(*p));
    return slot>=0;
}
static void vibrate(int a,int b) {
    static int oldSlot=-1, prev=-1;
    int val=a+256*b;
    if(oldSlot!=slot && oldSlot>=0) {XINPUT_VIBRATION zero={0}; XInputSetState(oldSlot,&zero);}
    if(slot>=0 && (prev!=val || slot!=oldSlot)) {
        XINPUT_VIBRATION v={(WORD)(a*257),(WORD)(b*257)};
        XInputSetState(slot,&v);
    }
    oldSlot=slot; prev=val;
}

typedef struct { unsigned gpu,memory; } Util;
typedef struct { uint64_t total,free,used; } GPUMemory;
static uint64_t ft(FILETIME f){return ((uint64_t)f.dwHighDateTime<<32)|f.dwLowDateTime;}
static Sensors readings={255,255,255,255,0,0};
static DWORD WINAPI telemetry(void *arg) {
    (void)arg;
    // Optional NVIDIA Management Library via the display driver. No extra software.
    HMODULE lib=LoadLibraryExW(L"nvml.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
    int (*init)(void)=NULL,(*shutdownGPU)(void)=NULL;
    int (*device)(unsigned,void**)=NULL,(*util)(void*,Util*)=NULL;
    int (*temp)(void*,unsigned,unsigned*)=NULL,(*mem)(void*,GPUMemory*)=NULL;
    void *gpu=NULL; bool started=false;
    if(lib) {
#define NV(f,n) f=(__typeof__(f))(void*)GetProcAddress(lib,"nvml" #n)
        NV(init,Init_v2); NV(shutdownGPU,Shutdown); NV(device,DeviceGetHandleByIndex_v2);
        NV(util,DeviceGetUtilizationRates); NV(temp,DeviceGetTemperature); NV(mem,DeviceGetMemoryInfo);
#undef NV
        if(init && !init()){started=true; if(device && device(0,&gpu)!=0) gpu=NULL;}
    }
    uint64_t oldT=0,oldI=0;int refreshCount=0;
    do{
        if(refreshCount++%5==0)refreshWake();
        Sensors t={255,255,255,255,0,0};
        FILETIME idle,kernel,user;
        if(GetSystemTimes(&idle,&kernel,&user)){
            uint64_t all=ft(kernel)+ft(user),i=ft(idle);
            if(oldT && all>oldT && i>=oldI && i-oldI<=all-oldT)
                t.cpu=(uint8_t)(100-(i-oldI)*100/(all-oldT));
            oldT=all; oldI=i;
        }
        MEMORYSTATUSEX m={0}; m.dwLength=sizeof(m);
        if(GlobalMemoryStatusEx(&m)) t.ram=(uint8_t)m.dwMemoryLoad;
        if(gpu){
            Util load; unsigned deg; GPUMemory mm;
            if(util && !util(gpu,&load) && load.gpu<=100) t.gpu=(uint8_t)load.gpu;
            if(temp && !temp(gpu,0,&deg) && deg<200) t.temp=(uint8_t)deg;
            if(mem && !mem(gpu,&mm) && (mm.total>>20)<65536){
                t.vram=(uint16_t)(mm.used>>20); t.total=(uint16_t)(mm.total>>20);
            }
        }
        EnterCriticalSection(&guard); readings=t; LeaveCriticalSection(&guard);
    }while(WaitForSingleObject(quit,900)==WAIT_TIMEOUT);
    if(started && shutdownGPU) shutdownGPU();
    if(lib) FreeLibrary(lib);
    return 0;
}
