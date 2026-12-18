#include "shortcut.h"
#include <tlhelp32.h>
static HANDLE steamTask;
static struct {
    wchar_t file[MAX_PATH],client[MAX_PATH],copy[MAX_PATH],folder[MAX_PATH];
    char exe[1024],dir[1024];
    bool reopen;
} steam;
static const wchar_t *steamTitle=L"AllyPad  ·  Steam";
static const TextId steamMsg[]={
    AP_SteamAdded,
    AP_SteamExists,
    AP_SteamMissing,
    AP_SteamProfileMissing,
    AP_SteamBusyError,
    AP_SteamFormat,
    AP_SteamWrite,
    AP_SteamCopy,
    AP_SteamDuplicate,
    AP_SteamRestartFailed
};
static void steamReport(unsigned result){
    MessageBoxW(win,tr(steamMsg[result<COUNT(steamMsg)?result:6]),steamTitle,MB_OK|(result<2?MB_ICONINFORMATION:MB_ICONWARNING));
}
static DWORD steamNumber(const wchar_t *path,const wchar_t *name){
    DWORD n=4,id=0;
    return RegGetValueW(HKEY_CURRENT_USER,path,name,RRF_RT_REG_DWORD,NULL,&id,&n)==ERROR_SUCCESS?id:0;
}
static bool steamRunning(void){
    HANDLE snap=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
    if(snap==INVALID_HANDLE_VALUE)return true;
    PROCESSENTRY32W e={.dwSize=sizeof(e)};
    bool found=false;
    if(!Process32FirstW(snap,&e))found=true;
    else do{if(!_wcsicmp(e.szExeFile,L"steam.exe")){found=true;break;}}while(Process32NextW(snap,&e));
    CloseHandle(snap);return found;
}
static bool steamLaunch(bool close){
    wchar_t cmd[340];
    swprintf(cmd,COUNT(cmd),L"\"%ls\"%ls",steam.client,close?L" -shutdown":L"");
    STARTUPINFOW si={.cb=sizeof(si)};PROCESS_INFORMATION pi={0};
    if(!CreateProcessW(steam.client,cmd,NULL,NULL,FALSE,0,NULL,NULL,&si,&pi))return false;
    CloseHandle(pi.hThread);CloseHandle(pi.hProcess);return true;
}
static bool quotePath(const wchar_t *path,char *dest){
    wchar_t q[MAX_PATH+4];swprintf(q,COUNT(q),L"\"%ls\"",path);
    return WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,q,-1,dest,1024,NULL,NULL)>0;
}
static unsigned resolveSteam(void){
    memset(&steam,0,sizeof(steam));
    wchar_t root[MAX_PATH]={0},mask[MAX_PATH];
    DWORD size=sizeof(root);
    if(RegGetValueW(HKEY_CURRENT_USER,L"Software\\Valve\\Steam",L"SteamPath",RRF_RT_REG_SZ,NULL,root,&size)!=ERROR_SUCCESS){
        size=sizeof(root);
        if(RegGetValueW(HKEY_LOCAL_MACHINE,L"SOFTWARE\\Valve\\Steam",L"InstallPath",RRF_RT_REG_SZ|RRF_SUBKEY_WOW6432KEY,NULL,root,&size)!=ERROR_SUCCESS)return 2;
    }
    for(wchar_t *p=root;*p;p++)if(*p==L'/')*p=L'\\';
    if(wcslen(root)<3 || root[1]!=L':' || wcslen(root)>MAX_PATH-105)return 2;
    swprintf(steam.client,MAX_PATH,L"%ls\\steam.exe",root);
    if(GetFileAttributesW(steam.client)==INVALID_FILE_ATTRIBUTES)return 2;
    DWORD current=steamNumber(L"Software\\Valve\\Steam\\ActiveProcess",L"ActiveUser");
    swprintf(mask,MAX_PATH,L"%ls\\userdata\\*",root);
    WIN32_FIND_DATAW f;
    HANDLE h=FindFirstFileW(mask,&f);
    if(h==INVALID_HANDLE_VALUE)return 3;
    DWORD ids[64];int n=0;
    do{
        if(!(f.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) || f.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)continue;
        if(!f.cFileName[0] || wcsspn(f.cFileName,L"0123456789")!=wcslen(f.cFileName))continue;
        DWORD id=wcstoul(f.cFileName,NULL,10);
        if(!id || id==0xffffffffu)continue;
        swprintf(mask,MAX_PATH,L"%ls\\userdata\\%lu\\config",root,id);
        DWORD at=GetFileAttributesW(mask);
        if(at==INVALID_FILE_ATTRIBUTES || !(at&FILE_ATTRIBUTE_DIRECTORY) || at&FILE_ATTRIBUTE_REPARSE_POINT)continue;
        if(n<COUNT(ids))ids[n++]=id;
    }while(FindNextFileW(h,&f));
    FindClose(h);
    if(!n)return 3;
    DWORD id=0;
    for(int i=0;i<n;i++)if(ids[i]==current)id=current;
    if(current && !id)return 3;
    if(!id && n==1)id=ids[0];
    if(!id){
        for(int i=0;i<n;i++){
            wchar_t q[220];
            swprintf(q,COUNT(q),tr(AP_SteamAccount),ids[i]);
            int r=MessageBoxW(win,q,steamTitle,MB_YESNOCANCEL|MB_ICONQUESTION);
            if(r==IDYES){id=ids[i];break;}
            if(r!=IDNO)return 99;
        }
        if(!id)return 99;
    }
    swprintf(steam.file,MAX_PATH,L"%ls\\userdata\\%lu\\config\\shortcuts.vdf",root,id);
    size=GetEnvironmentVariableW(L"LOCALAPPDATA",steam.folder,MAX_PATH);
    if(!size || size>MAX_PATH-65)return 7;
    wcscat(steam.folder,L"\\AllyPad");
    swprintf(steam.copy,MAX_PATH,L"%ls\\AllyPad-Steam.exe",steam.folder);
    if(!quotePath(steam.copy,steam.exe)||!quotePath(steam.folder,steam.dir))return 7;
    return 0;
}
static BYTE *readLocalFile(const wchar_t *path,DWORD *len){
    HANDLE h=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(h==INVALID_HANDLE_VALUE)return NULL;
    LARGE_INTEGER size;
    BYTE *data=NULL;DWORD got=0;
    if(GetFileSizeEx(h,&size) && size.QuadPart>=0 && size.QuadPart<16777216){
        *len=(DWORD)size.QuadPart;data=malloc(*len+1);
        if(data && (!ReadFile(h,data,*len,&got,NULL)||got!=*len)){free(data);data=NULL;}
    }
    CloseHandle(h);return data;
}
static bool equalFile(const wchar_t *file,const BYTE *data,DWORD size){
    DWORD n;BYTE *check=readLocalFile(file,&n);
    bool ok=check && n==size && !memcmp(data,check,size);
    free(check);return ok;
}
static bool steamCopy(void){
    wchar_t current[MAX_PATH];DWORD n=GetModuleFileNameW(NULL,current,MAX_PATH);
    if(!n || n>=MAX_PATH)return false;
    if(!_wcsicmp(current,steam.copy))return true;
    if(!CreateDirectoryW(steam.folder,NULL) && GetLastError()!=ERROR_ALREADY_EXISTS)return false;
    BYTE *data=readLocalFile(current,&n);
    if(!data)return false;
    bool ok=CopyFileW(current,steam.copy,TRUE) || GetLastError()==ERROR_FILE_EXISTS;
    ok=ok && equalFile(steam.copy,data,n);
    free(data);return ok;
}
static unsigned writeShortcut(void){
    if(steamRunning())return 4;
    DWORD att=GetFileAttributesW(steam.file);
    bool exists=att!=INVALID_FILE_ATTRIBUTES;
    if((!exists && GetLastError()!=ERROR_FILE_NOT_FOUND) ||
       (exists && (att&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY))))return 6;
    DWORD len=0;
    BYTE *original=exists?readLocalFile(steam.file,&len):NULL;
    if(exists && !original)return 6;
    const BYTE *src=len?original:vEmpty;
    size_t size=len?len:sizeof(vEmpty);
    VResult info;
    unsigned res=6;
    BYTE *next=NULL;
    if(!inspectVDF(src,size,steam.exe,&info)){res=5;goto finish;}
    if(info.found){res=1;goto finish;}
    if(info.sameName){res=8;goto finish;}
    next=malloc(size+4096);if(!next)goto finish;
    DWORD total=(DWORD)appendVDF(src,size,steam.exe,steam.dir,next,size+4096);
    if(!total)goto finish;
    wchar_t tmp[MAX_PATH],bak[MAX_PATH];DWORD rng[2];
    if(BCryptGenRandom(NULL,(BYTE*)rng,sizeof(rng),BCRYPT_USE_SYSTEM_PREFERRED_RNG))goto finish;
    swprintf(tmp,MAX_PATH,L"%ls.AllyPad-%08lx%08lx.tmp",steam.file,rng[0],rng[1]);
    swprintf(bak,MAX_PATH,L"%ls.AllyPad-%08lx%08lx.bak",steam.file,rng[0],rng[1]);
    HANDLE h=CreateFileW(tmp,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    if(h==INVALID_HANDLE_VALUE)goto finish;
    DWORD written=0;
    bool good=WriteFile(h,next,total,&written,NULL)&&written==total && FlushFileBuffers(h);
    CloseHandle(h);
    if(good && equalFile(tmp,next,total) && !steamRunning()){
        bool changed=exists?(equalFile(steam.file,original,len) && ReplaceFileW(steam.file,tmp,bak,0,NULL,NULL)):
            MoveFileExW(tmp,steam.file,MOVEFILE_WRITE_THROUGH);
        if(changed && equalFile(steam.file,next,total))res=0;
        else if(changed && exists && !steamRunning() && equalFile(bak,original,len))
            ReplaceFileW(steam.file,bak,NULL,0,NULL,NULL);
    }
    DeleteFileW(tmp);
finish:
    free(next);free(original);return res;
}
static DWORD WINAPI steamWorker(void *unused){
    (void)unused;
    if(!steamCopy())return 7;
    if(steam.reopen){
        if(!steamLaunch(true))return 4;
        for(int i=0;i<120 && steamRunning();i++)Sleep(200);
        if(steamRunning())return 4;
        Sleep(500);
    }
    unsigned r=writeShortcut();
    if(steam.reopen && !steamRunning() && !steamLaunch(false) && !r)r=9;
    return r;
}
// Only refresh an explicitly recognized AllyPad build when requested locally.
static bool oldSteamCopy(const BYTE *data,DWORD size){
    static const struct { DWORD size; BYTE hash[32]; } knownBuilds[]={
        {1743872,{0x06,0x28,0xa2,0x04,0x50,0xab,0x7d,0x44,0x4d,0xbf,0x07,0x72,0x39,0xc8,0x39,0xc5,0xe3,0x7b,0x97,0xbf,0xd6,0x01,0x42,0xa0,0xd3,0xdc,0x16,0x5e,0xfc,0x21,0xab,0xf2}},
        {1738240,{0xbc,0x58,0x8a,0x39,0xa7,0xd5,0x31,0xbd,0xf7,0xca,0x40,0xe5,0x1e,0xfd,0xad,0xf3,0x3c,0xd2,0xad,0x82,0x45,0x94,0x2c,0x14,0x8e,0xd3,0xec,0xa5,0x36,0x8a,0x55,0x2f}},
        {1734144,{0xbf,0x11,0x9f,0x4c,0x09,0x0e,0x24,0x6e,0xb3,0x56,0x7a,0x3d,0x5e,0x6c,0xc3,0xae,0x66,0x79,0x22,0x36,0xa1,0x13,0xfc,0x43,0xbd,0xc7,0xb4,0x34,0x4f,0x0a,0x67,0x9b}},
        {1717760,{0xf8,0x8a,0x85,0x8f,0xad,0xa0,0x9b,0x05,0x3e,0xc0,0x35,0x07,0x3f,0xd9,0xb9,0xeb,0x41,0xed,0xd6,0x1f,0xfb,0xef,0x3d,0x40,0x7c,0xe4,0x1d,0xaf,0xcc,0x71,0x21,0x03}},
        {1678336,{0xe5,0x6d,0x8d,0x75,0x94,0x5b,0x2e,0x58,0x99,0x43,0xf6,0x8c,0xec,0x5e,0x61,0x57,0x60,0x68,0x9d,0xfc,0xb3,0xac,0x2b,0x82,0x56,0xa1,0xc2,0x4d,0x8b,0x5f,0xba,0x3c}},
        {1556480,{0x4d,0x65,0x5d,0xc3,0xbe,0x33,0x48,0x36,0x0a,0x58,0xc4,0x14,0xb6,0x60,0x7b,0xfb,0xfb,0x83,0xdc,0xb8,0xd6,0xfe,0x79,0xa1,0x97,0x28,0xf5,0x13,0x1d,0x95,0xac,0x2f}},
        {1539584,{0xb1,0xae,0x60,0x3d,0x0f,0xb1,0x84,0x6e,0xe9,0x7a,0x35,0x4a,0xc4,0x2c,0xb7,0xd7,0x99,0x0e,0xe3,0xd1,0xaa,0x04,0xfb,0x99,0x8f,0x4d,0x91,0x17,0x44,0x18,0x35,0xb0}},
        {1505792,{0x69,0xb9,0x08,0x01,0xc6,0xef,0xc6,0xd0,0xea,0xa1,0x42,0x7c,0xb1,0x10,0x3b,0x87,0x3a,0xd4,0xd3,0xab,0x8b,0x26,0x79,0x33,0xd2,0x44,0x13,0x48,0x12,0xe9,0x87,0x63}},
        {1536512,{0x01,0xb1,0x94,0x9f,0x61,0xf7,0xd8,0x09,0x5f,0x11,0x64,0x32,0x86,0x8f,0xd6,0xf0,0x15,0x61,0xe3,0x26,0x10,0x15,0x3f,0xee,0x43,0xc9,0x33,0xd4,0x58,0x18,0x06,0x6f}},
    };
    BYTE digest[32];
    if(BCryptHash(BCRYPT_SHA256_ALG_HANDLE,NULL,0,(BYTE*)data,size,digest,32))return false;
    for(int i=0;i<COUNT(knownBuilds);i++)
        if(size==knownBuilds[i].size && !memcmp(knownBuilds[i].hash,digest,32))return true;
    return false;
}
static void existingShortcut(void){
    wchar_t current[MAX_PATH],pending[MAX_PATH],backup[MAX_PATH];
    DWORD len=GetModuleFileNameW(NULL,current,MAX_PATH),oldSize=0,size=0,rnd[2];
    DWORD attr=GetFileAttributesW(steam.copy);
    if(!len || len>=MAX_PATH || attr==INVALID_FILE_ATTRIBUTES ||
       (attr&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY))){steamReport(7);return;}
    BYTE *data=readLocalFile(current,&size),*old=readLocalFile(steam.copy,&oldSize);
    if(!data || !old){steamReport(7);goto done;}
    if(oldSize==size && !memcmp(data,old,size)){steamReport(1);goto done;}
    if(!oldSteamCopy(old,oldSize)){steamReport(7);goto done;}
    if(MessageBoxW(win,tr(AP_SteamUpdate),steamTitle,MB_YESNO|MB_ICONQUESTION)!=IDYES)goto done;
    if(BCryptGenRandom(NULL,(BYTE*)rnd,sizeof(rnd),BCRYPT_USE_SYSTEM_PREFERRED_RNG)){steamReport(7);goto done;}
    swprintf(pending,MAX_PATH,L"%ls\\new-%08lx%08lx.tmp",steam.folder,rnd[0],rnd[1]);
    swprintf(backup,MAX_PATH,L"%ls\\prev-%08lx%08lx.bak",steam.folder,rnd[0],rnd[1]);
    bool ok=false;
    if(CopyFileW(current,pending,TRUE)){
        if(equalFile(pending,data,size) && equalFile(steam.copy,old,oldSize) &&
           ReplaceFileW(steam.copy,pending,backup,0,NULL,NULL)){
            ok=equalFile(steam.copy,data,size);
            if(!ok && equalFile(backup,old,oldSize))ReplaceFileW(steam.copy,backup,NULL,0,NULL,NULL);
        }
        DeleteFileW(pending);
    }
    MessageBoxW(win,tr(ok?AP_SteamUpdated:AP_SteamLocked),steamTitle,MB_OK|(ok?MB_ICONINFORMATION:MB_ICONWARNING));
