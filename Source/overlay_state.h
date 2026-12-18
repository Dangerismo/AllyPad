#ifndef ALLYPAD_OVERLAY_STATE_H
#define ALLYPAD_OVERLAY_STATE_H
// The overlay owns a separate input state. Its small resting rectangle is
// the only part intercepting touches; everything else belongs to Moonlight.
enum { O_ICON=500,O_MENU,O_GAME,O_DESK,O_LATENCY,O_HIDE,O_FLIP,O_SETTINGS,O_APPLY,O_SIZE,O_SOUND,O_QUALITY,O_PANEL,O_ORIGINAL,O_MINI,O_MINI_SIDE,O_FUNCTIONS };
enum { DOCK_IDLE_ALPHA=46, MINI_REST_ALPHA=153, MINI_PRESS_ALPHA=218 };
enum { DOCK_SMALL,DOCK_BAR,DOCK_KEYS,DOCK_PAD,DOCK_FPS,DOCK_CONFIG,DOCK_MINI,DOCK_FN,DOCK_LINK };
typedef struct {
    int pane,from,quality;bool fit,sound,hide;
    bool top,shift,sym,help,automatic,editing,stats,mini,left;
    uint64_t active,paint,bad;
    unsigned process;
} StreamDock;
static bool miniVisible(const StreamDock *s){
    return s->mini && (s->pane==DOCK_SMALL || s->pane==DOCK_FN);
}
static void dockPane(StreamDock *s,int pane){
    if(pane==DOCK_KEYS && s->pane!=DOCK_KEYS)s->from=s->pane;
    s->pane=pane;s->automatic=false;s->shift=false;s->sym=false;s->help=false;
}
static void dockKeys(StreamDock *s,bool automatic){
    if(s->pane==DOCK_KEYS){dockPane(s,s->from);return;}
    dockPane(s,DOCK_KEYS);s->automatic=automatic;
}
static bool dockEditing(StreamDock *s,bool editing,bool keyPress,bool busy){
    if(busy)return false;
    bool changed=false;
    if(keyPress){
        dockKeys(s,false);changed=true;
    }else if(editing && !s->editing && s->pane!=DOCK_KEYS && s->pane!=DOCK_FPS && s->pane!=DOCK_LINK){
        dockKeys(s,true);changed=true;
    }else if(!editing && s->automatic && s->pane==DOCK_KEYS){
        dockKeys(s,false);changed=true;
    }
    s->editing=editing;return changed;
}
typedef struct {int width,height,scale;} DockSize;
static DockSize dockSize(int pane){
    switch(pane){
    case DOCK_FN:return (DockSize){1280,84,100};
    case DOCK_MINI:return (DockSize){368,322,100};
    case DOCK_SMALL:return (DockSize){76,66,100};
    case DOCK_KEYS:return (DockSize){1280,627,72};
    case DOCK_CONFIG:return (DockSize){1280,405,100};
    case DOCK_PAD:return (DockSize){1280,390,100};
    case DOCK_LINK:case DOCK_FPS:return (DockSize){1280,627,89};
    default:return (DockSize){1280,291,100};
    }
}
typedef struct {
    unsigned pointer,other;
    int id,x,y,x0,y0,y2,center;
    bool moved,two,scrolled,dragging,repeated,mini;
    PadRail rail;
    uint64_t since,next;
} DockPress;
static bool dockDrag(DockPress *q,uint64_t now){
    if(q->moved || q->two || q->dragging || now-q->since<400000)return false;
    q->dragging=true;return true;
}
static int dockScroll(DockPress *q,unsigned pointer,int y){
    if(pointer==q->other)q->y2=y;else q->y=y;
    int steps=(q->center-(q->y+q->y2)/2)/20;
    if(steps){q->scrolled=true;q->center-=20*steps;}
    return steps;
}
#endif
