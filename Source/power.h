#include <powrprof.h>
static WakeList adapters;
static volatile LONG suspendRequest,suspendError;
static uint64_t sendSleepUntil;
static IP_ADAPTER_ADDRESSES *privateAdapters(void){
    ULONG n=65536;IP_ADAPTER_ADDRESSES *list=malloc(n);
    if(!list)return NULL;
    ULONG flags=GAA_FLAG_SKIP_ANYCAST|GAA_FLAG_SKIP_MULTICAST|GAA_FLAG_SKIP_DNS_SERVER;
    ULONG err=GetAdaptersAddresses(AF_INET,flags,NULL,list,&n);
    if(err==ERROR_BUFFER_OVERFLOW){
        free(list);list=malloc(n);if(!list)return NULL;
        err=GetAdaptersAddresses(AF_INET,flags,NULL,list,&n);
    }
    if(err){free(list);return NULL;}
    return list;
}
static void refreshWake(void){
    IP_ADAPTER_ADDRESSES *list=privateAdapters();
    if(!list)return;
    WakeList next={0};int n=0;
    for(int pass=0;pass<2;pass++)for(IP_ADAPTER_ADDRESSES *a=list;a && n<3;a=a->Next){
        if(a->IfType!=(pass?71u:6u) || a->OperStatus!=IfOperStatusUp || a->PhysicalAddressLength!=6 ||
           !validMac(a->PhysicalAddress))continue;
        if(a->FriendlyName && (wcsstr(a->FriendlyName,L"vEthernet") || wcsstr(a->FriendlyName,L"VMware") ||
           wcsstr(a->FriendlyName,L"VirtualBox")))continue;
        for(IP_ADAPTER_UNICAST_ADDRESS *u=a->FirstUnicastAddress;u;u=u->Next){
            if(!u->Address.lpSockaddr || u->Address.lpSockaddr->sa_family!=AF_INET)continue;
            if(local4(ntohl(((SOCKADDR_IN*)u->Address.lpSockaddr)->sin_addr.s_addr))){
                memcpy(next.mac[n++],a->PhysicalAddress,6);break;
            }
        }
    }
    free(list);
    if(n){EnterCriticalSection(&guard);adapters=next;LeaveCriticalSection(&guard);}
}
static bool wakePeer(void){
    if(HOST || !paired() || !local4(pair.ip))return false;
    IP_ADAPTER_ADDRESSES *list=privateAdapters();bool sent=false;
    for(IP_ADAPTER_ADDRESSES *a=list;a;a=a->Next){
        if(a->OperStatus!=IfOperStatusUp || (a->IfType!=71 && a->IfType!=6))continue;
        for(IP_ADAPTER_UNICAST_ADDRESS *u=a->FirstUnicastAddress;u;u=u->Next){
            if(!u->Address.lpSockaddr || u->Address.lpSockaddr->sa_family!=AF_INET)continue;
            int bits=u->OnLinkPrefixLength;
            if(bits<8 || bits>30)continue;
            uint32_t mask=0xffffffffu<<(32-bits);
            SOCKADDR_IN src=*(SOCKADDR_IN*)u->Address.lpSockaddr;src.sin_port=0;
            uint32_t here=ntohl(src.sin_addr.s_addr);
            if(!local4(here) || (here&mask)!=(pair.ip&mask))continue;
            SOCKET s=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);if(s==INVALID_SOCKET)continue;
            BOOL on=TRUE;
            if(!setsockopt(s,SOL_SOCKET,SO_BROADCAST,(char*)&on,sizeof(on)) && !bind(s,(SOCKADDR*)&src,sizeof(src))){
                SOCKADDR_IN dest={0};dest.sin_family=AF_INET;
                dest.sin_addr.s_addr=htonl(here | ~mask);
                for(int i=0;i<3;i++){
                    uint8_t magic[102];if(!makeMagic(magic,pair.wake.mac[i]))continue;
                    for(int j=0;j<3;j++){
                        dest.sin_port=htons(j==1?7:9);
                        if(sendto(s,(char*)magic,sizeof(magic),0,(SOCKADDR*)&dest,sizeof(dest))==sizeof(magic))sent=true;
                    }
                }
            }
            closesocket(s);
        }
    }
    free(list);return sent;
}
// Explicit, confirmed standby only. Windows enforces the local account's rights.
static bool suspendLocal(void){
    HANDLE token=NULL;TOKEN_PRIVILEGES wanted={0},before={0};DWORD used=0;
    if(!OpenProcessToken(GetCurrentProcess(),TOKEN_ADJUST_PRIVILEGES|TOKEN_QUERY,&token))return false;
    wanted.PrivilegeCount=1;wanted.Privileges[0].Attributes=SE_PRIVILEGE_ENABLED;
    bool ok=false;
    if(LookupPrivilegeValueW(NULL,SE_SHUTDOWN_NAME,&wanted.Privileges[0].Luid)){
        SetLastError(ERROR_SUCCESS);
        if(AdjustTokenPrivileges(token,FALSE,&wanted,sizeof(before),&before,&used) && GetLastError()==ERROR_SUCCESS) {
            ok=!!SetSuspendState(FALSE,FALSE,FALSE);
            if(before.PrivilegeCount)AdjustTokenPrivileges(token,FALSE,&before,0,NULL,NULL);
        }
    }
    CloseHandle(token);return ok;
}
