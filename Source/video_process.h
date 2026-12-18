#ifndef ALLYPAD_VIDEO_PROCESS_H
#define ALLYPAD_VIDEO_PROCESS_H
#include "video_protocol.h"
typedef struct { HANDLE process,tree,input;DWORD pid;bool sunshine;} OwnedProcess;
static bool childRunning(OwnedProcess *p){
    return p->process && WaitForSingleObject(p->process,0)==WAIT_TIMEOUT;
}
static BOOL CALLBACK closeOwnUI(HWND h,LPARAM pid){
    DWORD owner=0;GetWindowThreadProcessId(h,&owner);
    if(owner==(DWORD)pid && IsWindowVisible(h))PostMessageW(h,WM_CLOSE,0,0);
    return TRUE;
}
static void childClose(OwnedProcess *p){
    if(childRunning(p)){
        if(p->sunshine){
            // Console is private to this child. Never signal our parent's console.
            if(AttachConsole(p->pid)){
                DWORD list[4];DWORD n=GetConsoleProcessList(list,4);
                if(n==2 && (list[0]==p->pid||list[1]==p->pid)){
                    SetConsoleCtrlHandler(NULL,TRUE);
                    GenerateConsoleCtrlEvent(CTRL_C_EVENT,0);
                    Sleep(75);
                }
                FreeConsole();
            }
        }else EnumWindows(closeOwnUI,(LPARAM)p->pid);
        WaitForSingleObject(p->process,p->sunshine?4400:1900);
    }
    if(p->tree)CloseHandle(p->tree);
    if(p->process){WaitForSingleObject(p->process,750);CloseHandle(p->process);}
    if(p->input)CloseHandle(p->input);
    *p=(OwnedProcess){0};
}
// Build a child-only environment. Prevent a second local mouse and input
// processing from triggering on the same physical controller in Moonlight.
static wchar_t *moonEnvironment(void){
    static const wchar_t *vars[]={L"NO_GAMEPAD_QUIT=1",L"SDL_XINPUT_ENABLED=0",
      L"STREAM_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=0xFFFF/0xFFFE",L"SDL_JOYSTICK_HIDAPI=0"};
    wchar_t *env=GetEnvironmentStringsW();if(!env)return NULL;
    size_t n=1;
    for(wchar_t *s=env;*s;s+=wcslen(s)+1)n+=wcslen(s)+1;
    for(int i=0;i<COUNT(vars);i++)n+=wcslen(vars[i])+1;
    wchar_t *copy=calloc(n,sizeof(wchar_t)),*dst=copy;
    if(copy){
        for(wchar_t *s=env;*s;s+=wcslen(s)+1){
            bool keep=true;
            for(int i=0;i<COUNT(vars);i++){
                size_t len=(size_t)(wcschr(vars[i],L'=')-vars[i])+1;
                if(!_wcsnicmp(s,vars[i],len))keep=false;
            }
            if(keep){wcscpy(dst,s);dst+=wcslen(s)+1;}
        }
        for(int i=0;i<COUNT(vars);i++){wcscpy(dst,vars[i]);dst+=wcslen(dst)+1;}
    }
    FreeEnvironmentStringsW(env);return copy;
}
enum { SUN_RUN,SUN_INIT,MOON_LIST,MOON_PAIR,MOON_PLAY };
static bool launchChild(VideoJob *j,OwnedProcess *p,int kind,const wchar_t *args){
    SECURITY_ATTRIBUTES sa={sizeof(sa),NULL,TRUE};
    STARTUPINFOW si={.cb=sizeof(si)};
    PROCESS_INFORMATION pi={0};HANDLE rd=NULL,nil=INVALID_HANDLE_VALUE;
    wchar_t cmd[1320],*env=NULL;
    bool ok=false,server=kind==SUN_RUN;
    DWORD flags=CREATE_SUSPENDED|CREATE_UNICODE_ENVIRONMENT;
    if(abortVideo() || wcslen(j->exe)+wcslen(args)>1290)return false;
    swprintf(cmd,COUNT(cmd),L"\"%ls\" %ls",j->exe,args);
    p->tree=CreateJobObjectW(NULL,NULL);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION lim={0};
    lim.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if(!p->tree || !SetInformationJobObject(p->tree,JobObjectExtendedLimitInformation,&lim,sizeof(lim)))goto done;
    if(server){
        if(!CreatePipe(&rd,&p->input,&sa,0) || !SetHandleInformation(p->input,HANDLE_FLAG_INHERIT,0))goto done;
        nil=CreateFileW(L"NUL",GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,NULL);
        if(nil==INVALID_HANDLE_VALUE)goto done;
        si.dwFlags=STARTF_USESTDHANDLES|STARTF_USESHOWWINDOW;si.wShowWindow=SW_HIDE;
        si.hStdInput=rd;si.hStdOutput=si.hStdError=nil;flags|=CREATE_NEW_CONSOLE;
    }else if(kind!=MOON_PLAY){
        flags|=CREATE_NO_WINDOW;si.dwFlags=STARTF_USESHOWWINDOW;si.wShowWindow=SW_HIDE;
    }
    if(!j->host){env=moonEnvironment();if(!env)goto done;}
    if(!CreateProcessW(j->exe,cmd,NULL,NULL,server,flags,env,j->cwd,&si,&pi))goto done;
    if(!AssignProcessToJobObject(p->tree,pi.hProcess) || ResumeThread(pi.hThread)==(DWORD)-1){
        TerminateProcess(pi.hProcess,1);CloseHandle(pi.hProcess);
    }else{
        p->pid=pi.dwProcessId;p->process=pi.hProcess;p->sunshine=server;ok=true;
        if(kind==MOON_PLAY || kind==MOON_PAIR)AllowSetForegroundWindow(p->pid);
    }
    CloseHandle(pi.hThread);
done:
    SecureZeroMemory(cmd,sizeof(cmd));free(env);
    if(rd)CloseHandle(rd);
    if(nil!=INVALID_HANDLE_VALUE)CloseHandle(nil);
    if(!ok)childClose(p);
    return ok;
}
static bool shortCommand(VideoJob *j,int kind,const wchar_t *args,int ms){
    OwnedProcess p={0};
    if(!launchChild(j,&p,kind,args))return false;
    uint64_t end=clockUs()+1000ULL*ms;
    while(!abortVideo() && clockUs()<end && WaitForSingleObject(p.process,65)==WAIT_TIMEOUT){}
    DWORD code=1;
    bool ok=GetExitCodeProcess(p.process,&code) && !code;
    childClose(&p);return ok;
}
// Serverinfo is an unauthenticated readiness probe only, never a transport
// for PINs, configuration or paired credentials. Bind to a single local IPv4.
static bool serverHas10;
static int serverProbe(uint32_t ip,uint32_t token){
    if(ip!=0x7f000001 && !local4(ip))return 0;
    wchar_t addr[48];addressText(addr,ip,false);
    char content[12288],marker[80];DWORD used=0,read=0;
    int status=0;
    HINTERNET session=WinHttpOpen(L"AllyPad/1.10",WINHTTP_ACCESS_TYPE_NO_PROXY,NULL,NULL,0),site=NULL,req=NULL;
    if(!session)goto done;
    WinHttpSetTimeouts(session,400,480,750,850);
    site=WinHttpConnect(session,addr,STREAM_PORT,0);if(!site)goto done;
    req=WinHttpOpenRequest(site,L"GET",L"/serverinfo",NULL,NULL,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_REFRESH);
    if(!req)goto done;
    DWORD disabled=WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_AUTHENTICATION|WINHTTP_DISABLE_COOKIES;
    if(!WinHttpSetOption(req,WINHTTP_OPTION_DISABLE_FEATURE,&disabled,sizeof(disabled)) ||
       !WinHttpSendRequest(req,NULL,0,NULL,0,0,0) || !WinHttpReceiveResponse(req,NULL))goto done;
    while(used<sizeof(content)-1){
        if(!WinHttpReadData(req,content+used,sizeof(content)-1-used,&read))goto done;
        if(!read)break;
        used+=read;
    }
    content[used]=0;
    snprintf(marker,sizeof(marker),"<hostname>AllyPad-%08X</hostname>",(unsigned)token);
    if(!strstr(content,marker))status=-1;
    else{
        const char *m=strstr(content,"<ServerCodecModeSupport>");
        serverHas10=m && codec10bit((unsigned)strtoul(m+strlen("<ServerCodecModeSupport>"),NULL,10));
        status=strstr(content,"SUNSHINE_SERVER_BUSY")?2:1;
    }
done:
    if(req)WinHttpCloseHandle(req);
    if(site)WinHttpCloseHandle(site);
    if(session)WinHttpCloseHandle(session);
    return status;
}
static char *readLogBytes(const wchar_t *path,int maxLen,bool tail){
    HANDLE h=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,0,NULL);
    if(h==INVALID_HANDLE_VALUE)return NULL;
    if(tail){
        LARGE_INTEGER size;
        if(GetFileSizeEx(h,&size) && size.QuadPart>maxLen){
            size.QuadPart-=maxLen;
            if(!SetFilePointerEx(h,size,NULL,FILE_BEGIN)){CloseHandle(h);return NULL;}
        }
    }
    char *text=malloc(maxLen+1);DWORD got=0;
    if(text && ReadFile(h,text,maxLen,&got,NULL))text[got]=0;
    else {free(text);text=NULL;}
    CloseHandle(h);return text;
}
static char *readTextPart(const wchar_t *path,int maxLen){
    return readLogBytes(path,maxLen,false);
}
#endif
