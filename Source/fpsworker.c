// Local, isolated PresentMon host. No Winsock, no remote commands, no input
// injection and no CSV file. Communicates aggregated frame statistics to one parent.
#define WIN32_LEAN_AND_MEAN
#define UNICODE
#define _UNICODE
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include <shlobj.h>
#include <bcrypt.h>
#include <evntrace.h>
#include <stdio.h>
#include <wchar.h>
#include "fpsshared.h"
#include "fpscalc.h"
static const BYTE pmHash[32]={
 0x80,0x9c,0x33,0x96,0x27,0x13,0x6c,0xb6,0x18,0xb1,0xc7,0x02,0xa3,0x30,0x04,0x56,
 0x14,0xd9,0x0b,0xed,0x42,0xa9,0xa4,0xc7,0x4f,0x0d,0x81,0x7d,0x81,0x42,0x84,0x5a
};
static bool pmValid(BYTE *src,DWORD n){
    BYTE hash[32];
    return src && n==980320 && !BCryptHash(BCRYPT_SHA256_ALG_HANDLE,NULL,0,src,n,hash,32) && !memcmp(hash,pmHash,32);
}
static bool elevated(void){
    HANDLE token;
    if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token))return true;
    TOKEN_ELEVATION te;DWORD len=0;
    bool admin=!GetTokenInformation(token,TokenElevation,&te,sizeof(te),&len) || te.TokenIsElevated;
    CloseHandle(token);return admin;
}
static void endTrace(const wchar_t *session){
    struct { EVENT_TRACE_PROPERTIES p; wchar_t buf[2048]; } e={0};
    e.p.Wnode.BufferSize=sizeof(e);e.p.LoggerNameOffset=sizeof(e.p);
    e.p.LogFileNameOffset=sizeof(e.p)+1024*sizeof(wchar_t);
    ControlTraceW(0,session,&e.p,EVENT_TRACE_CONTROL_STOP);
}
static PMReader csv;
static Graph history;
static DWORD runMeter(HANDLE parent,DWORD parentId,PMShared *shared){
    DWORD ret=FPS_ERROR,random[3];
    wchar_t root[MAX_PATH]={0},folder[MAX_PATH]={0},path[MAX_PATH]={0},session[80]={0},cmd[768];
    PROCESS_INFORMATION process={0};HANDLE job=NULL,rd=NULL,wr=NULL,nil=INVALID_HANDLE_VALUE,file=INVALID_HANDLE_VALUE;
    bool admin=elevated(),created=false,started=false;
    if(admin){
        if(FAILED(SHGetFolderPathW(NULL,CSIDL_PROGRAM_FILES,NULL,SHGFP_TYPE_CURRENT,root)))goto cleanup;
    }else{
        DWORD n=GetTempPathW(MAX_PATH,root);if(!n || n>=MAX_PATH-95)goto cleanup;
        if(root[n-1]==L'\\')root[n-1]=0;
    }
    if(!root[0] || wcslen(root)>MAX_PATH-95 ||
       BCryptGenRandom(NULL,(BYTE*)random,sizeof(random),BCRYPT_USE_SYSTEM_PREFERRED_RNG))goto cleanup;
    swprintf(session,80,L"AllyPadFPS-%08lX%08lX%08lX",random[0],random[1],random[2]);
    swprintf(folder,MAX_PATH,L"%ls\\%ls",root,session);
    if(!CreateDirectoryW(folder,NULL))goto cleanup;
    created=true;
    swprintf(path,MAX_PATH,L"%ls\\PresentMon-2.6.1-x64.exe",folder);
    HRSRC res=FindResourceW(NULL,MAKEINTRESOURCEW(104),RT_RCDATA);
    if(!res)goto cleanup;
    DWORD size=SizeofResource(NULL,res),n=0;
    BYTE *data=(BYTE*)LockResource(LoadResource(NULL,res));
    if(!pmValid(data,size))goto cleanup;
    file=CreateFileW(path,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    if(file==INVALID_HANDLE_VALUE || !WriteFile(file,data,size,&n,NULL) || n!=size || !FlushFileBuffers(file))goto cleanup;
    CloseHandle(file);
    file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(file==INVALID_HANDLE_VALUE || GetFileSize(file,NULL)!=size)goto cleanup;
    BYTE *check=malloc(size);
    bool ok=check && ReadFile(file,check,size,&n,NULL) && n==size && pmValid(check,n);
    free(check);if(!ok)goto cleanup;
    SECURITY_ATTRIBUTES sa={sizeof(sa),NULL,TRUE};
    if(!CreatePipe(&rd,&wr,&sa,262144) || !SetHandleInformation(rd,HANDLE_FLAG_INHERIT,0))goto cleanup;
    nil=CreateFileW(L"NUL",GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,NULL);
    if(nil==INVALID_HANDLE_VALUE)goto cleanup;
    STARTUPINFOW si={.cb=sizeof(si),.dwFlags=STARTF_USESTDHANDLES,.hStdInput=nil,.hStdOutput=wr,.hStdError=nil};
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION lim={0};
    lim.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    job=CreateJobObjectW(NULL,NULL);
    if(!job || !SetInformationJobObject(job,JobObjectExtendedLimitInformation,&lim,sizeof(lim)))goto cleanup;
    swprintf(cmd,768,L"\"%ls\" --session_name %ls --output_stdout --v2_metrics --track_frame_type --no_track_input --no_track_gpu --no_console_stats",path,session);
    if(shared->stop || WaitForSingleObject(parent,0)!=WAIT_TIMEOUT)goto cleanup;
    if(!CreateProcessW(path,cmd,NULL,NULL,TRUE,CREATE_NO_WINDOW|CREATE_SUSPENDED,NULL,folder,&si,&process))goto cleanup;
    if(!AssignProcessToJobObject(job,process.hProcess) || ResumeThread(process.hThread)==(DWORD)-1)goto cleanup;
    started=true;CloseHandle(wr);wr=NULL;
    SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
    uint64_t start=GetTickCount64(),publish=0;
    ret=admin?FPS_ERROR:FPS_GRANT;
    while(!shared->stop && WaitForSingleObject(parent,0)==WAIT_TIMEOUT){
        if(WaitForSingleObject(process.hProcess,0)!=WAIT_TIMEOUT)break;
        uint64_t now=GetTickCount64();
        DWORD pid=0;
        HWND fg=GetForegroundWindow();if(fg)GetWindowThreadProcessId(fg,&pid);
        selectProcess(&csv,pid==parentId?0:pid);
        for(int i=0;i<32;i++){
            DWORD avail=0,bytes=0;char buf[16384];
            if(!PeekNamedPipe(rd,NULL,0,NULL,&avail,NULL))goto cleanup;
            if(!avail)break;
            if(!ReadFile(rd,buf,min((DWORD)sizeof(buf),avail),&bytes,NULL) || !bytes)goto cleanup;
            pmFeed(&csv,buf,bytes,now);
        }
        if(now>=publish){
            const SwapHistory *best=NULL;
            unsigned rate=pmBest(&csv,now,&best);
            pmGraph(best,&history);
            if(!best || !rate)memset(&history,0,sizeof(history));
            // Writers never wait for the UI. Odd numbers denote a copy in progress.
            InterlockedIncrement(&shared->revision);
            shared->graph=history;
            InterlockedExchange(&shared->fps,(LONG)rate);
            InterlockedIncrement(&shared->revision);
            if(csv.header || now-start>2500)InterlockedExchange(&shared->state,FPS_READY);
            publish=now+120;
        }
        WaitForSingleObject(parent,12);
    }
    if(shared->stop || WaitForSingleObject(parent,0)!=WAIT_TIMEOUT)ret=FPS_OFF;
cleanup:
    if(process.hProcess){
        if(started){
            endTrace(session);
            if(rd){CloseHandle(rd);rd=NULL;}
        }
        if(WaitForSingleObject(process.hProcess,350)==WAIT_TIMEOUT){
            TerminateProcess(process.hProcess,0);WaitForSingleObject(process.hProcess,1000);
        }
        if(started)endTrace(session);
        CloseHandle(process.hThread);CloseHandle(process.hProcess);
    }
    if(job)CloseHandle(job);
    if(wr)CloseHandle(wr);
    if(rd)CloseHandle(rd);
    if(nil!=INVALID_HANDLE_VALUE)CloseHandle(nil);
    if(file!=INVALID_HANDLE_VALUE)CloseHandle(file);
    if(created){DeleteFileW(path);RemoveDirectoryW(folder);}
    SecureZeroMemory(&csv,sizeof(csv));
    return ret;
}
int WINAPI WinMain(HINSTANCE a,HINSTANCE b,LPSTR args,int d){
    (void)a;(void)b;(void)d;
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    DWORD pid=0,x=0,y=0,z=0;
    if(sscanf(args,"%lu %lx %lx %lx",&pid,&x,&y,&z)!=4 || !pid)return FPS_ERROR;
    wchar_t name[96];meterName(name,pid,x,y,z);
    HANDLE parent=OpenProcess(SYNCHRONIZE,FALSE,pid);
    if(!parent)return FPS_ERROR;
    HANDLE map=OpenFileMappingW(FILE_MAP_WRITE|FILE_MAP_READ,FALSE,name);
    PMShared *v=map?(PMShared*)MapViewOfFile(map,FILE_MAP_WRITE|FILE_MAP_READ,0,0,sizeof(PMShared)):NULL;
    DWORD result=FPS_ERROR;
    if(v){
        result=runMeter(parent,pid,v);
        InterlockedExchange(&v->fps,0);InterlockedExchange(&v->state,(LONG)result);
        UnmapViewOfFile(v);
    }
    if(map)CloseHandle(map);
    CloseHandle(parent);return (int)result;
}
