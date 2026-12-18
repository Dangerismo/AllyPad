// Layout uses 1280 x 720 logical units. All buttons share geometry with hit testing.
#define INK RGB(11,15,23)
#define PLATE RGB(22,29,42)
#define KEY RGB(35,45,63)
#define EDGE RGB(50,63,82)
#define WHITE RGB(240,246,255)
#define DIM RGB(155,173,196)
#define JADE RGB(87,239,183)
#define ICE RGB(123,185,255)
#define WARN RGB(255,185,98)
#define RED RGB(255,125,124)

enum { WINDOW_EXIT=1, STOP, ACCEPT, DRIVER, SKIP, MINIMIZE, FORGET, RESUME,
       TAP, SECONDARY, SCROLLUP, SCROLLDOWN, PLUS, MINUS, SILENCE, SURFACE, LOCK, VIBE, SENS,
       WIFI, BT, SHIFT, SYMBOLS, DARK, SLEEP_MODE, WAKE, HIDE, REFRESH, INSTALL, ACCEPT_FORGET, BACK, MODE, PICK_ALLY, PICK_GAME, PICK_CONTROL, INFO, CHANGE_PC, SLEEP_PC, DO_SLEEP, WAKE_PC, STEAM_ADD, UI_LANGUAGE, KEY_LAYOUT, CLOSE_ACTIVE, SCROLL_RAIL,
       TAB_PAD=60, TAB_KEYS, TAB_ACTIONS, TAB_OPTIONS, TARGET=100, TYPE=1000 };
