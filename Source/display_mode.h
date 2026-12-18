#ifndef ALLYPAD_DISPLAY_MODE_H
#define ALLYPAD_DISPLAY_MODE_H
// Read desktop pixels from the selected GDI source. A 4K signal after GPU
// scaling is not the desktop resolution captured by desktop duplication.
static bool sameAdapter(LUID a,LUID b){
    return a.HighPart==b.HighPart && a.LowPart==b.LowPart;
}
static int sourcePath(const OutputPaths *d,const wchar_t *device){
    for(UINT i=0;i<d->np;i++){
        DISPLAYCONFIG_PATH_SOURCE_INFO p=d->paths[i].sourceInfo;
        DISPLAYCONFIG_SOURCE_DEVICE_NAME name={0};
        name.header=(DISPLAYCONFIG_DEVICE_INFO_HEADER){DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME,
              sizeof(name),p.adapterId,p.id};
        if(DisplayConfigGetDeviceInfo(&name.header)==ERROR_SUCCESS &&
           !_wcsicmp(name.viewGdiDeviceName,device))return (int)i;
    }
    return -1;
}
static DISPLAYCONFIG_SOURCE_MODE *sourcePixels(OutputPaths *d,int path){
    if(path<0 || (UINT)path>=d->np)return NULL;
    DISPLAYCONFIG_PATH_SOURCE_INFO p=d->paths[path].sourceInfo;
    if(p.modeInfoIdx>=d->nm)return NULL;
    DISPLAYCONFIG_MODE_INFO *m=&d->modes[p.modeInfoIdx];
    if(m->infoType!=DISPLAYCONFIG_MODE_INFO_TYPE_SOURCE || !sameAdapter(p.adapterId,m->adapterId) ||
       m->id!=p.id || !m->sourceMode.width || !m->sourceMode.height)return NULL;
    return &m->sourceMode;
}
static bool currentMode(const wchar_t *device,DEVMODEW *m){
    memset(m,0,sizeof(*m));m->dmSize=sizeof(*m);
    bool gdi=EnumDisplaySettingsW(device,ENUM_CURRENT_SETTINGS,m)!=0;
    OutputPaths d={0};
    if(queryPaths(&d)){
        DISPLAYCONFIG_SOURCE_MODE *src=sourcePixels(&d,sourcePath(&d,device));
        if(src){
            m->dmPelsWidth=src->width;m->dmPelsHeight=src->height;
            m->dmPosition=src->position;
            m->dmFields|=DM_PELSWIDTH|DM_PELSHEIGHT|DM_POSITION;
            return true;
        }
    }
    return gdi && m->dmPelsWidth && m->dmPelsHeight;
}
static bool displayIdentity(const wchar_t *device,wchar_t *id){
    OutputPaths d={0};
    int i=queryPaths(&d)?sourcePath(&d,device):-1;
    if(i>=0){
        DISPLAYCONFIG_PATH_TARGET_INFO t=d.paths[i].targetInfo;
        DISPLAYCONFIG_TARGET_DEVICE_NAME n={0};
        n.header=(DISPLAYCONFIG_DEVICE_INFO_HEADER){DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME,
                  sizeof(n),t.adapterId,t.id};
        if(DisplayConfigGetDeviceInfo(&n.header)==ERROR_SUCCESS && n.monitorDevicePath[0]){
            n.monitorDevicePath[COUNT(n.monitorDevicePath)-1]=0;
            wcscpy(id,n.monitorDevicePath);return true;
        }
    }
    for(DWORD j=0;j<16;j++){
        DISPLAY_DEVICEW mon={.cb=sizeof(mon)};
        if(!EnumDisplayDevicesW(device,j,&mon,EDD_GET_DEVICE_INTERFACE_NAME))break;
        if(!mon.DeviceID[0] || !(mon.StateFlags&DISPLAY_DEVICE_ACTIVE))continue;
        mon.DeviceID[COUNT(mon.DeviceID)-1]=0;wcscpy(id,mon.DeviceID);return true;
    }
    return false;
}
static bool isSameMonitor(const wchar_t *device,const wchar_t *id){
    wchar_t current[128];
    return displayIdentity(device,current) && !_wcsicmp(id,current);
}
static bool sameLayout(OutputPaths *a,OutputPaths *b){
    if(!a->np || a->np!=b->np)return false;
    for(UINT i=0;i<a->np;i++){
        DISPLAYCONFIG_PATH_INFO *p=&a->paths[i],*q=&b->paths[i];
        if(!sameAdapter(p->targetInfo.adapterId,q->targetInfo.adapterId) ||
            p->targetInfo.id!=q->targetInfo.id || p->targetInfo.rotation!=q->targetInfo.rotation ||
           !sameAdapter(p->sourceInfo.adapterId,q->sourceInfo.adapterId) ||
            p->sourceInfo.id!=q->sourceInfo.id)return false;
        DISPLAYCONFIG_SOURCE_MODE *x=sourcePixels(a,i),*y=sourcePixels(b,i);
        if(!x || !y || x->width!=y->width || x->height!=y->height ||
           x->position.x!=y->position.x || x->position.y!=y->position.y)return false;
    }
    return true;
}
// Two extended displays must still touch, even when the primary shrinks.
// Keep the primary at (0,0). Never move a cloned target independently.
static void joinDisplays(DISPLAYCONFIG_SOURCE_MODE *a,DISPLAYCONFIG_SOURCE_MODE *b,UINT w,UINT h){
    if(!a || !b || a==b)return;
    LONG x=a->position.x,y=a->position.y,u=b->position.x,v=b->position.y;
    LONG right=x+(LONG)a->width,bottom=y+(LONG)a->height;
    LONG dx=0,dy=0;
    if(right==u || u+(LONG)b->width==x){
        if(right==u)dx=(LONG)w-(LONG)a->width;
        if(v>=y+(LONG)h)dy=y-v;
    }else if(bottom==v || v+(LONG)b->height==y){
        if(bottom==v)dy=(LONG)h-(LONG)a->height;
        if(u>=x+(LONG)w)dx=x-u;
    }
    if(!u && !v){a->position.x-=dx;a->position.y-=dy;}
    else{b->position.x+=dx;b->position.y+=dy;}
}
// Supply the requested source and let Windows select its compatible target
// signal. Unrelated targets retain their timings. Do not write to the registry.
static bool resizePath(OutputPaths *d,int index,UINT w,UINT h){
    DISPLAYCONFIG_SOURCE_MODE *src=sourcePixels(d,index);
    if(!src || !panelSize(w,h))return false;
    if(d->np==2)joinDisplays(src,sourcePixels(d,1-index),w,h);
    src->width=w;src->height=h;
    for(UINT i=0;i<d->np;i++){
        DISPLAYCONFIG_SOURCE_MODE *s=sourcePixels(d,i);
        if(!s)return false;
        if(s==src){
            DISPLAYCONFIG_PATH_TARGET_INFO *t=&d->paths[i].targetInfo;
            t->modeInfoIdx=DISPLAYCONFIG_PATH_MODE_IDX_INVALID;
            t->scaling=DISPLAYCONFIG_SCALING_PREFERRED;
        }
    }
    // Compact the array and rewrite shared indices (including mirror paths).
    OutputPaths temp=*d;d->nm=0;
    for(UINT k=0;k<temp.nm;k++){
        bool keep=false;
        for(UINT i=0;i<temp.np;i++){
            if(temp.paths[i].sourceInfo.modeInfoIdx==k){d->paths[i].sourceInfo.modeInfoIdx=d->nm;keep=true;}
            if(temp.paths[i].targetInfo.modeInfoIdx==k){d->paths[i].targetInfo.modeInfoIdx=d->nm;keep=true;}
        }
        if(keep)d->modes[d->nm++]=temp.modes[k];
    }
    return true;
}
static bool desktopSwitch(const wchar_t *device,const wchar_t *id,unsigned w,unsigned h){
    OutputPaths d={0};
    if(!queryPaths(&d))return false;
    int index=sourcePath(&d,device);
    if(!resizePath(&d,index,w,h) || !isSameMonitor(device,id))return false;
    if(setPaths(d.np,d.paths,d.nm,d.modes,false))return true;
    // Relax signal selection on the requested source only. Keep the requested
    // desktop size and the timing of the other monitor supplied explicitly.
    for(UINT i=0;i<d.np;i++){
        DISPLAYCONFIG_PATH_TARGET_INFO *t=&d.paths[i].targetInfo;
        if(t->modeInfoIdx==DISPLAYCONFIG_PATH_MODE_IDX_INVALID){
            t->refreshRate=(DISPLAYCONFIG_RATIONAL){0,0};
            t->scanLineOrdering=DISPLAYCONFIG_SCANLINE_ORDERING_UNSPECIFIED;
        }
    }
    if(!isSameMonitor(device,id))return false;
    return setPaths(d.np,d.paths,d.nm,d.modes,d.np==1);
}
#endif
