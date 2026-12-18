#include "overlay_layout.h"
static HWND tvHandle;
static Box dockHits[132],miniHits[32];
static HWND miniHandle;
static int dockCount,miniCount;
static BYTE dockOpacity,miniOpacity;
static bool dockDirty,miniDirty,paintedFnReady;
// Dedicated contact: a second finger can move, click or scroll in the
// mini-pad without interrupting an F-key. No focus is taken from Moonlight.
static struct {unsigned pointer;int id;} fnContact;
static void releaseDockFn(void){
    if(!fnContact.id)return;
    EnterCriticalSection(&guard);localFn=0;LeaveCriticalSection(&guard);
    fnContact.id=0;fnContact.pointer=0;dockDirty=true;
    if(tvHandle)InvalidateRect(tvHandle,NULL,FALSE);
}
static void pressDockFn(int id,unsigned pointer){
    uint16_t code=(uint16_t)(id-TYPE);
    if(fnContact.id || (press.id && !press.mini) || videoStop || !videoActive)return;
    EnterCriticalSection(&guard);
    if(shown.online && shown.fnOK && pushKey(&keys,code)){
        localFn=(uint16_t)functionNumber(code);
        fnContact.id=id;fnContact.pointer=pointer;dockDirty=true;
    }
    LeaveCriticalSection(&guard);
    if(fnContact.id && tvHandle)InvalidateRect(tvHandle,NULL,FALSE);
}
static int dockHit(bool mini,int x,int y){
    const Box *hits=mini?miniHits:dockHits;
    for(int i=(mini?miniCount:dockCount)-1;i>=0;i--){
        Box b=hits[i];
        if(x>=b.x && x<b.x+b.w && y>=b.y && y<b.y+b.h)return b.id;
    }
    return 0;
}
static void dockRelease(void){
    if(press.mini)miniDirty=true;else dockDirty=true;
    if(press.dragging){EnterCriticalSection(&guard);touch.hold=0;LeaveCriticalSection(&guard);}
    press=(DockPress){0};
}
static void paintDock(HWND h){
    PAINTSTRUCT ps;HDC dst=BeginPaint(h,&ps);
    RECT r;GetClientRect(h,&r);
    if(!r.right || !r.bottom){EndPaint(h,&ps);return;}
    HDC buffer=CreateCompatibleDC(dst);
    HBITMAP image=CreateCompatibleBitmap(dst,r.right,r.bottom);
    if(!buffer || !image){
        if(buffer)DeleteDC(buffer);
        if(image)DeleteObject(image);
        EndPaint(h,&ps);return;
    }
    HGDIOBJ old=SelectObject(buffer,image);
    SelectObject(buffer,GetStockObject(NULL_PEN));SelectObject(buffer,GetStockObject(DC_BRUSH));
    SetBkMode(buffer,TRANSPARENT);
    // Reuse the real keyboard, localizations and FPS history. Overlay controls
    // have a separate hit map and never disturb the covered app's coordinates.
    int oldW=sw,oldH=sh,ox=leftBar,oy=topBar,prior=down,n=nbox;
    bool a=shifted,b=symbols,c=fpsHelp;
    HDC seen=dc;Box saved[COUNT(boxes)];memcpy(saved,boxes,sizeof(saved));
    bool mini=h==miniHandle;
    DockSize size=dockSize(mini?DOCK_MINI:dock.pane);
    leftBar=topBar=0;sw=MulDiv(r.right,1280,size.width);sh=MulDiv(r.bottom,720,size.height);
    dc=buffer;down=!mini && fnContact.id?fnContact.id:press.mini==mini?press.id:0;shifted=dock.shift;symbols=dock.sym;fpsHelp=dock.help;
    if(mini){
        miniLayout();miniCount=min(nbox,COUNT(miniHits));
        memcpy(miniHits,boxes,(size_t)miniCount*sizeof(*boxes));
    }else{
        EnterCriticalSection(&guard);Status view=shown;LeaveCriticalSection(&guard);
        paintedFnReady=view.fnOK && view.online;dockLayout(view);dockCount=nbox;memcpy(dockHits,boxes,sizeof(boxes));
    }
    memcpy(boxes,saved,sizeof(boxes));nbox=n;sw=oldW;sh=oldH;leftBar=ox;topBar=oy;
    dc=seen;down=prior;shifted=a;symbols=b;fpsHelp=c;
    BitBlt(dst,0,0,r.right,r.bottom,buffer,0,0,SRCCOPY);
    SelectObject(buffer,old);DeleteObject(image);DeleteDC(buffer);EndPaint(h,&ps);
}
// Moonlight PC handles this combination locally. Only send it to the owned
// foreground player, never to the paired laptop through the shortcut queue.
static bool moonStatsToggle(void){
    if(!streamingFocus() || stageLocal.phase!=VR_PLAY)return false;
    const WORD codes[]={VK_LCONTROL,VK_LMENU,VK_LSHIFT,'S'};
    const int modifiers[]={VK_CONTROL,VK_MENU,VK_SHIFT,VK_LWIN,VK_RWIN,'S'};
    for(int i=0;i<COUNT(modifiers);i++)if(GetAsyncKeyState(modifiers[i])&0x8000)return false;
    INPUT e[8]={0};
    for(int i=0;i<8;i++){
        e[i].type=INPUT_KEYBOARD;
        e[i].ki.wVk=codes[i<4?i:7-i];
        e[i].ki.wScan=(WORD)MapVirtualKeyW(e[i].ki.wVk,MAPVK_VK_TO_VSC);
        e[i].ki.dwFlags=i>=4?KEYEVENTF_KEYUP:0;
    }
    if(!streamingFocus())return false;
    UINT n=SendInput(8,e,sizeof(INPUT));
    if(n && n<8)SendInput(8-max(n,4u),e+max(n,4u),sizeof(INPUT));
    return n==8;
}
static void setDockMode(bool desktop){
    EnterCriticalSection(&guard);
    touch.hold=0;InterlockedExchange(&desktopMode,desktop);
    LeaveCriticalSection(&guard);
    dockPane(&dock,DOCK_SMALL);
}
static void dockSettings(void){
    dockPane(&dock,DOCK_CONFIG);
    dock.hide=hidePanel;dock.quality=preset;dock.fit=!!(stageLocal.flags&MATCH_PANEL);dock.sound=mirrorSound;
}
static void applyDock(void){
    originalOnce=false;
    hidePanel=dock.hide;remember(L"ExternalOnly",hidePanel);
    matchPanel=dock.fit;
    mirrorSound=dock.sound;preset=dock.quality;viewerStats=dock.stats;
    remember(L"VideoQuality",preset);remember(L"FollowAlly",matchPanel);remember(L"SoundTV",mirrorSound);
    remember(L"StreamStats",viewerStats);
    reopenStream=true;cancelStream();
}
static void dockCommand(int id){
    if(!id || !streamingFocus() || videoStop || videoClosing || !videoActive)return;
    switch(id){
    case VIDEO_CANCEL:reopenStream=false;cancelStream();return;
    case O_FUNCTIONS:
        releaseDockFn();dockPane(&dock,dock.pane==DOCK_FN?DOCK_SMALL:DOCK_FN);
        dockDirty=miniDirty=true;return;
    case O_MINI:
        dock.mini=!dock.mini;
        if(dock.pane!=DOCK_FN)dockPane(&dock,DOCK_SMALL);
        dockDirty=miniDirty=true;return;
    case O_MINI_SIDE:
        dock.left=!dock.left;remember(L"MiniPadLeft",dock.left);miniDirty=true;return;
    case O_SETTINGS:dockSettings();return;
    case O_ORIGINAL:
        if(stageLocal.flags&MATCH_PANEL){originalOnce=true;reopenStream=true;cancelStream();}
        return;
    case O_SIZE:dock.fit=!dock.fit;return;
    case O_PANEL:dock.hide=!dock.hide;return;
    case O_SOUND:dock.sound=!dock.sound;return;
    case O_QUALITY:dock.quality=(dock.quality+1)%3;return;
    case O_APPLY:applyDock();return;
    case O_ICON:case O_MENU:case PAGE_BACK:dockPane(&dock,DOCK_BAR);return;
    case O_HIDE:dockPane(&dock,DOCK_SMALL);return;
    case O_GAME:case O_DESK:setDockMode(id==O_DESK);return;
    case O_FLIP:dock.top=!dock.top;return;
    case TAB_KEYS:dockKeys(&dock,false);return;
    case TAB_PAD:dockPane(&dock,dock.pane==DOCK_PAD?DOCK_BAR:DOCK_PAD);return;
    case LINK_DETAILS:dockPane(&dock,dock.pane==DOCK_LINK?DOCK_BAR:DOCK_LINK);return;
    case FPS_DETAILS:dockPane(&dock,dock.pane==DOCK_FPS?DOCK_BAR:DOCK_FPS);return;
    case FPS_HELP:dock.help=!dock.help;return;
    case O_LATENCY:
        if(moonStatsToggle()){dock.stats=!dock.stats;dockPane(&dock,DOCK_SMALL);}
        else{dock.bad=clockUs()+3200000ULL;dockPane(&dock,DOCK_BAR);}
        return;
    case SHIFT:dock.shift=!dock.shift;return;
    case SYMBOLS:dock.sym=!dock.sym;dock.shift=false;return;
    case KEY_LAYOUT:keyboardEnglish=!keyboardEnglish;remember(L"KeyLayout",keyboardEnglish);return;
    }
    EnterCriticalSection(&guard);
    if(shown.online && streamingFocus()){
        if(id>=TYPE){
            uint16_t key=(uint16_t)(id-TYPE);pushKey(&keys,key);
            if(key>=32 && key<KC_BACK)dock.shift=false;
        }else if(id==CLOSE_ACTIVE && shown.closeState!=CW_UNSUPPORTED && shown.closeState!=CW_SENT)pushKey(&keys,KC_CLOSE);
        else if(id==TAP)touch.actions[CLICK]++;
        else if(id==SECONDARY)touch.actions[RIGHT]++;
        else if(id==SCROLLUP)touch.wheel++;
        else if(id==SCROLLDOWN)touch.wheel--;
        else if(id==MINUS)touch.actions[QUIETER]++;
        else if(id==PLUS)touch.actions[LOUDER]++;
        else if(id==SILENCE)touch.actions[MUTE]++;
    }
    LeaveCriticalSection(&guard);
}
static void positionDock(HWND h);
static void dockPointer(HWND h,int type,int px,int py,unsigned pointer){
    if(!streamingFocus() || videoClosing || videoStop){releaseDockFn();dockRelease();return;}
    if(h==tvHandle && fnContact.id && pointer==fnContact.pointer && type!=1){
        if(type==3)releaseDockFn();
        return;
    }
    RECT r;GetClientRect(h,&r);if(!r.right || !r.bottom)return;
    bool mini=h==miniHandle;
    if(mini && (!miniVisible(&dock)))return;
    DockSize size=dockSize(mini?DOCK_MINI:dock.pane);
    int x=MulDiv(px,size.width,r.right),y=MulDiv(py,size.height,r.bottom),hitId=dockHit(mini,x,y);
    uint64_t now=clockUs();dock.active=now;
    if(!mini && type==1 && hitId>=TYPE && functionNumber((uint16_t)(hitId-TYPE))){
        pressDockFn(hitId,pointer);return;
    }
    if(!mini && fnContact.id)return;
    if(press.id && mini!=press.mini)return;
    DockPress *q=&press;
    if(type==1){
        if(q->id){
            if(q->id==SURFACE && hitId==SURFACE && q->pointer!=pointer && !q->dragging && !q->two){
                q->two=true;q->other=pointer;q->y2=y;q->center=(y+q->y)/2;
            }
            return;
        }
        if(!hitId)return;
        *q=(DockPress){.mini=mini,.id=hitId,.x=x,.y=y,.x0=x,.y0=y,.pointer=pointer,.since=now,.next=now+400000};
        if(hitId==SCROLL_RAIL)q->rail=railBegin(y,mini?65:88,mini?188:199,mini);
    }else if(!q->id || (pointer!=q->pointer && (!q->two || pointer!=q->other)))return;
    else if(q->two){
        if(type==3){
            bool right=!q->scrolled && !q->moved && now-q->since<400000;
            dockRelease();if(right)dockCommand(SECONDARY);
        }else{
            int steps=dockScroll(q,pointer,y);
            if(steps){EnterCriticalSection(&guard);touch.wheel+=steps;LeaveCriticalSection(&guard);}
        }
    }else if(q->id==SCROLL_RAIL){
        int steps=railWheel(&q->rail,y,type==3);
        if(steps){
            EnterCriticalSection(&guard);touch.wheel+=(uint32_t)steps;LeaveCriticalSection(&guard);
        }
        q->y=y;
        if(type==3)dockRelease();
    }else if(q->id==SURFACE){
        if(abs(x-q->x0)>4 || abs(y-q->y0)>4)q->moved=true;
        if(q->moved || q->dragging){
            int factor=gain==0?14:gain==2?32:20;
            EnterCriticalSection(&guard);
            touch.x+=MulDiv(x-q->x,factor,10);touch.y+=MulDiv(y-q->y,factor,10);
            LeaveCriticalSection(&guard);q->x=x;q->y=y;
        }
        if(type==3){
            bool tap=!q->moved && !q->dragging && now-q->since<400000;
            dockRelease();if(tap)dockCommand(TAP);
        }
    }else if(type==3){
        int action=q->id==hitId && !q->repeated?q->id:0;
        if(action==CLOSE_ACTIVE && now-q->since<650000)action=0;
        dockRelease();dockCommand(action);
    }else if(hitId!=q->id)dockRelease();
    // Pointer movement goes straight to the input queue. Let the UI timer
    // batch visual feedback rather than synchronously painting every sample.
    if(type==2 && press.id){
        if(mini)miniDirty=true;
        else if(press.id==SCROLL_RAIL)dockDirty=true;
    }else{
        if(!tvHandle)return;
        positionDock(tvHandle);
        InvalidateRect(tvHandle,NULL,FALSE);UpdateWindow(tvHandle);
        if(miniHandle && miniVisible(&dock)){
            miniDirty=false;InvalidateRect(miniHandle,NULL,FALSE);UpdateWindow(miniHandle);
        }
    }
}
static LRESULT CALLBACK tvProc(HWND h,UINT m,WPARAM w,LPARAM p){
    switch(m){
    case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
    case WM_POINTERACTIVATE:return PA_NOACTIVATE;
    case WM_POINTERDOWN:case WM_POINTERUPDATE:case WM_POINTERUP:{
        UINT pid=GET_POINTERID_WPARAM(w);
        if(IS_POINTER_CANCELED_WPARAM(w)){
            if(h==tvHandle && fnContact.id && fnContact.pointer==pid)releaseDockFn();
            if(press.mini==(h==miniHandle) && (pid==press.pointer || pid==press.other))dockRelease();
            return 0;
        }
        POINT xy={GET_X_LPARAM(p),GET_Y_LPARAM(p)};ScreenToClient(h,&xy);
        dockPointer(h,m==WM_POINTERDOWN?1:m==WM_POINTERUP?3:2,xy.x,xy.y,pid);return 0;
    }
    case WM_LBUTTONDOWN:case WM_MOUSEMOVE:case WM_LBUTTONUP:
        if(((ULONG_PTR)GetMessageExtraInfo()&0xFFFFFF00)==0xFF515700)return 0;
        if(m==WM_LBUTTONDOWN)SetCapture(h);
        if(m!=WM_MOUSEMOVE || press.id)dockPointer(h,m==WM_LBUTTONDOWN?1:m==WM_LBUTTONUP?3:2,
                 GET_X_LPARAM(p),GET_Y_LPARAM(p),0);
        if(m==WM_LBUTTONUP)ReleaseCapture();
        return 0;
    case WM_POINTERCAPTURECHANGED:
        if(h==tvHandle && fnContact.id && fnContact.pointer==GET_POINTERID_WPARAM(w))releaseDockFn();
        if(press.mini==(h==miniHandle) && (press.pointer==GET_POINTERID_WPARAM(w) || press.other==GET_POINTERID_WPARAM(w)))dockRelease();
        return 0;
    case WM_CANCELMODE:case WM_CAPTURECHANGED:
        if(h==tvHandle && (m==WM_CANCELMODE || !fnContact.pointer))releaseDockFn();
        if(press.mini==(h==miniHandle))dockRelease();
        return 0;
    case WM_PAINT:paintDock(h);return 0;
    case WM_ERASEBKGND:return 1;
    }
    return DefWindowProcW(h,m,w,p);
}
static void positionMini(const RECT *screen,Fit f){
    if(!miniVisible(&dock)){
        if(miniHandle && IsWindowVisible(miniHandle))ShowWindow(miniHandle,SW_HIDE);
        miniDirty=false;miniCount=0;return;
    }
    if(!miniHandle){
        miniHandle=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOPMOST|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,
              L"AllyPadOverlay",L"AllyPad Mini",WS_POPUP,0,0,1,1,NULL,NULL,GetModuleHandleW(NULL),NULL);
        if(!miniHandle){dock.mini=false;dockPane(&dock,DOCK_PAD);dockDirty=true;return;}
    }
    DockSize size=dockSize(DOCK_MINI);
    int width=MulDiv(f.w,size.width,1280),height=MulDiv(f.h,size.height,720);
    int margin=max(2,MulDiv(f.w,9,1280));
    int x=dock.left?screen->left+margin:screen->right-margin-width;
    int y=screen->bottom-margin-height;
    BYTE alpha=press.mini && press.id?MINI_PRESS_ALPHA:MINI_REST_ALPHA;
    if(alpha!=miniOpacity){SetLayeredWindowAttributes(miniHandle,0,alpha,LWA_ALPHA);miniOpacity=alpha;}
    RECT old={0};GetWindowRect(miniHandle,&old);
    if(old.left!=x || old.top!=y || old.right-old.left!=width || old.bottom-old.top!=height || !IsWindowVisible(miniHandle)){
        int radius=MulDiv(f.w,34,1280);
        HRGN clip=CreateRoundRectRgn(0,0,width+1,height+1,radius,radius);
        if(clip && !SetWindowRgn(miniHandle,clip,FALSE))DeleteObject(clip);
        SetWindowPos(miniHandle,HWND_TOPMOST,x,y,width,height,SWP_NOACTIVATE|SWP_SHOWWINDOW);
        miniDirty=true;
    }
}
static void positionDock(HWND h){
    MONITORINFO m={.cbSize=sizeof(m)};
    if(!GetMonitorInfoW(MonitorFromWindow(GetForegroundWindow(),MONITOR_DEFAULTTOPRIMARY),&m))return;
    int w=m.rcMonitor.right-m.rcMonitor.left,b=m.rcMonitor.bottom-m.rcMonitor.top;
    Fit f=fitUI(w,b);DockSize size=dockSize(dock.pane);
    int width=MulDiv(f.w,size.width,1280),height=MulDiv(f.h,size.height*size.scale,72000);
    int x=m.rcMonitor.left+(w-width)/2,y=m.rcMonitor.top+(dock.top?10:b-height-10);
    if(dock.pane==DOCK_FN)y=m.rcMonitor.top;
    if(dock.pane==DOCK_SMALL){
        x=m.rcMonitor.right-width;y=m.rcMonitor.top;
    }
    RECT old;GetWindowRect(h,&old);
    if(old.left!=x || old.top!=y || old.right-old.left!=width || old.bottom-old.top!=height || !IsWindowVisible(h)){
        int radius=MulDiv(f.w,dock.pane==DOCK_SMALL?32:34,1280);
        HRGN clip=CreateRoundRectRgn(0,0,width+1,height+1,radius,radius);
        if(clip && !SetWindowRgn(h,clip,FALSE))DeleteObject(clip);
        SetWindowPos(h,HWND_TOPMOST,x,y,width,height,SWP_NOACTIVATE|SWP_SHOWWINDOW);
        dockDirty=true;
    }
    positionMini(&m.rcMonitor,f);
    BYTE alpha=dock.pane==DOCK_FN?(fnContact.id?239:201):dock.pane?246:press.id && !press.mini?154:DOCK_IDLE_ALPHA;
    if(alpha!=dockOpacity){SetLayeredWindowAttributes(h,0,alpha,LWA_ALPHA);dockOpacity=alpha;}
}
static void hideReturn(void){
    releaseDockFn();dockRelease();
    if(miniHandle){DestroyWindow(miniHandle);miniHandle=NULL;}
    miniCount=0;miniOpacity=0;miniDirty=false;
    if(tvHandle){DestroyWindow(tvHandle);tvHandle=NULL;}
    dockCount=0;dockOpacity=0;dockDirty=false;
    if(!videoPID){dock=(StreamDock){0};InterlockedExchange(&toggleKeys,0);}
}
static void returnControl(uint64_t now){
    if(!videoPID || !streamingFocus() || videoClosing || videoStop){if(tvHandle)hideReturn();return;}
    if(!tvHandle){
        HINSTANCE a=GetModuleHandleW(NULL);
        WNDCLASSW cls={.lpfnWndProc=tvProc,.hInstance=a,.lpszClassName=L"AllyPadOverlay",.hCursor=LoadCursor(NULL,IDC_ARROW)};
        RegisterClassW(&cls);
        if(dock.process!=(unsigned)videoPID)dock=(StreamDock){.process=(unsigned)videoPID,.stats=viewerStats,.left=!!preference(L"MiniPadLeft",0)};
        tvHandle=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOPMOST|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,
              cls.lpszClassName,L"AllyPad",WS_POPUP,0,0,1,1,NULL,NULL,a,NULL);
        if(!tvHandle)return;
        dock.active=now;dockDirty=true;
    }
    if(dock.bad && now>dock.bad){dock.bad=0;dockDirty=true;}
    if(press.id==SURFACE && dockDrag(&press,now)){
        EnterCriticalSection(&guard);touch.hold=1;LeaveCriticalSection(&guard);if(press.mini)miniDirty=true;else dockDirty=true;
    }
    if(press.id && now>=press.next && (press.id==MINUS || press.id==PLUS || press.id==TYPE+KC_BACK ||
       press.id==SCROLLUP || press.id==SCROLLDOWN)){
        dockCommand(press.id);press.next=now+90000;press.repeated=true;dockDirty=true;
    }
    if(stageLocal.phase==VR_PLAY && !press.id && !fnContact.id && dock.pane!=DOCK_CONFIG){
        EnterCriticalSection(&guard);bool editing=autoKeyboard && shown.online && shown.textFocus;LeaveCriticalSection(&guard);
        if(dockEditing(&dock,editing,InterlockedExchange(&toggleKeys,0)!=0,false)){dockDirty=true;dock.active=now;}
        wasText=editing;
    }
    // A held function key doesn't require polling or repainting its label.
    // Still handle reconnects and capability changes while the strip is open.
    if(dock.pane==DOCK_FN || fnContact.id){
        EnterCriticalSection(&guard);
        bool enabled=shown.fnOK && shown.online,contactValid=localFn!=0;
        LeaveCriticalSection(&guard);
        if(fnContact.id && (!enabled || !contactValid))releaseDockFn();
        if(dock.pane==DOCK_FN){
            if(enabled!=paintedFnReady)dockDirty=true;
            if(!dockDirty && !miniDirty)return;
        }
    }
    if(dock.pane==DOCK_SMALL && !dockDirty && !miniDirty && dockOpacity==DOCK_IDLE_ALPHA)return;
    positionDock(tvHandle);
    if(miniDirty && miniHandle && miniVisible(&dock)){
        miniDirty=false;InvalidateRect(miniHandle,NULL,FALSE);UpdateWindow(miniHandle);
    }
    if(dockDirty || (dock.pane!=DOCK_SMALL && now>=dock.paint)){
        dockDirty=false;dock.paint=now+(dock.pane==DOCK_FPS?180000:300000);
        InvalidateRect(tvHandle,NULL,FALSE);UpdateWindow(tvHandle);
    }
}
static BOOL CALLBACK focusPlayer(HWND h,LPARAM pid){
    DWORD owner=0;GetWindowThreadProcessId(h,&owner);
    if(owner==(DWORD)pid && IsWindowVisible(h)){
        ShowWindow(h,SW_RESTORE);SetForegroundWindow(h);return FALSE;
    }
    return TRUE;
}
static void refreshPanelSize(void){
    videoDisplayW=GetSystemMetrics(SM_CXSCREEN);videoDisplayH=GetSystemMetrics(SM_CYSCREEN);
    videoDisplayHz=clientRefresh();
    DEVMODEW mode={.dmSize=sizeof(mode)};
    if(EnumDisplaySettingsW(NULL,ENUM_CURRENT_SETTINGS,&mode)){
        videoDisplayW=mode.dmPelsWidth;videoDisplayH=mode.dmPelsHeight;
    }
    ColorState c=readPanelColor(primaryIndex());panelHDR=c.hdr;panelHdrCapable=c.capable;panelHdrKnown=c.known;
}
