#ifndef ALLYPAD_VIDEO_BASE_H
#define ALLYPAD_VIDEO_BASE_H
#include "puff.h"
typedef struct {
    bool host;
    DWORD ip;
    VideoWire request;
    int quality,w,h,hz,color,hostColor;bool sdr;
    wchar_t bond[32],folder[MAX_PATH],exe[MAX_PATH],cwd[MAX_PATH];
    VideoPlan target;
} VideoJob;
static HANDLE videoTask;
static VideoJob transfer;
static volatile LONG videoLocalError;
static int preset=1,selectedScreen;
static bool hidePanel,mirrorSound,matchPanel=true,viewerStats,originalOnce;
static int hdrChoice,hostChoice;static int sessionSource;static bool panelHDR,panelHdrCapable,panelHdrKnown;
static uint32_t previousRequest;
static bool videoAllowed,videoQuick;
static LONG videoPhase(void){
    EnterCriticalSection(&guard);LONG phase=videoOut.phase;LeaveCriticalSection(&guard);
    return phase;
}
static VideoWire videoSnapshot(bool here){
    EnterCriticalSection(&guard);VideoWire v=here?videoOut:shown.video;LeaveCriticalSection(&guard);
    return v;
}
static void videoReport(unsigned phase,unsigned percent,int error){
    EnterCriticalSection(&guard);
    videoOut.phase=(uint8_t)phase;videoOut.progress=(uint8_t)min(percent,100u);
    videoOut.error=(uint8_t)error;
    LeaveCriticalSection(&guard);
}
static bool abortVideo(void){
    return videoStop || cancel || WaitForSingleObject(quit,0)!=WAIT_TIMEOUT;
}
static bool validDir(const wchar_t *path){
    DWORD f=GetFileAttributesW(path);
    return f!=INVALID_FILE_ATTRIBUTES && (f&FILE_ATTRIBUTE_DIRECTORY) && !(f&FILE_ATTRIBUTE_REPARSE_POINT);
}
static bool folderMake(const wchar_t *path){
    if(!CreateDirectoryW(path,NULL) && GetLastError()!=ERROR_ALREADY_EXISTS)return false;
    return validDir(path);
}
static bool appendPart(wchar_t *out,const wchar_t *parent,const wchar_t *child){
    if(wcslen(parent)+wcslen(child)+2>MAX_PATH)return false;
    swprintf(out,MAX_PATH,L"%ls\\%ls",parent,child);return true;
}
static bool ownFile(const wchar_t *path){
    DWORD f=GetFileAttributesW(path);
    return f!=INVALID_FILE_ATTRIBUTES && !(f&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT));
}
static bool writeOwned(const wchar_t *path,const void *bytes,DWORD length){
    unsigned rnd[2];wchar_t file[MAX_PATH];
    if(wcslen(path)>MAX_PATH-24 || BCryptGenRandom(NULL,(BYTE*)rnd,sizeof(rnd),BCRYPT_USE_SYSTEM_PREFERRED_RNG))return false;
    swprintf(file,MAX_PATH,L"%ls.%08x%08x.tmp",path,rnd[0],rnd[1]);
    HANDLE h=CreateFileW(file,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    if(h==INVALID_HANDLE_VALUE)return false;
    DWORD n=0;
    bool ok=WriteFile(h,bytes,length,&n,NULL) && n==length;CloseHandle(h);
    if(ok && MoveFileExW(file,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return true;
    DeleteFileW(file);return false;
}
static bool hashGood(BYTE *bytes,DWORD size,const BYTE *digest){
    BYTE sum[32];
    return BCryptHash(BCRYPT_SHA256_ALG_HANDLE,NULL,0,bytes,size,sum,32)==0 && !memcmp(sum,digest,32);
}
static bool hashFile(const wchar_t *path,DWORD length,const BYTE *digest){
    if(!ownFile(path))return false;
    HANDLE h=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(h==INVALID_HANDLE_VALUE)return false;
    HANDLE map=NULL;BYTE *v=NULL;bool ok=false;
    LARGE_INTEGER n;
    if(GetFileSizeEx(h,&n) && n.QuadPart==length){
        if(!length)ok=true;
        else{
            map=CreateFileMappingW(h,NULL,PAGE_READONLY,0,0,NULL);
            if(map)v=MapViewOfFile(map,FILE_MAP_READ,0,0,0);
            if(v)ok=hashGood(v,length,digest);
        }
    }
    if(v)UnmapViewOfFile(v);
    if(map)CloseHandle(map);
    CloseHandle(h);return ok;
}
typedef struct { const wchar_t *file; BYTE digest[32]; DWORD offset,packed,length,method; } Piece;
#include "archives.h"
static const wchar_t *const remoteZip[]={
    L"/moonlight-stream/moonlight-qt/releases/download/v6.2.0/MoonlightPortable-x64-6.2.0.zip",
    L"/SunshineStream/Sunshine/releases/download/v2026.914.233613/Sunshine-Windows-AMD64-lite.zip"
};
static int downloadVideo(bool host,BYTE *archive,DWORD size){
    DWORD total=0,code=0,n=sizeof(code),read=0;
    int result=RE_DOWNLOAD;
    HINTERNET session=WinHttpOpen(L"AllyPad/1.10",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,NULL,NULL,0),site=NULL,req=NULL;
    if(!session)goto done;
    WinHttpSetTimeouts(session,6000,8000,10000,16000);
    site=WinHttpConnect(session,L"github.com",INTERNET_DEFAULT_HTTPS_PORT,0);
    if(!site)goto done;
    req=WinHttpOpenRequest(site,L"GET",remoteZip[host?1:0],NULL,NULL,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE);
    if(!req)goto done;
    DWORD policy=WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
    WinHttpSetOption(req,WINHTTP_OPTION_REDIRECT_POLICY,&policy,sizeof(policy));
    if(!WinHttpSendRequest(req,NULL,0,NULL,0,0,0) || !WinHttpReceiveResponse(req,NULL))goto done;
    if(!WinHttpQueryHeaders(req,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,NULL,&code,&n,NULL)||code!=200)goto done;
    unsigned last=101;
    while(total<size){
        if(abortVideo() || !WinHttpReadData(req,archive+total,min(131072u,size-total),&read) || !read)goto done;
        total+=read;
        unsigned pct=(unsigned)((uint64_t)total*100/size);
        if(pct!=last){last=pct;videoReport(VR_FILES,pct,0);}
    }
    videoReport(VR_VERIFY,100,0);
    result=hashGood(archive,size,host?sunDigest:moonDigest)?RE_OK:RE_UNTRUSTED;
done:
    if(req)WinHttpCloseHandle(req);
    if(site)WinHttpCloseHandle(site);
    if(session)WinHttpCloseHandle(session);
    return result;
}
// Only compiled-in paths, sizes and offsets are used. ZIP names, scripts
// and launch commands are never taken from downloaded metadata.
static int videoFiles(VideoJob *j){
    wchar_t base[MAX_PATH],parent[MAX_PATH],path[MAX_PATH];
    DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",base,MAX_PATH);
    if(!n || n>=MAX_PATH-144 || !appendPart(parent,base,L"AllyPad") || !folderMake(parent) ||
       !appendPart(j->folder,parent,j->host?L"Sun-2026.914":L"Moon-6.2") || !folderMake(j->folder))return RE_WRITE;
    const Piece *files=j->host?sunFiles:moonFiles;
    int count=j->host?COUNT(sunFiles):COUNT(moonFiles);
    DWORD size=j->host?sunLength:moonLength;
    BYTE *data=NULL;int result=0;
    videoReport(VR_VERIFY,0,0);
    for(int i=0;i<count && !result;i++){
        if(abortVideo()){result=RE_STOP;break;}
        const Piece *p=&files[i];
        if(!appendPart(path,j->folder,p->file)){result=RE_WRITE;break;}
        for(wchar_t *q=path+wcslen(j->folder)+1;*q;q++)if(*q==L'\\'){
            *q=0;
            if(!folderMake(path)){result=RE_WRITE;break;}
            *q=L'\\';
        }
        if(result)break;
        if(hashFile(path,p->length,p->digest))continue;
        if(!data){
            data=malloc(size);
            if(!data){result=RE_WRITE;break;}
            videoReport(VR_FILES,0,0);
            result=downloadVideo(j->host,data,size);
            if(result)break;
        }
        if(p->offset>size || p->packed>size-p->offset){result=RE_UNTRUSTED;break;}
        videoReport(VR_INSTALL,(unsigned)(100*i/count),0);
        unsigned long bytes=p->length,in=p->packed;
        BYTE *buf=p->method?malloc(bytes+1):data+p->offset;
        if(!buf){result=RE_WRITE;break;}
        if((p->method && (puff(buf,&bytes,data+p->offset,&in) || bytes!=p->length || in!=p->packed)) ||
           (!p->method && p->length!=p->packed) || !hashGood(buf,bytes,p->digest))result=RE_UNTRUSTED;
        else if(!writeOwned(path,buf,bytes) || !hashFile(path,bytes,p->digest))result=RE_WRITE;
        if(p->method)free(buf);
    }
    free(data);
    if(result)return result;
    if(j->host){
        if(!appendPart(j->cwd,j->folder,L"Sunshine") || !appendPart(j->exe,j->cwd,L"sunshine.exe"))return RE_WRITE;
    }else{
        if(!appendPart(j->exe,j->folder,L"Moonlight.exe") || !appendPart(j->cwd,j->folder,j->bond) || !folderMake(j->cwd))return RE_WRITE;
        if(!appendPart(path,j->cwd,L"portable.dat") || (!ownFile(path) && !writeOwned(path,"",0)))return RE_WRITE;
    }
    return 0;
}
#endif
