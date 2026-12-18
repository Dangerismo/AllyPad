#include <winhttp.h>
// Verified x64 setup from the Microsoft WinGet manifest ViGEm.ViGEmBus 1.22.0.
// Only the explicit local button can start the download. Never run as admin here.
static HANDLE setupThread;
static volatile LONG progress;
static TextId installInfo;
static const BYTE pinned[32]={
 0x89,0x22,0x0A,0x78,0x65,0x07,0x6B,0x34,0x28,0x92,0xF9,0x88,0x65,0xF3,0x49,0x9F,
 0xB7,0xC4,0xCF,0xD6,0x73,0x15,0x9E,0x89,0xD3,0x52,0xC3,0x60,0xFD,0x01,0x4C,0x6A
};
static DWORD WINAPI installWorker(void *unused){
    (void)unused;
    HINTERNET session=NULL,site=NULL,req=NULL;
    HANDLE out=INVALID_HANDLE_VALUE;
    wchar_t path[MAX_PATH]={0},folder[MAX_PATH]={0},base[MAX_PATH]={0};
    BYTE digest[32],rnd[12];
    DWORD code=0,size=sizeof(code),got=0,written=0,total=0,result=1;
    const DWORD cap=24*1024*1024;
    BYTE *data=malloc(cap);
    if(!data)goto done;
    InterlockedExchange(&progress,1);
    session=WinHttpOpen(L"AllyPad/1.10",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,NULL,NULL,0);
    if(!session)goto done;
    WinHttpSetTimeouts(session,6000,8000,12000,18000);
    site=WinHttpConnect(session,L"github.com",INTERNET_DEFAULT_HTTPS_PORT,0);
    if(!site)goto done;
    req=WinHttpOpenRequest(site,L"GET",L"/nefarius/ViGEmBus/releases/download/v1.22.0/ViGEmBus_1.22.0_x64_x86_arm64.exe",
        NULL,NULL,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE);
    if(!req || !WinHttpSendRequest(req,NULL,0,NULL,0,0,0) || !WinHttpReceiveResponse(req,NULL))goto done;
    if(!WinHttpQueryHeaders(req,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,NULL,&code,&size,NULL) || code!=200) goto done;
    do{
        if(total>=cap || !WinHttpReadData(req,data+total,min(65536u,cap-total),&got))goto done;
        total+=got;
        if(WaitForSingleObject(quit,0)==WAIT_OBJECT_0)goto done;
    }while(got);
    result=2;InterlockedExchange(&progress,2);
    if(!total || BCryptHash(BCRYPT_SHA256_ALG_HANDLE,NULL,0,data,total,digest,32) || memcmp(digest,pinned,32))goto done;
    result=3;
    DWORD len=GetTempPathW(COUNT(base),base);
    if(!len || len>=MAX_PATH-72 || BCryptGenRandom(NULL,rnd,sizeof(rnd),BCRYPT_USE_SYSTEM_PREFERRED_RNG))goto done;
    swprintf(folder,COUNT(folder),L"%lsAllyPad-%02X%02X%02X%02X%02X%02X%02X%02X%02X%02X%02X%02X",
        base,rnd[0],rnd[1],rnd[2],rnd[3],rnd[4],rnd[5],rnd[6],rnd[7],rnd[8],rnd[9],rnd[10],rnd[11]);
    if(!CreateDirectoryW(folder,NULL)){folder[0]=0;goto done;}
    swprintf(path,COUNT(path),L"%ls\\ViGEmBus_1.22.0.exe",folder);
    out=CreateFileW(path,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    if(out==INVALID_HANDLE_VALUE){path[0]=0;goto done;}
    if(!WriteFile(out,data,total,&written,NULL) || written!=total || !FlushFileBuffers(out))goto done;
    CloseHandle(out);
    out=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(out==INVALID_HANDLE_VALUE || GetFileSize(out,NULL)!=total || !ReadFile(out,data,total,&got,NULL) ||
       got!=total || BCryptHash(BCRYPT_SHA256_ALG_HANDLE,NULL,0,data,total,digest,32) || memcmp(digest,pinned,32))goto done;
    if(WaitForSingleObject(quit,0)==WAIT_OBJECT_0)goto done;
    InterlockedExchange(&progress,3);result=4;
    SHELLEXECUTEINFOW start={0};
    start.cbSize=sizeof(start);start.fMask=SEE_MASK_NOCLOSEPROCESS|SEE_MASK_NOASYNC;
    start.hwnd=win;start.lpVerb=L"runas";start.lpFile=path;start.lpDirectory=folder;
    start.lpParameters=L"/exenoui /qn /norestart";start.nShow=SW_SHOWNORMAL;
    if(!ShellExecuteExW(&start)||!start.hProcess)goto done;
    InterlockedExchange(&progress,4);
    WaitForSingleObject(start.hProcess,INFINITE);
    code=1;GetExitCodeProcess(start.hProcess,&code); CloseHandle(start.hProcess);
    result=(!code)?0:code==3010?5:6;
done:
    if(out!=INVALID_HANDLE_VALUE)CloseHandle(out);
    if(path[0])DeleteFileW(path);
    if(folder[0])RemoveDirectoryW(folder);
    if(req)WinHttpCloseHandle(req);
    if(site)WinHttpCloseHandle(site);
    if(session)WinHttpCloseHandle(session);
    free(data);return result;
}
