enum { SWITCH_MODE=150, CONFIGURE, CONFIG_DONE, CONFIG_RESET, OPEN_HOME, VIBE_TEST, AUTO_KEYS,
       SHOW_MAP, METER_TOGGLE, FPS_DETAILS, FPS_HELP, PAGE_BACK, STICK_VIEW, VIDEO_TILE, VIDEO_VIEW, VIDEO_START, VIDEO_LOW, VIDEO_BAL, VIDEO_FAST, VIDEO_SCREEN, VIDEO_AUDIO, VIDEO_ALLOW, VIDEO_DENY, VIDEO_CANCEL, VIDEO_REVOKE, VIDEO_RESUME, VIDEO_FIT, VIDEO_STATS, VIDEO_COLOR, VIDEO_PROFILE, VIDEO_HOST_COLOR, VIDEO_FORMAT, VIDEO_HIDE_PANEL, LINK_DETAILS, SLOT=200, BIND=300, SLOTS=9 };
typedef struct {int id;TextId title;} Shortcut;
static const Shortcut availableKeys[]={
    {TAB_PAD,AP_Touchpad},{TAB_KEYS,AP_Keyboard},{TYPE+KC_SWITCH,AP_Windows},
    {TYPE+KC_START,AP_Start},{TYPE+KC_ESCAPE,AP_Escape},{TAB_ACTIONS,AP_Actions},
    {LOCK,AP_Lock},{DARK,AP_Dim},{TAB_OPTIONS,AP_Options},
    {TYPE+KC_DESKTOP,AP_ShowDesktop},{TYPE+KC_FULLSCREEN,AP_Fullscreen},{TYPE+KC_PROJECT,AP_Display},
    {TYPE+KC_GAMEBAR,AP_GameBar},{TYPE+KC_F11,AP_F11},{TYPE+KC_TAB,AP_Tab},
    {TYPE+KC_RETURN,AP_Enter},{TYPE+KC_DELETE,AP_Delete},{TYPE+KC_SPACE,AP_Space},
    {TYPE+KC_PLAY,AP_TogglePlayback},{TYPE+KC_PREVIOUS,AP_Previous},{TYPE+KC_NEXT,AP_Next},
    {TYPE+KC_ALL,AP_SelectAll},{TYPE+KC_COPY,AP_Copy},{TYPE+KC_PASTE,AP_Paste},
    {TYPE+KC_UNDO,AP_Undo},{SCROLLUP,AP_ScrollUp},{SCROLLDOWN,AP_ScrollDown},
    {SLEEP_PC,AP_Sleep},{SHOW_MAP,AP_Bindings},{FPS_DETAILS,AP_FPSInfo},
    {CLOSE_ACTIVE,AP_AltF4},{VIDEO_TILE,AP_TakePicture}
};
static int bindings[SLOTS]={0,1,2,3,4,5,6,7,8};
static int editSlot=-1;
static bool autoOpened,wasText;
static bool fpsHelp;
#include "navigation.h"
static uint64_t testNotice;
static const wchar_t *slotTitle(int k){
    const Shortcut *s=availableKeys+bindings[k];
    if(s->id==LOCK && locked)return tr(AP_Unlock);
    return tr(s->title);
}
static void compactButton(int id,int x,int y,int w,int h,const wchar_t *s,bool active,int size){
    unsigned bg=id && down==id?ICE:active?JADE:id?KEY:PLATE;
    box(x,y,w,h,12,bg);
    label(x+3,y,w-6,h,size,600,active||(id && down==id)?INK:id?WHITE:DIM,1,s);
    if(id)zone(x,y,w,h,id);
}
static const wchar_t *closeHint(int status){
    switch(status){
    case CW_UNSUPPORTED:return tr(AP_CloseUpdate);
    case CW_SENT:return tr(AP_CloseSent);
    case CW_NO_TARGET:return tr(AP_CloseNoTarget);
    case CW_SWITCHING:return tr(AP_CloseAfterSwitch);
    case CW_FAILED:return tr(AP_CloseBlocked);
    default:return NULL;
    }
}
static void nav(Status v){
    nbox=0;box(0,0,1280,720,0,INK);
    bool desk=desktopMode || v.touchOnly;
    unsigned color=(v.padOK && v.found)||v.touchOnly?JADE:WARN;
    box(19,22,10,10,5,color);
    label(37,12,127,28,17,600,WHITE,0,peerName[0]?peerName:L"Laptop");
    label(19,37,144,28,18,600,JADE,0,batteryLabel);
    zone(14,9,147,60,OPEN_HOME);
    for(int i=0;i<SLOTS;i++){
        int id=availableKeys[bindings[i]].id;
        bool active=editSlot>=0?i==editSlot:(id==page || (id==VIDEO_TILE && page==VIDEO_VIEW) || (id==LOCK && locked));
        const wchar_t *title=slotTitle(i);
        if(id==CLOSE_ACTIVE && editSlot<0){
            switch(v.closeState){
            case CW_SENT:title=tr(AP_CloseDoneShort);active=true;break;
            case CW_NO_TARGET:title=tr(AP_CloseIdleShort);break;
            case CW_SWITCHING:title=tr(AP_CloseRetryShort);break;
            case CW_FAILED:title=tr(AP_CloseFailShort);break;
            case CW_UNSUPPORTED:title=L"PC → 1.10";break;
            }
        }
        compactButton(SLOT+i,166+i*122,12,115,54,title,active,20);
    }
    wchar_t text[64];
    button(locked?0:TAP,18,624,234,82,tr(AP_LeftClick),0);
    button(locked?0:SECONDARY,262,624,234,82,tr(AP_RightClick),0);
    button(MINUS,508,624,102,82,L"−",0);
    if(v.muted)wcscpy(text,tr(AP_Unmute));
    else if(v.volume<=100)swprintf(text,64,tr(AP_Volume),v.volume);
    else wcscpy(text,tr(AP_Mute));
    button(SILENCE,620,624,200,82,text,v.muted?3:2);
    button(PLUS,830,624,102,82,L"+",0);
    if(!v.muted && v.volume<=100){
        box(643,691,154,4,2,EDGE);
        if(v.volume>0)box(643,691,max(2,154*v.volume/100),4,2,JADE);
    }
    int id=v.touchOnly?SHOW_MAP:SWITCH_MODE;
    box(944,624,318,82,15,down==id?WHITE:desk?ICE:JADE);
    label(950,627,306,43,27,700,INK,1,desk?L"Desktop":L"Gamepad");
    label(950,666,306,32,18,600,INK,1,v.touchOnly?tr(AP_ButtonMap):desk?tr(AP_ToGamepad):tr(AP_ToDesktop));
    zone(944,624,318,82,id);
}
static void metric(int i,const wchar_t *name,const wchar_t *val,unsigned col,int fill){
    int w=page==TAB_PAD?148:170,x=18+(w+9)*i;
    box(x,78,w,74,13,PLATE);
    label(x+11,81,w-20,25,16,600,DIM,0,name);
    label(x+11,103,w-20,40,w<160?26:29,650,col,0,val);
    if(fill>=0 && fill<=100){
        box(x+11,144,w-22,3,1,EDGE);
        if(fill)box(x+11,144,max(2,(w-22)*fill/100),3,1,col);
    }
}
static void pct(int i,const wchar_t *name,int val,unsigned col) {
    wchar_t s[24]=L"—";if(val<=100)swprintf(s,24,tr(AP_Percent),val);
    metric(i,name,s,col,val);
}
static void fpsTile(const Status *v){
    wchar_t s[96]=L"—";
    if(v->fps>0 && v->pmState==FPS_READY)swprintf(s,96,L"%d",v->fps);
    else if(v->pmState==FPS_GRANT)wcscpy(s,tr(AP_Grant));
    else if(v->pmState==FPS_ERROR)wcscpy(s,tr(AP_Check));
    else if(v->pmState==FPS_OFF)wcscpy(s,tr(AP_Off));
    else if(v->pmState==FPS_START)wcscpy(s,L"…");
    metric(0,page==FPS_DETAILS?L"‹  FPS · APP":L"FPS · APP   ›",s,v->pmState==FPS_GRANT || v->pmState==FPS_ERROR?WARN:JADE,-1);
    zone(18,78,page==TAB_PAD?148:170,74,FPS_DETAILS);
}
#include "video_layout.h"
#include "link_panel.h"
static void panel(Status v){
    wchar_t s[96];
    bool desk=desktopMode || v.touchOnly;
    fpsTile(&v);
    pct(1,L"GPU",v.stats.gpu,JADE);
    wcscpy(s,L"—");if(v.stats.temp<200)swprintf(s,96,L"%d °C",(int)v.stats.temp);
    metric(2,tr(AP_GpuTemp),s,v.stats.temp>=85 && v.stats.temp<200?WARN:WHITE,-1);
    wcscpy(s,L"—");if(v.stats.total)swprintf(s,96,L"%.1f GiB",v.stats.vram/1024.0);
    localDecimal(s);
    metric(3,L"VRAM",s,WHITE,v.stats.total?100*v.stats.vram/v.stats.total:-1);
    pct(4,L"CPU",v.stats.cpu,ICE);pct(5,L"RAM",v.stats.ram,ICE);
    pingTile(&v,false);
    videoTile(1117,78,145,74);
    box(18,164,1244,446,19,locked?KEY:RGB(23,32,45));
    for(int i=0;i<32;i++)for(int j=0;j<11;j++){
        if(i>29 || (j>=3 && j<=7 && i>2 && i<29))continue;
        box(34+39*i,190+j*39,3,3,1,RGB(53,66,85));
    }
    const wchar_t *note=v.blocked?tr(AP_InputBlocked):!v.found && !v.touchOnly?tr(AP_PadMissing):
        !v.padOK && !v.touchOnly?tr(AP_DriverMissing):!savedOK?tr(AP_TemporaryPairing):NULL;
    label(79,326,1122,57,32,600,locked?WARN:WHITE,1,locked?tr(AP_PadLocked):down==SCROLL_RAIL?tr(AP_MiniScroll):drag?tr(AP_Drag):tr(AP_Touchpad));
    label(60,384,1160,40,22,400,DIM,1,locked?tr(AP_TapUnlock):tr(AP_TouchHint));
    if(note || desk)label(60,425,1160,35,20,600,note?WARN:ICE,1,note?note:tr(AP_SticksHint));
    if(!locked){
        zone(18,164,1170,recovery.due?346:446,SURFACE);
        drawRail(1188,175,62,recovery.due?324:424,lastY);
        if(down==SURFACE)box(lastX-12,lastY-12,24,24,12,drag?WARN:JADE);
    }else zone(392,319,496,120,LOCK);
    if(recovery.due){
        wchar_t msg[104];
        if(recovery.seconds && recovery.tried)swprintf(msg,104,tr(AP_StreamCountdown),recovery.seconds);
        else wcscpy(msg,tr(AP_StreamAgain));
        box(18,510,1244,100,16,PLATE);
        label(39,516,586,42,23,650,recovery.tried?WARN:JADE,0,tr(recovery.tried?AP_StreamBreak:AP_Applying));
        label(39,554,586,41,20,500,WHITE,0,msg);
        compactButton(VIDEO_CANCEL,634,520,289,80,tr(AP_StreamStop),false,23);
        compactButton(VIDEO_START,934,520,316,80,tr(AP_StreamRetry),true,23);
    }
}
static void configureBar(void){
    wchar_t s[100];swprintf(s,100,tr(AP_ShortcutHeading),editSlot+1,slotTitle(editSlot));
    label(24,79,621,52,29,650,WHITE,0,s);
    label(24,142,608,67,20,400,DIM,0,tr(AP_ShortcutHint));
    compactButton(CONFIG_DONE,646,142,303,67,tr(AP_Back),false,21);
    compactButton(CONFIG_RESET,960,142,302,67,tr(AP_Reset),false,20);
    compactButton(CONFIG_DONE,1036,80,226,53,tr(AP_Done),true,21);
    for(int i=0;i<COUNT(availableKeys);i++){
        const int row=i<24?i/6:4,cols=row<4?6:COUNT(availableKeys)-24;
        int col=i-row*6,x=18+1254*col/cols,w=1254*(col+1)/cols-1254*col/cols-10;
        compactButton(BIND+i,x,216+77*row,w,69,tr(availableKeys[i].title),bindings[editSlot]==i,row<4?22:i==31?16:19);
    }
}
static void explainMode(Status v){
    label(36,88,780,49,32,650,WHITE,0,tr(AP_DesktopControls));
    label(36,139,1120,34,21,400,DIM,0,v.touchOnly?tr(AP_RemoteAlways):tr(AP_ModeHint));
    const wchar_t *names[]={tr(AP_RightStick),tr(AP_LeftStick),L"RB",L"RT",L"A / B",tr(AP_DPad),L"LB / LT",L"X",L"Y",tr(AP_ViewMenu)};
    const wchar_t *what[]={tr(AP_StickMouse),tr(AP_StickScroll),tr(AP_DragMouse),tr(AP_RightClick),L"Enter / Esc",tr(AP_Arrows),tr(AP_Tabs),tr(AP_ShowKeyboard),tr(AP_CycleWindows),tr(AP_StartOrDesktop)};
    for(int i=0;i<10;i++){
        int x=34+i%2*614,y=189+i/2*83;
        box(x,y,599,73,11,PLATE);
        label(x+15,y,160,73,21,600,ICE,0,names[i]);
        label(x+175,y,417,73,21,500,WHITE,0,what[i]);
    }
    button(PAGE_BACK,1025,84,220,53,tr(AP_Back),2);
    if(fromOptions())zone(960,142,302,67,PAGE_BACK);
}
#include "charts.h"
#include "stickview.h"
static void options(Status v) {
    wchar_t s[160];swprintf(s,160,tr(AP_LinkStats),v.hz,v.rtt,peerName);localDecimal(s);
    compactButton(LINK_DETAILS,18,80,460,48,s,false,20);
    bool available=v.radioOK&&radio&&knownRadio;
    compactButton(UI_LANGUAGE,489,80,197,48,languageButton(),false,20);
    compactButton(STEAM_ADD,698,80,293,48,tr(AP_AddToSteam),false,20);
    compactButton(PAGE_BACK,1002,80,260,48,tr(AP_Back),false,20);
    compactButton(WIFI,18,142,303,67,tr(AP_Wifi),!v.bt,22);
    compactButton(available?BT:0,332,142,303,67,available?L"Bluetooth":tr(AP_BluetoothOff),v.bt,22);
    compactButton(CONFIGURE,646,142,303,67,tr(AP_EditBar),false,22);
    compactButton(SHOW_MAP,960,142,302,67,tr(AP_DesktopMap),false,22);
    small(23,223,615,tr(AP_OptionsHint));
    compactButton(VIDEO_VIEW,646,216,303,48,tr(AP_StreamSettings),false,21);
    compactButton(STICK_VIEW,960,216,302,48,tr(AP_StickButton),false,21);
    const wchar_t *rate[]={tr(AP_Slow),L"Normal",tr(AP_Fast)};
    const wchar_t *darkAfter[]={tr(AP_Manual),tr(AP_OneMinute),tr(AP_FiveMinutes)};
    small(23,261,283,tr(AP_PointerSpeed));small(337,261,286,tr(AP_Rumble));small(651,261,284,tr(AP_DimDisplay));small(965,261,284,tr(AP_AutoKeys));
    button(SENS,18,298,303,71,rate[gain],0);
    button(v.rumble?VIBE:0,332,298,303,71,!v.rumble?tr(AP_Unavailable):haptics?tr(AP_On):tr(AP_Off),v.rumble&&haptics?2:0);
    button(SLEEP_MODE,646,298,303,71,darkAfter[dimMode],0);
    button(AUTO_KEYS,960,298,302,71,autoKeyboard?tr(AP_On):tr(AP_Off),autoKeyboard?2:0);
    compactButton(CHANGE_PC,18,383,303,73,profile?tr(AP_LaptopOne):tr(AP_LaptopTwo),false,22);
    compactButton(v.found?VIBE_TEST:0,332,383,303,73,!v.found?tr(AP_NoGamepad):testNotice?tr(AP_RumbleTest):tr(AP_TestRumble),testNotice!=0,22);
    compactButton(FPS_DETAILS,646,383,303,73,tr(AP_FPSInfo),false,22);
    compactButton(LOCK,960,383,302,73,locked?tr(AP_UnlockPad):tr(AP_LockPad),locked,22);
    small(23,469,1237,available?tr(AP_BluetoothHint):tr(AP_WifiHint));
    button(STOP,18,523,407,79,tr(AP_Disconnect),0);
    button(MODE,437,523,407,79,tr(AP_ChangeRole),0);
    button(WINDOW_EXIT,856,523,406,79,tr(AP_Quit),0);
}
