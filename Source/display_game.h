#ifndef ALLYPAD_DISPLAY_GAME_H
#define ALLYPAD_DISPLAY_GAME_H
// Only follow the borderless foreground window that covered this output.
// Never change its styles, activate it, toggle Alt+Enter or touch its renderer.
typedef struct {HWND window;DWORD pid;RECT first,previous;bool oversized;} GameFrame;
static RECT desktopBox(const DEVMODEW *m){
    LONG x=m->dmPosition.x,y=m->dmPosition.y;
    return (RECT){x,y,x+(LONG)m->dmPelsWidth,y+(LONG)m->dmPelsHeight};
}
static bool closeCoord(LONG a,LONG b){return a-b<=2 && b-a<=2;}
static bool sameOrigin(RECT a,RECT b){return closeCoord(a.left,b.left) && closeCoord(a.top,b.top);}
static bool sameExtent(RECT a,RECT b){
    return closeCoord(a.right-a.left,b.right-b.left) && closeCoord(a.bottom-a.top,b.bottom-b.top);
}
static bool sameBox(RECT a,RECT b){return sameOrigin(a,b) && sameExtent(a,b);}
static bool doubleBox(RECT a,RECT b){
    return sameOrigin(a,b) && closeCoord(a.right-a.left,2*(b.right-b.left)) &&
           closeCoord(a.bottom-a.top,2*(b.bottom-b.top));
}
static bool readGameBox(const GameFrame *g,RECT *out){
    HWND w=g->window;DWORD pid=0;
    if(!w || !GetWindowThreadProcessId(w,&pid) || pid!=g->pid || !IsWindowVisible(w) ||
       IsIconic(w) || (GetWindowLongPtrW(w,GWL_STYLE)&(WS_CHILD|WS_CAPTION)) ||
       (GetWindowLongPtrW(w,GWL_EXSTYLE)&(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TRANSPARENT)))return false;
    RECT client;POINT origin={0};
    if(!GetWindowRect(w,out) || !GetClientRect(w,&client) || !ClientToScreen(w,&origin))return false;
    return closeCoord(origin.x,out->left) && closeCoord(origin.y,out->top) && sameExtent(client,*out);
}
static GameFrame followGame(DWORD owner,const DEVMODEW *mode,bool allowDouble){
    GameFrame g={0};g.window=closableForeground();
    if(!g.window || !GetWindowThreadProcessId(g.window,&g.pid) || g.pid==owner ||
       !readGameBox(&g,&g.first))return (GameFrame){0};
    RECT base=desktopBox(mode);
    g.oversized=allowDouble && doubleBox(g.first,base);
    if(!g.oversized && !sameBox(g.first,base))return (GameFrame){0};
    g.previous=g.first;
    return g;
}
static bool recordedBounds(const GameFrame *g,RECT r,RECT dest){
    return (sameExtent(r,g->first) || sameExtent(r,g->previous)) &&
        (sameOrigin(r,dest) || sameOrigin(r,g->first) || sameOrigin(r,g->previous));
}
// A game may consume WM_DISPLAYCHANGE by itself. Only ask Windows to resize
// if the previous fullscreen rectangle remains on the new desktop.
static bool fitGameFrame(GameFrame *g,const DEVMODEW *mode){
    RECT r,dest=desktopBox(mode);
    if(!g->window || !readGameBox(g,&r))return true;
    if(sameBox(r,dest)){g->previous=dest;return true;}
    if(!recordedBounds(g,r,dest))return true;
    Sleep(180);
    if(!readGameBox(g,&r))return true;
    if(sameBox(r,dest)){g->previous=dest;return true;}
    if(!recordedBounds(g,r,dest))return true;
    if(IsHungAppWindow(g->window))return false;
    if(!SetWindowPos(g->window,NULL,dest.left,dest.top,dest.right-dest.left,dest.bottom-dest.top,
        SWP_ASYNCWINDOWPOS|SWP_NOACTIVATE|SWP_NOZORDER|SWP_NOOWNERZORDER))return false;
    for(int i=0;i<12;i++){
        Sleep(75);
        if(!readGameBox(g,&r))return true;
        if(sameBox(r,dest)){g->previous=dest;return true;}
    }
    return !recordedBounds(g,r,dest);
}
#endif
