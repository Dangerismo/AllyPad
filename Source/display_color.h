#ifndef ALLYPAD_DISPLAY_COLOR_H
#define ALLYPAD_DISPLAY_COLOR_H
// Use the active path, not a model name, panel bit depth or an ICC profile.
// Older Windows has one Advanced Color switch. Windows 11 can also expose WCG.
typedef struct {
    DISPLAYCONFIG_DEVICE_INFO_HEADER header;
    UINT32 flags,encoding,bits,mode;
} ColorInfo2;
typedef struct {DISPLAYCONFIG_DEVICE_INFO_HEADER header;UINT32 enabled;} ColorSwitch;
typedef struct {bool known,capable,hdr,modern;LUID adapter;UINT id;} ColorState;
static ColorState colorState(const wchar_t *device){
    ColorState state={0};
    for(int attempt=0;attempt<3;attempt++){
        UINT np=0,nm=0;
        if(GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS,&np,&nm)!=ERROR_SUCCESS ||
           !np || !nm || np>512 || nm>4096)break;
        DISPLAYCONFIG_PATH_INFO *paths=calloc(np,sizeof(*paths));
        DISPLAYCONFIG_MODE_INFO *modes=calloc(nm,sizeof(*modes));
        if(!paths || !modes){free(paths);free(modes);break;}
        LONG err=QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS,&np,paths,&nm,modes,NULL);
        int matches=0;
        if(err==ERROR_SUCCESS)for(UINT i=0;i<np;i++){
            DISPLAYCONFIG_SOURCE_DEVICE_NAME name={0};
            name.header=(DISPLAYCONFIG_DEVICE_INFO_HEADER){DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME,
               sizeof(name),paths[i].sourceInfo.adapterId,paths[i].sourceInfo.id};
            if(DisplayConfigGetDeviceInfo(&name.header)!=ERROR_SUCCESS ||
               _wcsicmp(device,name.viewGdiDeviceName))continue;
            state.adapter=paths[i].targetInfo.adapterId;state.id=paths[i].targetInfo.id;matches++;
        }
        free(modes);free(paths);
        if(err==ERROR_INSUFFICIENT_BUFFER)continue;
        if(matches!=1)return (ColorState){0}; // No guessing for duplicated outputs.
        ColorInfo2 info={.header={(DISPLAYCONFIG_DEVICE_INFO_TYPE)15,sizeof(info),state.adapter,state.id}};
        if(DisplayConfigGetDeviceInfo(&info.header)==ERROR_SUCCESS){
            state.known=true;state.modern=true;
            state.hdr=info.mode==2; // DISPLAYCONFIG_ADVANCED_COLOR_MODE_HDR
            state.capable=state.hdr || ((info.flags&16u) && !(info.flags&8u));
        }else{
            DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO legacy={0};
            legacy.header=(DISPLAYCONFIG_DEVICE_INFO_HEADER){(DISPLAYCONFIG_DEVICE_INFO_TYPE)9,sizeof(legacy),state.adapter,state.id};
            if(DisplayConfigGetDeviceInfo(&legacy.header)==ERROR_SUCCESS && !legacy.wideColorEnforced){
                state.known=true;state.hdr=legacy.advancedColorEnabled;
                state.capable=state.hdr || (legacy.advancedColorSupported && !legacy.advancedColorForceDisabled);
            }
        }
        break;
    }
    return state;
}
static bool changeColor(const wchar_t *device,bool hdr){
    ColorState c=colorState(device);if(!c.known)return false;
    if(c.hdr==hdr)return true;
    if(!c.capable)return false;
    ColorSwitch s={.header={(DISPLAYCONFIG_DEVICE_INFO_TYPE)(c.modern?16:10),sizeof(s),c.adapter,c.id},.enabled=hdr};
    if(DisplayConfigSetDeviceInfo(&s.header)!=ERROR_SUCCESS)return false;
    for(int i=0;i<18;i++){
        Sleep(100);
        ColorState after=colorState(device);
        if(after.known && after.hdr==hdr)return true;
    }
    return false;
}
static unsigned primaryIndex(void){
    MONITORINFOEXW mi={.cbSize=sizeof(mi)};
    if(!GetMonitorInfoW(MonitorFromPoint((POINT){0,0},MONITOR_DEFAULTTOPRIMARY),(MONITORINFO*)&mi))return 0;
    wchar_t *id=wcsstr(mi.szDevice,L"DISPLAY");
    return id?(unsigned)wcstoul(id+7,NULL,10):0;
}
static ColorState readPanelColor(unsigned index){
    if(!index)return (ColorState){0};
    wchar_t device[48];swprintf(device,COUNT(device),L"\\\\.\\DISPLAY%u",index);
    return colorState(device);
}
#endif
