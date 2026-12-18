#ifndef ALLYPAD_DISPLAY_PATHS_H
#define ALLYPAD_DISPLAY_PATHS_H
// Only an extended desktop with two paths, one embedded panel and one
// selected physical external output, is eligible. Never guess on mirrors.
typedef struct {
    UINT np,nm;
    DISPLAYCONFIG_PATH_INFO paths[4];
    DISPLAYCONFIG_MODE_INFO modes[20];
    int external;
} OutputPaths;
static bool queryPaths(OutputPaths *d){
    d->np=COUNT(d->paths);d->nm=COUNT(d->modes);
    return QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS,&d->np,d->paths,&d->nm,d->modes,NULL)==ERROR_SUCCESS;
}
static bool externalAvailable(OutputPaths *d,const wchar_t *device){
    if(!queryPaths(d) || d->np!=2)return false;
    int internal=-1,index=-1;
    for(int i=0;i<2;i++){
        DISPLAYCONFIG_PATH_INFO p=d->paths[i];
        DISPLAYCONFIG_SOURCE_DEVICE_NAME name={0};
        name.header=(DISPLAYCONFIG_DEVICE_INFO_HEADER){DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME,
              sizeof(name),p.sourceInfo.adapterId,p.sourceInfo.id};
        if(DisplayConfigGetDeviceInfo(&name.header)!=ERROR_SUCCESS)return false;
        int t=p.targetInfo.outputTechnology;
        if(t==DISPLAYCONFIG_OUTPUT_TECHNOLOGY_INTERNAL || t==DISPLAYCONFIG_OUTPUT_TECHNOLOGY_LVDS ||
           t==DISPLAYCONFIG_OUTPUT_TECHNOLOGY_DISPLAYPORT_EMBEDDED || t==DISPLAYCONFIG_OUTPUT_TECHNOLOGY_UDI_EMBEDDED){
            if(!_wcsicmp(name.viewGdiDeviceName,device))return false;
            internal=i;
        }else if(!_wcsicmp(name.viewGdiDeviceName,device) &&
           (t==DISPLAYCONFIG_OUTPUT_TECHNOLOGY_HDMI || t==DISPLAYCONFIG_OUTPUT_TECHNOLOGY_DISPLAYPORT_EXTERNAL ||
            t==DISPLAYCONFIG_OUTPUT_TECHNOLOGY_DVI || t==DISPLAYCONFIG_OUTPUT_TECHNOLOGY_HD15))index=i;
    }
    d->external=index;
    return internal>=0 && index>=0 && index!=internal;
}
static bool setPaths(UINT np,DISPLAYCONFIG_PATH_INFO *p,UINT nm,DISPLAYCONFIG_MODE_INFO *m,bool flexible){
    DWORD f=SDC_USE_SUPPLIED_DISPLAY_CONFIG|(flexible?SDC_ALLOW_CHANGES:0);
    if(SetDisplayConfig(np,p,nm,m,SDC_VALIDATE|f)!=ERROR_SUCCESS)return false;
    return SetDisplayConfig(np,p,nm,m,SDC_APPLY|f)==ERROR_SUCCESS;
}
static bool soloExternal(const OutputPaths *d){
    DISPLAYCONFIG_PATH_INFO p=d->paths[d->external];
    unsigned a=p.sourceInfo.modeInfoIdx,b=p.targetInfo.modeInfoIdx;
    if(a>=d->nm || b>=d->nm || d->modes[a].infoType!=DISPLAYCONFIG_MODE_INFO_TYPE_SOURCE ||
       d->modes[b].infoType!=DISPLAYCONFIG_MODE_INFO_TYPE_TARGET)return false;
    DISPLAYCONFIG_MODE_INFO m[]={d->modes[a],d->modes[b]};
    p.sourceInfo.modeInfoIdx=0;p.targetInfo.modeInfoIdx=1;
    m[0].sourceMode.position.x=0;m[0].sourceMode.position.y=0;
    return setPaths(1,&p,2,m,false);
}
static bool restorePaths(OutputPaths *saved){
    for(int attempt=0;attempt<5;attempt++){
        OutputPaths now={0};
        if(queryPaths(&now)){
            if(now.np!=1)return true; // An explicit topology change takes precedence.
            DISPLAYCONFIG_PATH_TARGET_INFO t=saved->paths[saved->external].targetInfo,c=now.paths[0].targetInfo;
            if(t.id!=c.id || t.adapterId.LowPart!=c.adapterId.LowPart ||
               t.adapterId.HighPart!=c.adapterId.HighPart)return true;
            if(setPaths(saved->np,saved->paths,saved->nm,saved->modes,attempt>1))return true;
        }
        Sleep(260);
    }
    return false;
}
#endif
