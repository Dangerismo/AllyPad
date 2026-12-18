// Device discovery. Only requests to local IPv4 subnets or the last saved address.
// Bound devices respond exclusively to authenticated discovery requests.
#define FIND_REQUEST 0x46504132u
#define FIND_REPLY 0x52504132u
#pragma pack(push,1)
typedef struct {
    uint32_t type;
    uint8_t nonce[16];
    uint16_t name[32];
    uint8_t mac[32];
} Beacon;
#pragma pack(pop)
typedef struct { DWORD ip; wchar_t name[32]; uint64_t seen; } Candidate;
static Candidate candidates[5];
static int nCandidates;
static HANDLE searchTask;
static volatile LONG stopSearch;
static bool signedBeacon(Beacon *p,bool verify) {
    if(!paired())return true;
    uint8_t tag[32]={0};
    if(BCryptHash(BCRYPT_HMAC_SHA256_ALG_HANDLE,pair.secret,32,(BYTE*)p,offsetof(Beacon,mac),tag,32))return false;
    if(!verify){memcpy(p->mac,tag,32);return true;}
    unsigned d=0; for(int i=0;i<32;i++)d|=tag[i]^p->mac[i];
    return d==0;
}
static void answerSearch(SOCKET s,const SOCKADDR_IN *from,const void *query){
    Beacon b={0}; memcpy(&b,query,sizeof(b));
    if(b.type!=FIND_REQUEST || !signedBeacon(&b,true))return;
    b.type=FIND_REPLY;memcpy(b.name,machine,sizeof(b.name));
    if(signedBeacon(&b,false))sendto(s,(char*)&b,sizeof(b),0,(const SOCKADDR*)from,sizeof(*from));
}
static void queryIP(SOCKET s,DWORD ip,const Beacon *b) {
    SOCKADDR_IN target={0};
    target.sin_family=AF_INET;target.sin_port=htons(PORT);target.sin_addr.s_addr=htonl(ip);
    sendto(s,(const char*)b,sizeof(*b),0,(SOCKADDR*)&target,sizeof(target));
}
static void queryLAN(SOCKET s,Beacon *b) {
    if(paired() && local4(pair.ip))queryIP(s,pair.ip,b);
    ULONG size=65536;
    IP_ADAPTER_ADDRESSES *list=malloc(size);
    if(!list) return;
    ULONG flags=GAA_FLAG_SKIP_ANYCAST|GAA_FLAG_SKIP_MULTICAST|GAA_FLAG_SKIP_DNS_SERVER;
    ULONG err=GetAdaptersAddresses(AF_INET,flags,NULL,list,&size);
    if(err==ERROR_BUFFER_OVERFLOW){
        free(list);list=malloc(size);if(!list)return;
        err=GetAdaptersAddresses(AF_INET,flags,NULL,list,&size);
    }
    bool sent=false;
    if(!err) for(IP_ADAPTER_ADDRESSES *a=list;a;a=a->Next){
        if(a->OperStatus!=IfOperStatusUp || (a->IfType!=71 && a->IfType!=6))continue;
        for(IP_ADAPTER_UNICAST_ADDRESS *u=a->FirstUnicastAddress;u;u=u->Next){
            if(!u->Address.lpSockaddr || u->Address.lpSockaddr->sa_family!=AF_INET)continue;
            uint32_t ip=ntohl(((SOCKADDR_IN*)u->Address.lpSockaddr)->sin_addr.s_addr);
            int prefix=u->OnLinkPrefixLength;
            if(!local4(ip) || prefix<8 || prefix>30)continue;
            uint32_t broadcast=ip | (0xffffffffu>>prefix);
            if(local4(broadcast)){queryIP(s,broadcast,b);sent=true;}
        }
    }
    if(sent) queryIP(s,0xffffffffu,b);
    free(list);
}
static DWORD WINAPI searchLAN(void *unused) {
    (void)unused;
    SOCKET s=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
    if(s==INVALID_SOCKET)return 1;
    BOOL on=TRUE;u_long nb=1;
    SOCKADDR_IN local={0};local.sin_family=AF_INET;
    if(setsockopt(s,SOL_SOCKET,SO_BROADCAST,(char*)&on,sizeof(on)) || bind(s,(SOCKADDR*)&local,sizeof(local))
         || ioctlsocket(s,FIONBIO,&nb)){closesocket(s);return 1;}
    Beacon b={.type=FIND_REQUEST};
    if(BCryptGenRandom(NULL,b.nonce,sizeof(b.nonce),BCRYPT_USE_SYSTEM_PREFERRED_RNG) || !signedBeacon(&b,false)){
        closesocket(s);return 2;
    }
    uint64_t next=0;
    while(!stopSearch && WaitForSingleObject(quit,35)==WAIT_TIMEOUT){
        uint64_t now=clockUs();
        if(now>=next){queryLAN(s,&b);next=now+800000;}
        for(int i=0;i<16;i++){
            Beacon res={0};SOCKADDR_IN source={0};int len=sizeof(source);
            int n=recvfrom(s,(char*)&res,sizeof(res),0,(SOCKADDR*)&source,&len);
            if(n<0)break;
            uint32_t ip=ntohl(source.sin_addr.s_addr);
            if(n!=sizeof(res) || !local4(ip) || source.sin_port!=htons(PORT) || res.type!=FIND_REPLY ||
               memcmp(res.nonce,b.nonce,16) || !signedBeacon(&res,true))continue;
            for(int j=0;j<31;j++) if(res.name[j] && (res.name[j]<32 || res.name[j]>0xff)) res.name[j]='_';
            EnterCriticalSection(&guard);
            int at=0;while(at<nCandidates && candidates[at].ip!=ip)at++;
            if(at<COUNT(candidates)){
                if(at==nCandidates)nCandidates++;
                candidates[at].ip=ip;candidates[at].seen=now;
                memcpy(candidates[at].name,res.name,sizeof(res.name));candidates[at].name[31]=0;
            }
            LeaveCriticalSection(&guard);
        }
        EnterCriticalSection(&guard);
        for(int i=0;i<nCandidates;){
            if(now-candidates[i].seen>3600000ULL) candidates[i]=candidates[--nCandidates];
            else i++;
        }
        LeaveCriticalSection(&guard);
    }
    closesocket(s);return 0;
}
static void stopScan(void) {
    if(searchTask){
        InterlockedExchange(&stopSearch,1);WaitForSingleObject(searchTask,INFINITE);
        CloseHandle(searchTask);searchTask=NULL;
    }
    nCandidates=0;
}
static void scan(void) {
    if(!HOST && !searchTask){
        InterlockedExchange(&stopSearch,0);
        searchTask=CreateThread(NULL,0,searchLAN,NULL,0,NULL);
    }
}
// Register a private, process-lifetime RFCOMM service, resolved by UUID.
static GUID serviceID={0xb4f724c4,0x7584,0x4843,{0x80,0x2d,0xc0,0x25,0xf2,0xce,0xa9,0x73}};
static SOCKET btServer=INVALID_SOCKET;
static SOCKADDR_BTH advertised;
static CSADDR_INFO addressInfo;
static WSAQUERYSETW record;
static void removeRadio(void){
    if(btServer!=INVALID_SOCKET){
        WSASetServiceW(&record,RNRSERVICE_DELETE,0);closesocket(btServer);btServer=INVALID_SOCKET;
    }
}
static void publishRadio(void){
    if(!HOST || !paired() || !radio || !pair.radio || btServer!=INVALID_SOCKET)return;
    SOCKET s=socket(AF_BTH,SOCK_STREAM,BTHPROTO_RFCOMM);if(s==INVALID_SOCKET)return;
    ULONG on=TRUE;u_long nb=1;
    int len=sizeof(advertised);memset(&advertised,0,sizeof(advertised));
    advertised.addressFamily=AF_BTH;advertised.port=BT_PORT_ANY;
    if(setsockopt(s,SOL_RFCOMM,SO_BTH_AUTHENTICATE,(const char*)&on,sizeof(on)) ||
       bind(s,(SOCKADDR*)&advertised,len) || getsockname(s,(SOCKADDR*)&advertised,&len) ||
       listen(s,1) || ioctlsocket(s,FIONBIO,&nb)) {closesocket(s);return;}
    addressInfo=(CSADDR_INFO){0};
    addressInfo.LocalAddr.lpSockaddr=(SOCKADDR*)&advertised;
    addressInfo.LocalAddr.iSockaddrLength=sizeof(advertised);
    addressInfo.iSocketType=SOCK_STREAM;
    addressInfo.iProtocol=BTHPROTO_RFCOMM;
    record=(WSAQUERYSETW){0};record.dwSize=sizeof(record);record.dwNameSpace=NS_BTH;
    record.lpszServiceInstanceName=L"AllyPad";record.lpServiceClassId=&serviceID;
    record.dwNumberOfCsAddrs=1;record.lpcsaBuffer=&addressInfo;
    if(WSASetServiceW(&record,RNRSERVICE_REGISTER,0)){closesocket(s);return;}
    btServer=s;
}
static SOCKET acceptPaired(void){
    if(btServer==INVALID_SOCKET)return INVALID_SOCKET;
    SOCKADDR_BTH addr={0}; int n=sizeof(addr);
    SOCKET s=accept(btServer,(SOCKADDR*)&addr,&n);
    if(s==INVALID_SOCKET)return s;
    u_long nb=1;
    if(!paired() || !pair.radio || addr.btAddr!=pair.radio || ioctlsocket(s,FIONBIO,&nb)){
        closesocket(s);return INVALID_SOCKET;
    }
    return s;
}
