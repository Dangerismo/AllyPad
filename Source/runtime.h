// The ViGEm user-mode library is part of the application resource, independent
// of the system driver. Only the gaming role may unpack and load it.
static const BYTE runtimeHash[32]={
    0x2b,0xf0,0xcb,0x1d,0x80,0x90,0x39,0x57,0x3c,0x92,0x27,0x37,0xd2,0x98,0xa1,0x65,
    0x3d,0x4d,0xbc,0x61,0x40,0x80,0x60,0xff,0x45,0xa9,0xbc,0xfd,0xe8,0x2e,0x97,0xd2
};
static bool validLibrary(BYTE *data,DWORD size){
    BYTE hash[32];
    return size==130048 && !BCryptHash(BCRYPT_SHA256_ALG_HANDLE,NULL,0,data,size,hash,32) && !memcmp(hash,runtimeHash,32);
}
static HMODULE localLibrary(void) {
    wchar_t file[1024]={0};
    DWORD len=GetEnvironmentVariableW(L"LOCALAPPDATA",file,COUNT(file));
    if(!len || len>=900)return NULL;
    wcscat(file,L"\\AllyPad");
    if(!CreateDirectoryW(file,NULL) && GetLastError()!=ERROR_ALREADY_EXISTS)return NULL;
    wcscat(file,L"\\ViGEmClient-2bf0cb1d.dll");
    HRSRC res=FindResourceW(NULL,MAKEINTRESOURCEW(102),RT_RCDATA);
    if(!res)return NULL;
    DWORD size=SizeofResource(NULL,res);HGLOBAL handle=LoadResource(NULL,res);
    BYTE *data=handle?(BYTE*)LockResource(handle):NULL;
    if(!data || !validLibrary(data,size))return NULL;
    HANDLE out=CreateFileW(file,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    if(out!=INVALID_HANDLE_VALUE){
        DWORD n=0;bool ok=WriteFile(out,data,size,&n,NULL) && n==size;
        CloseHandle(out);if(!ok){DeleteFileW(file);return NULL;}
    }
    HANDLE in=CreateFileW(file,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(in==INVALID_HANDLE_VALUE)return NULL;
    BYTE *buf=malloc(size);DWORD n=0;HMODULE h=NULL;
    if(buf && GetFileSize(in,NULL)==size && ReadFile(in,buf,size,&n,NULL) && n==size && validLibrary(buf,n))
        h=LoadLibraryExW(file,NULL,LOAD_LIBRARY_SEARCH_SYSTEM32|LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR);
    free(buf);CloseHandle(in);return h;
}
static void licenses(void){
    HRSRC res=FindResourceW(NULL,MAKEINTRESOURCEW(103),RT_RCDATA);
    if(!res)return;
    const char *text=LockResource(LoadResource(NULL,res));
    DWORD n=SizeofResource(NULL,res);
    if(!text || n>32000)return;
    wchar_t *body=calloc(n+1,sizeof(wchar_t));
    if(body){
        MultiByteToWideChar(CP_UTF8,0,text,n,body,n);
        MessageBoxW(win,body,tr(AP_LicensesTitle),MB_OK);
        free(body);
    }
}
