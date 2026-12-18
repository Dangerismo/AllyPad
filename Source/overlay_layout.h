#ifndef ALLYPAD_OVERLAY_LAYOUT_H
#define ALLYPAD_OVERLAY_LAYOUT_H
#include "overlay_state.h"
static StreamDock dock;
static DockPress press;
// A separate non-activating window leaves Moonlight in charge everywhere
// outside the pad, including the space between it and the return buttons.
static void miniLayout(void){
    nbox=0;
    box(0,0,368,322,0,INK);
    int flip=dock.left?292:8,close=dock.left?8:296;
    compactButton(O_MINI_SIDE,flip,7,68,51,dock.left?L"→":L"←",false,30);
    compactButton(O_FUNCTIONS,84,7,200,51,L"F1–F12",dock.pane==DOCK_FN,21);
    compactButton(O_MINI,close,7,64,51,L"×",false,30);
    int px=dock.left?75:8,rx=dock.left?8:301;
    bool finger=down==SURFACE;
    box(px,65,285,188,14,finger?RGB(35,52,68):PLATE);
    for(int row=0;row<7;row++)for(int col=0;col<11;col++){
        if(row>=2 && row<=4 && col>0 && col<10)continue;
        box(px+17+col*25,81+row*25,3,3,1,RGB(64,84,106));
    }
    label(px+4,135,277,46,19,600,press.dragging?JADE:DIM,1,
          tr(press.dragging?AP_Drag:down==SCROLL_RAIL?AP_MiniScroll:AP_MiniHint));
    if(finger)box(max(px+3,min(px+262,press.x-10)),max(68,min(230,press.y-10)),20,20,10,press.dragging?WARN:JADE);
    zone(px,65,285,188,SURFACE);
    drawRail(rx,65,59,188,press.y);
    compactButton(TAP,8,260,172,54,tr(AP_LeftClick),false,19);
    compactButton(SECONDARY,188,260,172,54,tr(AP_RightClick),false,19);
}
static void dockLayout(Status v){
    DockSize size=dockSize(dock.pane);
    nbox=0;box(0,0,size.width,size.height,0,INK);
    if(dock.pane==DOCK_SMALL){
        // The entire window shrinks with the icon. There is no invisible TV
        // target or dead space where an in-game button could be covered.
        if(down==O_ICON)box(0,0,size.width,size.height,0,EDGE);
        for(int i=0;i<3;i++)box(20,19+i*12,36,4,2,WHITE);
        zone(0,0,size.width,size.height,O_ICON);
        return;
    }
    if(dock.pane==DOCK_FN){
        compactButton(O_HIDE,10,9,65,66,L"×",false,30);
        compactButton(O_MINI,82,9,110,66,tr(AP_MiniPad),dock.mini,19);
        functionRow(v.fnOK,204,9,984,66);
        compactButton(O_ICON,1199,9,71,66,L"≡",false,36);
        return;
    }
    const int top=10,h=58;
    compactButton(O_FLIP,14,top,70,h,dock.top?L"↓":L"↑",false,30);
    compactButton(O_MENU,92,top,143,h,tr(AP_StreamMain),dock.pane==DOCK_BAR,21);
    compactButton(O_GAME,243,top,137,h,L"Gamepad",!desktopMode,21);
    compactButton(O_DESK,388,top,131,h,L"Desktop",!!desktopMode,21);
    compactButton(TAB_KEYS,527,top,140,h,tr(AP_Keyboard),dock.pane==DOCK_KEYS,21);
    compactButton(TAB_PAD,675,top,140,h,tr(AP_Touchpad),dock.pane==DOCK_PAD,21);
    compactButton(FPS_DETAILS,823,top,101,h,L"FPS",dock.pane==DOCK_FPS,22);
    compactButton(O_LATENCY,932,top,136,h,tr(AP_StreamStats),dock.stats,21);
    button(VIDEO_CANCEL,1076,top,100,h,L"‹ TV",2);
    compactButton(O_HIDE,1184,top,82,h,L"×",false,31);
    if(dock.pane==DOCK_CONFIG){
        const unsigned a=stageLocal.pad,b=v.video.pad;
        unsigned active=v.video.active?(unsigned)v.video.active-1:0;
        if(active>3)active=0;
        unsigned width=v.video.displays[active].width,height=v.video.displays[active].height;
        wchar_t panel[160];
        unsigned aw=stageLocal.displays[0].width,ah=stageLocal.displays[0].height;
        if(!aw || !ah){aw=videoDisplayW;ah=videoDisplayH;}
        VideoPlan target=scaleVideo((int)aw,(int)ah,preset,videoDisplayHz);
        bool failed=(v.video.flags&SCREEN_FALLBACK) ||
            ((stageLocal.flags&MATCH_PANEL) && (width!=aw || height!=ah));
        bool lost=(b&HOST_HDR) && !(b&HOST_HDR_ACTIVE);
        swprintf(panel,160,L"Ally  ·  %u × %u  ·  %ls",aw,ah,tr(a&CLIENT_HDR_ACTIVE?AP_HdrActive:a&CLIENT_HDR_CAP?AP_HdrIdle:AP_StreamSDR));
        label(21,82,397,30,18,600,DIM,0,panel);
        if(width && height)swprintf(panel,160,L"Windows  ·  %u × %u  ·  %ls",width,height,tr(b&HOST_HDR_ACTIVE?AP_HdrActive:b&HOST_HDR_CAP?AP_HdrIdle:AP_StreamSDR));
        else wcscpy(panel,L"Windows  ·  —");
        label(443,82,399,30,18,600,failed || !width?WARN:ICE,0,panel);
        swprintf(panel,160,L"%ls  ·  %d × %d  ·  %ls",tr(AP_StreamTarget),target.width,target.height,(b&HOST_HDR)?L"HDR":L"SDR");
        label(862,82,398,30,18,600,(b&(HDR_UNAVAILABLE|SDR_LIMIT)) || lost?WARN:ICE,0,panel);
        compactButton(O_SIZE,14,119,410,62,tr(dock.fit?AP_ScreenAlly:AP_ScreenOrig),dock.fit,21);
        compactButton(O_SOUND,435,119,410,62,tr(dock.sound?AP_StreamBoth:AP_StreamAlly),dock.sound,21);
        swprintf(panel,160,tr(AP_PresetName),tr(dock.quality==0?AP_StreamQuiet:dock.quality==1?AP_StreamNormal:AP_StreamFast));
        compactButton(O_QUALITY,856,119,410,62,panel,false,20);
        const wchar_t *help=tr(AP_ColorHelp);
        bool warn=true;
        if(!width || !height)help=tr(AP_ScreenUnknown);
        else if(v.video.flags&SCREEN_SAFE)help=tr(failed?AP_SafePicture:AP_UseWindow);
        else if(failed && dock.fit){
            swprintf(panel,160,tr(AP_ScreenMismatch),aw,ah);help=panel;
        }else if(b&SDR_LIMIT)help=tr(AP_SdrWarning);
        else if(lost)help=tr(AP_HostModeLost);
        else if(b&HDR_UNAVAILABLE)help=tr(AP_SourceSDR);
        else{
            warn=false;
            if(dock.fit && (stageLocal.flags&MATCH_PANEL) && !failed)help=tr(AP_DesktopMatched);
            else if(!dock.fit)help=tr(AP_StreamScale);
        }
        label(20,190,1232,40,19,600,warn?WARN:DIM,0,help);
        compactButton((b&CAN_HIDE) || dock.hide?O_PANEL:0,14,237,410,62,tr(dock.hide?AP_PanelOff:AP_PanelKeep),dock.hide,20);
        label(441,237,816,62,18,550,b&KEEP_PANEL?WARN:DIM,0,tr(b&PANEL_HIDDEN?AP_PanelAsleep:
              (b&CAN_HIDE)?AP_PanelHint:AP_PanelBlocked));
        button(O_MENU,14,314,410,72,tr(AP_Back),0);
        button(O_APPLY,435,314,831,72,tr(AP_ApplyReconnect),1);
        return;
    }
    if(dock.pane==DOCK_KEYS){keyboard(v.fnOK);return;}
    if(dock.pane==DOCK_LINK){linkDetails(&v);zone(1062,224,204,54,LINK_DETAILS);return;}
    if(dock.pane==DOCK_FPS){explainFPS(v);return;}
    if(dock.pane==DOCK_PAD){
        box(14,79,1252,217,14,PLATE);
        label(25,126,1230,55,30,650,press.dragging?JADE:WHITE,1,tr(down==SCROLL_RAIL?AP_MiniScroll:press.dragging?AP_Drag:AP_Touchpad));
        label(25,184,1230,52,21,500,DIM,1,tr(AP_StreamPinPad));
        if(down==SURFACE)box(max(15,min(1239,press.x-11)),max(81,min(271,press.y-11)),22,22,11,JADE);
        zone(14,79,1181,217,SURFACE);
        drawRail(1195,88,61,199,press.y);
        button(TAP,14,306,255,70,tr(AP_LeftClick),0);
        button(SECONDARY,279,306,255,70,tr(AP_RightClick),0);
        button(SCROLLUP,544,306,103,70,L"↑",2);
        button(SCROLLDOWN,657,306,103,70,L"↓",2);
        button(TYPE+KC_SWITCH,770,306,224,70,L"Alt + Tab",0);
        compactButton(O_MINI,1004,306,262,70,tr(dock.mini?AP_MiniHide:AP_MiniPad),dock.mini,22);
        return;
    }
    int ids[]={TYPE+KC_START,TYPE+KC_SWITCH,TYPE+KC_DESKTOP,TYPE+KC_ESCAPE,TYPE+KC_RETURN,TYPE+KC_FULLSCREEN};
    const wchar_t *names[]={tr(AP_StartMenu),L"Alt + Tab",L"Win + D",L"Esc",tr(AP_Enter),L"Alt + Enter"};
    for(int i=0;i<6;i++)compactButton(ids[i],14+i*177,79,169,63,names[i],false,22);
    unsigned closeColor=v.closeState==CW_SENT?JADE:RED;
    box(1076,79,190,63,12,down==CLOSE_ACTIVE?EDGE:KEY);
    const wchar_t *close=v.closeState==CW_SENT?tr(AP_CloseDoneShort):v.closeState==CW_FAILED?tr(AP_CloseFailShort):
        v.closeState==CW_NO_TARGET?tr(AP_CloseIdleShort):tr(AP_StreamCloseHold);
    label(1079,79,184,63,20,600,closeColor,1,close);
    if(v.closeState!=CW_SENT && v.closeState!=CW_UNSUPPORTED)zone(1076,79,190,63,CLOSE_ACTIVE);
    wchar_t vol[44];
    if(v.muted)wcscpy(vol,tr(AP_Unmute));
    else if(v.volume<=100)swprintf(vol,44,tr(AP_Volume),v.volume);
    else wcscpy(vol,tr(AP_Mute));
    compactButton(MINUS,14,152,86,63,L"−",false,30);
    button(SILENCE,108,152,197,63,vol,v.muted?3:2);
    compactButton(PLUS,313,152,86,63,L"+",false,30);
    compactButton(TAP,409,152,200,63,tr(AP_LeftClick),false,21);
    compactButton(SECONDARY,619,152,200,63,tr(AP_RightClick),false,21);
    compactButton(TYPE+KC_PROJECT,829,152,170,63,L"Win + P",false,21);
    compactButton(O_SETTINGS,1009,152,257,63,tr(AP_StreamConfig),false,20);
    const VideoWire *out=&v.video;
    wchar_t status[140];int i=out->active?(int)out->active-1:0;
    if(i>3)i=0;
    const wchar_t *color=tr((out->pad&SDR_LIMIT)?AP_StreamColorWarn:(out->pad&HOST_HDR)?AP_StreamHDR:
                          (out->pad&HDR_UNAVAILABLE)?AP_StreamNoHDR:AP_StreamSDR);
    if(!out->displays[i].width || !out->displays[i].height)wcscpy(status,tr(AP_ScreenUnknown));
    else if(out->flags&SCREEN_FALLBACK)swprintf(status,140,L"Windows %u × %u  ·  Ally %u × %u",
             (unsigned)out->displays[i].width,(unsigned)out->displays[i].height,
             (unsigned)stageLocal.displays[0].width,(unsigned)stageLocal.displays[0].height);
    else swprintf(status,140,L"Windows %u × %u  ·  %ls",(unsigned)out->displays[i].width,
             (unsigned)out->displays[i].height,color);
    localDecimal(status);
    const bool warn=!!(out->flags&SCREEN_FALLBACK) || !!(out->pad&(SDR_LIMIT|HDR_UNAVAILABLE));
    compactButton(O_MINI,14,224,198,54,tr(dock.mini?AP_MiniHide:AP_MiniPad),dock.mini,20);
    if(dock.bad)label(224,224,407,53,17,550,WARN,0,tr(AP_StreamStatsBusy));
    else{
        compactButton(O_FUNCTIONS,222,224,157,54,L"F1–F12",false,21);
        if(stageLocal.flags&MATCH_PANEL)
            compactButton(O_ORIGINAL,389,224,238,54,tr(AP_ScreenOrig),false,19);
        else label(389,224,238,54,16,550,DIM,1,tr(AP_MiniConnected));
    }
    label(636,224,412,53,18,600,warn?WARN:ICE,2,status);
    wchar_t net[64];
    swprintf(net,64,L"%ls  %.1f ms  ›",v.link.measured?L"Ping":L"Echo",v.rtt);localDecimal(net);
    compactButton(LINK_DETAILS,1062,224,204,54,net,false,19);
}
#endif