done:
    free(old);free(data);
}
static void addSteam(void){
    if(steamTask || role!=HANDHELD)return;
    unsigned result=resolveSteam();
    if(result==99)return;
    if(result){steamReport(result);return;}
    DWORD size=0;BYTE *old=readLocalFile(steam.file,&size);VResult check;
    if(old && size && inspectVDF(old,size,steam.exe,&check) && check.found && GetFileAttributesW(steam.copy)!=INVALID_FILE_ATTRIBUTES){
        free(old);existingShortcut();return;
    }
    free(old);
    steam.reopen=steamRunning();
    if(steam.reopen){
        if(steamNumber(L"Software\\Valve\\Steam",L"RunningAppID")){steamReport(4);return;}
        if(MessageBoxW(win,tr(AP_SteamConfirm),steamTitle,MB_OKCANCEL|MB_ICONINFORMATION)!=IDOK)return;
    }
    steamTask=CreateThread(NULL,0,steamWorker,NULL,0,NULL);
    if(!steamTask)steamReport(6);
}
static void checkSteam(void){
    if(!steamTask || WaitForSingleObject(steamTask,0)!=WAIT_OBJECT_0)return;
    DWORD result=6;GetExitCodeThread(steamTask,&result);
    CloseHandle(steamTask);steamTask=NULL;steamReport(result);
}