typedef struct {int x,y,w,h,id;} Box;
static Box boxes[132]; static int nbox;
static int down,downX,downY,lastX,lastY;
static uint64_t downAt;
static bool moved,drag,locked;
static int hit(int x,int y){
    for(int i=nbox-1;i>=0;i--){
        Box b=boxes[i];
        if(x>=b.x && x<b.x+b.w && y>=b.y && y<b.y+b.h) return b.id;
    }
    return 0;
}
static void zone(int x,int y,int w,int h,int id) {
    if(nbox<COUNT(boxes)) boxes[nbox++]=(Box){x,y,w,h,id};
}
static void button(int id,int x,int y,int w,int h,const wchar_t *txt,int mode) {
    unsigned bg=mode==1?JADE:mode==2?RGB(31,67,65):KEY;
    unsigned fg=mode==1?INK:mode==2?JADE:mode==3?WARN:mode==4?RED:WHITE;
    if(id==down && down) {bg=ICE;fg=INK;}
    box(x,y,w,h,14,bg);
    label(x+6,y,w-12,h,h<60?21:25,600,fg,1,txt);
    if(id) zone(x,y,w,h,id);
}
// A gesture belongs to the zone where it began, even if a thumb slips across
// the edge. Capture residual motion so short updates still scroll smoothly.
typedef struct {int base,origin,step,first,last;bool moved;} PadRail;
static PadRail railBegin(int y,int top,int height,bool mini){
    return (PadRail){.base=y,.origin=y,.step=mini?15:21,.first=top+44,.last=top+height-44};
}
static int railWheel(PadRail *r,int y,bool end){
    if(abs(y-r->origin)>5)r->moved=true;
    int units=(r->base-y)/r->step;
    r->base-=units*r->step;
    if(end && !r->moved)return r->origin<r->first?1:r->origin>=r->last?-1:0;
    return units;
}
static void drawRail(int x,int y,int w,int h,int pos){
    bool active=down==SCROLL_RAIL;
    unsigned tint=active?JADE:ICE;
    box(x,y,w,h,13,active?RGB(25,65,66):RGB(30,43,60));
    label(x,y,w,42,24,600,tint,1,L"↑");
    label(x,y+h-42,w,42,24,600,tint,1,L"↓");
    box(x+w/2-2,y+44,4,h-88,2,EDGE);
    int thumb=active?max(y+55,min(y+h-55,pos)):y+h/2;
    box(x+w/2-4,thumb-13,8,26,4,tint);
    zone(x,y,w,h,SCROLL_RAIL);
}
static void small(int x,int y,int w,const wchar_t *txt){ label(x,y,w,30,19,600,DIM,0,txt); }
static void heading(const wchar_t *title,const wchar_t *sub) {
    label(44,110,1190,68,49,700,WHITE,0,title);
    label(46,180,1188,40,25,400,DIM,0,sub);
}
static void logo(const wchar_t *badge,unsigned color) {
    nbox=0;
    box(0,0,1280,720,0,INK);
    if(!askSleep)label(44,21,348,57,23,600,WHITE,0,role==CHOOSE?tr(AP_SetupBadge):HOST?L"Laptop   /   1.10":L"Ally   /   1.10");
    if(!badge)return;
    if(role==HANDHELD && !askSleep && !askForget)
        button(STEAM_ADD,248,20,251,57,tr(AP_AddToSteam),2);
    if(!askSleep)label(524,20,365,60,21,600,color,2,badge);
    if(!askSleep){
        button(UI_LANGUAGE,906,22,177,56,languageButton(),2);
        button(WINDOW_EXIT,1098,22,140,56,tr(AP_Quit),0);
    }
    box(44,96,1192,2,0,PLATE);
}
static void stick(int x,int y,int a,int b,bool pressed) {
    box(x-58,y-58,116,116,58,EDGE);
    box(x-55,y-55,110,110,55,INK);
    box(x-50,y-1,100,2,0,KEY); box(x-1,y-50,2,100,0,KEY);
    box(x-12+a*43/32768,y-12-b*43/32768,24,24,12,pressed?WARN:JADE);
}
static void keyButton(int key,int x,int y,int w,int h,const wchar_t *txt,int mode){
    button(TYPE+key,x,y,w,h,txt,mode);
}
#include "dashboard.h"
static void keyRow(const wchar_t *text,int x,int y,int w,int h) {
    int count=(int)wcslen(text);
    for(int i=0;i<count;i++){
        wchar_t key[2]={text[i],0};
        int a=x+w*i/count,b=x+w*(i+1)/count;
        keyButton((uint16_t)text[i],a,y,b-a-8,h,key,0);
    }
}
// Group the keys in blocks of four, with the same order on both surfaces.
static void functionRow(bool ready,int x,int y,int width,int h){
    if(!ready){
        box(x,y,width,h,12,PLATE);
        label(x+12,y,width-24,h,21,600,WARN,1,tr(AP_FnUpdate));return;
    }
    const int block=(width-32)/3;
    for(int i=0;i<12;i++){
        int origin=x+(block+16)*(i/4),j=i%4;
        int from=origin+(block+6)*j/4,to=origin+(block+6)*(j+1)/4-6;
        int id=TYPE+functionCode((unsigned)i+1);
        wchar_t title[6];swprintf(title,6,L"F%d",i+1);
        box(from,y,to-from,h,12,down==id?JADE:RGB(29,48,70));
        label(from,y,to-from,h,23,650,down==id?INK:ICE,1,title);
        zone(from,y,to-from,h,id);
    }
}
static void keyboard(bool canFn){
    functionRow(canFn,44,77,1192,61);
    static const int topKeys[]={KC_ESCAPE,KC_TAB,KC_ALL,KC_COPY,KC_PASTE,KC_UNDO,KC_LEFT,KC_RIGHT,KC_UP,KC_DOWN};
    const wchar_t *names[]={tr(AP_Escape),tr(AP_Tab),tr(AP_SelectAll),tr(AP_Copy),tr(AP_Paste),tr(AP_Undo),L"←",L"→",L"↑",L"↓"};
    for(int i=0;i<10;i++)keyButton(topKeys[i],44+120*i,146,112,59,names[i],2);
    keyRow(symbols?(keyboardEnglish?L"!@#$%^&*()":L"!§$%&/()=?"):L"1234567890",44,213,1000,70);
    keyButton(KC_BACK,1044,213,192,70,tr(AP_Backspace),0);
    if(symbols){
        keyRow(keyboardEnglish?L"~\x0060-_=+[]{}|":L"@€£¥#*+~|^°",44,291,1200,70);
        keyRow(keyboardEnglish?L"\\:;\"'<>,.?/":L"<>[]{}\\:;_\"'",44,369,1200,70);
        keyRow(keyboardEnglish?L"€£¥°§äöüß":L"!-+/.,?=§ß\x0060",44,447,1200,70);
    }else{
        const wchar_t *row1=keyboardEnglish?(shifted?L"QWERTYUIOP":L"qwertyuiop"):(shifted?L"QWERTZUIOPÜ":L"qwertzuiopü");
        const wchar_t *row2=keyboardEnglish?(shifted?L"ASDFGHJKL\"":L"asdfghjkl'"):(shifted?L"ASDFGHJKLÖÄ":L"asdfghjklöä");
        const wchar_t *row3=keyboardEnglish?(shifted?L"ZXCVBNM<>?":L"zxcvbnm,./"):(shifted?L"YXCVBNM;:_ẞ":L"yxcvbnm,.-ß");
        keyRow(row1,44,291,1200,70);keyRow(row2,44,369,1200,70);
        button(SHIFT,44,447,153,70,L"Shift",shifted?1:0);
        keyRow(row3,205,447,1039,70);
    }
    button(SYMBOLS,44,528,170,79,symbols?L"ABC":L"123 / #",2);
    keyButton('@',224,528,88,79,L"@",0);
    keyButton(KC_SPACE,322,528,401,79,tr(AP_Space),0);
    button(KEY_LAYOUT,733,528,184,79,keyboardEnglish?L"QWERTY":L"QWERTZ",2);
    keyButton(KC_RETURN,927,528,309,79,tr(AP_Enter),1);
}
static void actions(Status v) {
    const struct {int key;const wchar_t *name,*hint;} list[]={
        {KC_START,tr(AP_StartMenu),L"Windows"},{KC_SWITCH,tr(AP_SwitchWindows),tr(AP_KeepTapping)},
        {KC_DESKTOP,L"Desktop",tr(AP_ShowDesktop)},{KC_FULLSCREEN,tr(AP_Fullscreen),L"Alt + Enter"},
        {KC_PROJECT,tr(AP_SelectDisplay),L"Win + P"},{KC_GAMEBAR,tr(AP_GameBar),L"Win + G"},
        {0,tr(AP_Sleep),L"Laptop"},{KC_ESCAPE,tr(AP_Back),tr(AP_Escape)},
        {KC_PREVIOUS,tr(AP_PreviousTrack),tr(AP_Media)},{KC_PLAY,L"Play / Pause",tr(AP_Media)},
        {KC_NEXT,tr(AP_NextTrack),tr(AP_Media)},{KC_RETURN,tr(AP_Confirm),tr(AP_Enter)}
    };
    for(int i=0;i<COUNT(list);i++){
        int x=44+(i%4)*301,y=117+(i/4)*133,id=list[i].key?TYPE+list[i].key:SLEEP_PC;
        box(x,y,289,121,15,down==id?EDGE:PLATE);
        label(x+17,y+14,260,34,19,600,i<4?JADE:ICE,0,list[i].hint);
        label(x+17,y+48,260,58,25,600,WHITE,0,list[i].name);
        zone(x,y,289,121,id);
    }
    const int keys2[]={KC_TAB,KC_LEFT,KC_RIGHT,KC_UP,KC_DOWN,KC_DELETE};
    const wchar_t *text[]={tr(AP_Tab),L"←",L"→",L"↑",L"↓",tr(AP_Delete)};
    for(int i=0;i<6;i++)keyButton(keys2[i],44+150*i,520,137,86,text[i],0);
    // Click on release, never on touch-down. Sliding out cancels the command.
    const wchar_t *hint=closeHint(v.closeState);
    unsigned accent=v.closeState==CW_SENT?JADE:v.closeState==CW_READY?RED:WARN;
    box(947,520,289,86,15,down==CLOSE_ACTIVE?EDGE:RGB(53,34,45));
    label(953,526,277,28,18,600,accent,1,hint?hint:L"Alt + F4");
    label(953,552,277,45,24,600,WHITE,1,tr(AP_CloseWindow));
    zone(947,520,289,86,CLOSE_ACTIVE);
}
static void meterControls(void){
    if(role!=GAMING)return;
    const wchar_t *title=meterState==FPS_READY?tr(AP_StopFPS):meterState==FPS_GRANT?tr(AP_AllowFPS):
        meterState==FPS_ERROR?tr(AP_RetryFPS):meterState==FPS_START?tr(AP_StartingFPS):tr(AP_StartFPS);
    button(meterState==FPS_START?0:METER_TOGGLE,277,19,238,58,title,meterState==FPS_READY?2:meterState==FPS_GRANT?3:0);
}
static void desktopLive(Status v){
    wchar_t line[90];
    swprintf(line,90,tr(AP_HostLink),v.bt?L"Bluetooth":tr(AP_Wifi),v.hz);
    logo(line,JADE);meterControls();
    if(role==CONTROL){
        heading(tr(AP_RemoteConnected),tr(AP_RemoteConnectedHint));
        box(44,250,1192,207,18,PLATE);
        small(75,278,980,tr(AP_PairedDevice));
        label(75,312,1100,70,44,600,WHITE,0,peerName);
        small(75,389,1110,tr(AP_RemoteScope));
        button(MINIMIZE,44,504,395,76,tr(AP_Minimize),2);
        button(MODE,453,504,382,76,tr(AP_ChangeMode),0);
        button(STOP,849,504,387,76,L"Pause",4);
        small(44,622,1180,savedOK?tr(AP_PauseToUnpair):tr(AP_SessionPairing));
        return;
    }
    const wchar_t *title=!v.fg?tr(AP_InBackground):!v.found?tr(AP_NoController):v.desktop?tr(AP_DesktopActive):v.padOK?tr(AP_ReadyToPlay):tr(AP_TouchActive);
    heading(title,!v.found?tr(AP_GamepadHint):v.desktop?tr(AP_DesktopHint):v.padOK?tr(AP_PlayHint):tr(AP_VirtualMissing));
    box(44,241,1192,275,18,PLATE);
    Pad p=v.pad;stick(166,349,p.lx,p.ly,p.buttons&64);stick(335,349,p.rx,p.ry,p.buttons&128);
    for(int i=0;i<2;i++){
        int val=i?p.rt:p.lt;int x=98+i*169;
        box(x,441,136,9,4,EDGE);if(val)box(x,441,136*val/255,9,4,JADE);
        swprintf(line,90,L"%ls   %d",i?L"RT":L"LT",val);
        label(x,458,136,34,21,600,DIM,1,line);
    }
    const wchar_t *names[]={L"A",L"B",L"X",L"Y",L"LB",L"RB",L"↑",L"↓",L"←",L"→",L"View",tr(AP_Menu)};
    const unsigned masks[]={4096,8192,16384,32768,256,512,1,2,4,8,32,16};
    for(int i=0;i<12;i++){
        int x=467+i%6*122,y=283+i/6*104;bool on=(p.buttons&masks[i])!=0;
        box(x,y,106,88,14,on?JADE:KEY);label(x,y,106,88,24,600,on?INK:WHITE,1,names[i]);
    }
    button(v.padOK?MINIMIZE:DRIVER,44,547,476,79,v.padOK?tr(AP_Background):tr(AP_SetupController),1);
    button(MODE,534,547,344,79,tr(AP_ChangeMode),0);
    button(STOP,892,547,344,79,L"Pause",4);
    if(videoAllowed)compactButton(VIDEO_REVOKE,904,638,332,60,tr(AP_StreamRemove),false,20);
    if(videoLocalError==RE_RESTORE)label(44,641,843,50,18,600,WARN,0,tr(AP_ScreenRestoreWarn));
    else small(44,651,videoAllowed?843:1188,meterState==FPS_GRANT?tr(AP_OptionalFPS):savedOK?tr(AP_PauseHint):tr(AP_SessionUnsaved));
}
static void setupView(void){
    logo(tr(AP_FirstSetup),ICE);
    heading(tr(AP_SetupXbox),tr(AP_SetupXboxHint));
    box(44,249,1192,215,22,PLATE);
    label(76,272,1128,47,30,600,WHITE,0,tr(AP_DriverLabel));
    label(76,332,1128,36,23,400,DIM,0,tr(AP_DriverDownload));
    label(76,378,1128,36,23,400,WARN,0,tr(AP_DriverArchived));
    if(setupThread || waitingInstall){
        const wchar_t *names[]={tr(AP_Preparing),tr(AP_Downloading),tr(AP_Verifying),tr(AP_AwaitingAdmin),tr(AP_Installing)};
        button(0,44,505,1192,91,names[progress<0||progress>4?0:progress],2);
    }else{
        button(INSTALL,44,505,609,91,tr(AP_InstallDriver),1);
        button(SKIP,670,505,566,91,tr(AP_RemoteOnly),0);
    }
    label(44,618,1192,59,22,500,installInfo?WARN:DIM,0,installInfo?tr(installInfo):tr(AP_ReceiverHint));
}
static void chooseView(void){
    logo(tr(AP_OneTimeSetup),ICE);
    heading(tr(AP_ChooseRole),tr(AP_ChooseRoleHint));
    const wchar_t *titles[]={L"Ally",L"Laptop",L"Laptop"};
    const wchar_t *kind[]={tr(AP_HandheldRole),L"GAMING",tr(AP_RemoteRole)};
    const wchar_t *rowA[]={tr(AP_HandheldLine1),tr(AP_GamingLine1),tr(AP_RemoteLine1)};
    const wchar_t *rowB[]={tr(AP_HandheldLine2),tr(AP_GamingLine2),tr(AP_RemoteLine2)};
    int ids[]={PICK_ALLY,PICK_GAME,PICK_CONTROL};
    for(int i=0;i<3;i++){
        int x=44+i*402;
        box(x,249,388,323,20,down==ids[i]?EDGE:PLATE);
        label(x+26,276,345,38,19,600,i==0?JADE:ICE,0,kind[i]);
        label(x+24,319,350,68,46,700,WHITE,0,titles[i]);
        label(x+26,393,343,37,23,400,DIM,0,rowA[i]);
        label(x+26,428,343,37,23,400,DIM,0,rowB[i]);
        label(x+26,495,345,47,24,600,JADE,0,tr(AP_Choose));
        zone(x,249,388,323,ids[i]);
    }
    small(44,624,919,tr(AP_SetupNote));
    button(INFO,1018,608,218,61,tr(AP_Licenses),0);
}
static void layout(Status v) {
    if(role==CHOOSE){chooseView();return;}
    if(HOST && videoPrompt){requestScreen();return;}
    if(videoActive){connectionView(v);return;}
    if(dark && !HOST && running && v.online){
        nbox=0;box(0,0,1280,720,0,0);zone(0,0,1280,720,WAKE);return;
    }
    if(askSleep && running && v.online){
        logo(tr(AP_Sleep),WARN);
        label(22,12,134,54,22,600,WARN,0,tr(AP_Sleep));
        heading(tr(AP_SleepQuestion),tr(AP_SleepConsequence));
        box(44,258,1192,147,18,PLATE);
        label(76,272,1126,55,26,600,WARN,0,tr(AP_WakeSupport));
        label(76,335,1126,46,22,400,DIM,0,tr(AP_LocalUnlock));
        if(page==TAB_ACTIONS)zone(646,250,289,121,BACK);
        for(int i=0;i<SLOTS;i++)if(availableKeys[bindings[i]].id==SLEEP_PC)
            button(BACK,166+i*122,12,115,54,tr(AP_Back),2);
        button(BACK,44,478,574,92,tr(AP_Back),0);button(DO_SLEEP,638,478,598,92,tr(AP_ConfirmSleep),3);return;
    }
    if(askForget){
        logo(tr(AP_Pairing),WARN);
        heading(tr(AP_ForgetQuestion),tr(AP_ForgetConsequence));
        label(44,272,1190,65,25,400,WHITE,0,tr(AP_ForgetHint));
        button(BACK,44,431,578,84,tr(AP_Back),1);button(ACCEPT_FORGET,638,431,598,84,tr(AP_Forget),4);
        return;
    }
    if(HOST && (needSetup || setupThread || waitingInstall)){setupView();return;}
    if(paused || cancel){
        logo(tr(AP_Paused),WARN);
        heading(cancel?tr(AP_Disconnecting):tr(AP_ConnectionPaused),tr(AP_NoInput));
        if(!cancel)button(RESUME,44,401,560,88,tr(AP_Resume),1);
        if(!cancel)button(MODE,44,515,560,82,tr(AP_ChangeMode),0);
        if(!cancel && !HOST)button(CHANGE_PC,661,515,575,82,profile?tr(AP_LaptopOne):tr(AP_LaptopTwo),2);
        if(known && !cancel)button(FORGET,661,401,575,88,tr(AP_Unpair),0);
        return;
    }
    if(running && v.phase==LIVE && v.online){
        if(HOST){desktopLive(v);return;}
        nav(v);
        if(powerNotice){
            label(44,233,1192,92,38,600,v.power==2?WARN:JADE,1,v.power==2?tr(AP_SleepDenied):tr(AP_SleepRequested));
            return;
        }
        if(editSlot>=0)configureBar();
        else if(page==SHOW_MAP)explainMode(v);
        else if(page==STICK_VIEW)stickReadout(v);
        else if(page==VIDEO_VIEW)streamSetup(v);
        else if(page==FPS_DETAILS)explainFPS(v);
        else if(page==LINK_DETAILS) linkDetails(&v);
        else if(page==TAB_KEYS) keyboard(v.fnOK);
        else if(page==TAB_ACTIONS) actions(v);
        else if(page==TAB_OPTIONS) options(v);
        else panel(v);
        return;
    }
    if(running && v.phase==COMPARE){
        logo(tr(AP_FirstPair),ICE);
        heading(tr(AP_CodesMatch),tr(AP_CodesHint));
        box(44,248,1192,197,18,PLATE);
        wchar_t line[90];swprintf(line,90,L"%04u  %04u",v.code/10000,v.code%10000);
        label(44,248,1192,191,104,600,JADE,1,line);
        button(confirm?0:ACCEPT,44,479,764,86,confirm?tr(AP_Approved):tr(AP_PairSave),confirm?2:1);
        button(STOP,824,479,412,86,tr(AP_Cancel),4);
        small(44,592,1170,v.otherOK?tr(AP_PeerApproved):tr(AP_AutoReconnect));
        return;
    }
    if(HOST){
        logo(virtualReady?tr(AP_XboxReady):tr(AP_PadKeyboard),virtualReady?JADE:ICE);meterControls();
        heading(known?tr(AP_WaitAlly):tr(AP_PairReady),known?tr(AP_OpenAlly):tr(AP_PickLaptop));
        box(44,246,1192,213,20,PLATE);
        small(78,274,1080,known?tr(AP_PairedDevice):tr(AP_DeviceName));
        label(78,314,1110,92,55,600,WHITE,0,known?peerName:localName);
        button(MODE,44,500,381,74,tr(AP_ChangeMode),2);
        if(known)button(FORGET,439,500,388,74,tr(AP_Unpair),0);
        button(STOP,841,500,395,74,L"Pause",0);
        small(44,626,1190,meterState==FPS_GRANT?tr(AP_AllowFPSHint):messageId?currentMessage():!v.ready?tr(AP_StartingHost):tr(AP_PairLocal));
        return;
    }
    logo(profile?L"Laptop 2":L"Laptop 1",JADE);
    if(running || known) {
        heading(v.phase==LIVE?tr(AP_Interrupted):running?tr(AP_Connecting):tr(AP_LookingForLaptop),
                messageId?currentMessage():config.bluetooth&&running?tr(AP_BluetoothPrompt):tr(AP_LaptopLater));
        box(44,251,1192,162,20,PLATE);
        label(75,278,720,93,47,600,WHITE,0,peerName[0]?peerName:L"Laptop");
        if(known && !running)button(WAKE_PC,835,289,367,85,wakeUntil?tr(AP_WakeAgain):tr(AP_WakeLaptop),1);
        if(known)button(CHANGE_PC,44,478,375,82,profile?tr(AP_LaptopOne):tr(AP_LaptopTwo),0);
        if(known && knownRadio && radio && !running)button(BT,437,478,391,82,tr(AP_TryBluetooth),2);
        button(STOP,848,478,388,82,L"Pause",0);
        small(44,616,1180,tr(AP_AutoSearch));
        return;
    }
    heading(visibleCount?tr(AP_SelectLaptop):tr(AP_Discovering),messageId?currentMessage():tr(AP_DiscoverHint));
    button(MODE,894,121,342,58,tr(AP_ChangeMode),0);
    if(!visibleCount){
        box(44,257,1192,204,21,PLATE);
        for(int i=0;i<5;i++){
            int h=22+12*((tickIndex+i)%5);
            box(544+i*44,359-h/2,21,h,10,i==2?JADE:ICE);
        }
        button(REFRESH,44,505,553,82,tr(AP_RetrySearch),2);
        button(CHANGE_PC,618,505,618,82,profile?tr(AP_LaptopOne):tr(AP_LaptopTwo),0);
        small(44,616,1190,tr(AP_PrivateAccess));
    } else for(int i=0;i<visibleCount;i++){
        int y=238+i*92,id=TARGET+i;
        box(44,y,1192,80,14,down==id?EDGE:PLATE);
        label(74,y,870,80,30,600,WHITE,0,visible[i].name);
        label(963,y,233,80,24,600,JADE,2,tr(AP_Connect));
        zone(44,y,1192,80,id);
    }
}
