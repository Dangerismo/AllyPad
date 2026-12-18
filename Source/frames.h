#include "fpsshared.h"
static HANDLE fpsMap,fpsProcess;
static PMShared *fpsView;
static volatile LONG measuredFPS,meterState;
static bool meterTried;
static Graph meterGraph;
static LONG meterRevision;
static void releaseMeter(void){
    if(fpsProcess){CloseHandle(fpsProcess);fpsProcess=NULL;}
    if(fpsView){UnmapViewOfFile(fpsView);fpsView=NULL;}
    if(fpsMap){CloseHandle(fpsMap);fpsMap=NULL;}
    EnterCriticalSection(&guard);meterGraph=(Graph){0};LeaveCriticalSection(&guard);
    meterRevision=0;
    InterlockedExchange(&measuredFPS,0);
}
static void stopMeter(void){
    if(fpsView)InterlockedExchange(&fpsView->stop,1);
    if(fpsProcess)WaitForSingleObject(fpsProcess,1100);
    releaseMeter();InterlockedExchange(&meterState,FPS_OFF);
}
static void checkMeter(void){
    if(!fpsView||!fpsProcess)return;
    if(WaitForSingleObject(fpsProcess,0)!=WAIT_TIMEOUT){
        DWORD reason=0;GetExitCodeProcess(fpsProcess,&reason);
        InterlockedExchange(&meterState,reason==FPS_GRANT?FPS_GRANT:FPS_ERROR);
        releaseMeter();
    }else{
        LONG seq=fpsView->revision;
        if((seq&1) || seq==meterRevision)return;
        MemoryBarrier();
        LONG v=fpsView->fps,state=fpsView->state;
        Graph g=fpsView->graph;
        MemoryBarrier();
        if(seq!=fpsView->revision)return;
        meterRevision=seq;
        EnterCriticalSection(&guard);meterGraph=g;LeaveCriticalSection(&guard);
        InterlockedExchange(&meterState,state>=FPS_START && state<=FPS_ERROR?state:FPS_START);
        InterlockedExchange(&measuredFPS,v>0 && v<=2000?v:0);
    }
}
// The helper image is compiled into the app. Write and compare its full contents
// before launching, keeping a read-only handle open through the start operation.
static void startMeter(bool ask){
    if(role!=GAMING || fpsProcess)return;
    meterTried=true;
    wchar_t file[MAX_PATH]={0},folder[MAX_PATH]={0},name[96],args[96];
    DWORD pid=GetCurrentProcessId(),rnd[3],n=0;
    HANDLE out=INVALID_HANDLE_VALUE;
    DWORD failure=FPS_ERROR;
    if(BCryptGenRandom(NULL,(BYTE*)rnd,sizeof(rnd),BCRYPT_USE_SYSTEM_PREFERRED_RNG))goto done;
    meterName(name,pid,rnd[0],rnd[1],rnd[2]);
    swprintf(args,96,L"%lu %08lX %08lX %08lX",pid,rnd[0],rnd[1],rnd[2]);
    fpsMap=CreateFileMappingW(INVALID_HANDLE_VALUE,NULL,PAGE_READWRITE,0,sizeof(PMShared),name);
    if(!fpsMap || GetLastError()==ERROR_ALREADY_EXISTS)goto done;
    fpsView=(PMShared*)MapViewOfFile(fpsMap,FILE_MAP_WRITE|FILE_MAP_READ,0,0,sizeof(PMShared));
    if(!fpsView)goto done;
    fpsView->state=FPS_START;
    HRSRC res=FindResourceW(NULL,MAKEINTRESOURCEW(104),RT_RCDATA);
    if(!res)goto done;
    DWORD size=SizeofResource(NULL,res);BYTE *data=(BYTE*)LockResource(LoadResource(NULL,res));
    BYTE digest[32];
    if(!data || size<980320 || size>4096000 || BCryptHash(BCRYPT_SHA256_ALG_HANDLE,NULL,0,data,size,digest,32))goto done;
    DWORD len=GetEnvironmentVariableW(L"LOCALAPPDATA",folder,MAX_PATH);
    if(!len || len>=MAX_PATH-72)goto done;
    wcscat(folder,L"\\AllyPad");
    if(!CreateDirectoryW(folder,NULL) && GetLastError()!=ERROR_ALREADY_EXISTS)goto done;
    swprintf(file,MAX_PATH,L"%ls\\AllyPadFPS-%02x%02x%02x%02x%02x%02x.exe",folder,digest[0],digest[1],digest[2],digest[3],digest[4],digest[5]);
    out=CreateFileW(file,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    if(out!=INVALID_HANDLE_VALUE){
        bool ok=WriteFile(out,data,size,&n,NULL) && n==size && FlushFileBuffers(out);
        CloseHandle(out);out=INVALID_HANDLE_VALUE;
        if(!ok){DeleteFileW(file);goto done;}
    }
    out=CreateFileW(file,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(out==INVALID_HANDLE_VALUE || GetFileSize(out,NULL)!=size)goto done;
    BYTE *buf=malloc(size);
    bool valid=buf && ReadFile(out,buf,size,&n,NULL) && n==size && !memcmp(buf,data,size);
    free(buf);if(!valid)goto done;
    if(ask){
        SHELLEXECUTEINFOW se={.cbSize=sizeof(se),.fMask=SEE_MASK_NOCLOSEPROCESS|SEE_MASK_NOASYNC|SEE_MASK_FLAG_NO_UI,
            .hwnd=win,.lpVerb=L"runas",.lpFile=file,.lpParameters=args,.lpDirectory=folder,.nShow=SW_SHOWNORMAL};
        failure=FPS_GRANT;
        if(ShellExecuteExW(&se))fpsProcess=se.hProcess;
    }else{
        PROCESS_INFORMATION pi={0};STARTUPINFOW si={.cb=sizeof(si)};wchar_t cmd[420];
        swprintf(cmd,420,L"\"%ls\" %ls",file,args);
        if(CreateProcessW(file,cmd,NULL,NULL,FALSE,0,NULL,folder,&si,&pi)){
            fpsProcess=pi.hProcess;CloseHandle(pi.hThread);
        }
    }
done:
    if(out!=INVALID_HANDLE_VALUE)CloseHandle(out);
    if(!fpsProcess)releaseMeter();
    InterlockedExchange(&meterState,fpsProcess?FPS_START:failure);
}
