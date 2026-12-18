// Ephemeral CNG keys. An approved pair stores only the independent pairing secret
// and its reconnect settings in a current-user DPAPI record.
#include <bcrypt.h>
typedef struct {
    BCRYPT_ALG_HANDLE ec,aes;
    BCRYPT_KEY_HANDLE my,key;
    Frame hello;
    uint32_t code;
    uint8_t bond[32];
    uint64_t tx,rx;
} Session;
static void dispose(Session *s) {
    if(s->key) BCryptDestroyKey(s->key);
    if(s->my) BCryptDestroyKey(s->my);
    if(s->aes) BCryptCloseAlgorithmProvider(s->aes,0);
    if(s->ec) BCryptCloseAlgorithmProvider(s->ec,0);
    SecureZeroMemory(s,sizeof(*s));
}
static bool begin(Session *s) {
    ULONG n=0; s->hello.id=HELLO;
    return !BCryptOpenAlgorithmProvider(&s->ec,BCRYPT_ECDH_P256_ALGORITHM,NULL,0)
        && !BCryptOpenAlgorithmProvider(&s->aes,BCRYPT_AES_ALGORITHM,NULL,0)
        && !BCryptSetProperty(s->aes,BCRYPT_CHAINING_MODE,(PUCHAR)BCRYPT_CHAIN_MODE_GCM,sizeof(BCRYPT_CHAIN_MODE_GCM),0)
        && !BCryptGenerateKeyPair(s->ec,&s->my,256,0)
        && !BCryptFinalizeKeyPair(s->my,0)
        && !BCryptExportKey(s->my,NULL,BCRYPT_ECCPUBLIC_BLOB,s->hello.bytes,72,&n,0)
        && n==72;
}
static bool agreeWith(Session *s,Frame *in,bool host,const uint8_t *psk) {
    if(s->key || in->id!=HELLO || in->seq || !memcmp(in->bytes,s->hello.bytes,72)) return false;
    BCRYPT_KEY_HANDLE remote=NULL;
    BCRYPT_SECRET_HANDLE secret=NULL;
    uint8_t ctx[177]={0}, k[32]={0};
    if(psk) memcpy(ctx+145,psk,32);
    memcpy(ctx,host?s->hello.bytes:in->bytes,72);
    memcpy(ctx+72,host?in->bytes:s->hello.bytes,72);
    BCryptBuffer params[2]={
        {sizeof(BCRYPT_SHA256_ALGORITHM),KDF_HASH_ALGORITHM,(PUCHAR)BCRYPT_SHA256_ALGORITHM},
        {sizeof(ctx),KDF_SECRET_APPEND,ctx}
    };
    BCryptBufferDesc desc={BCRYPTBUFFER_VERSION,2,params};
    ULONG n=0; bool ok=false;
    if(BCryptImportKeyPair(s->ec,NULL,BCRYPT_ECCPUBLIC_BLOB,&remote,in->bytes,72,0)
       || BCryptSecretAgreement(s->my,remote,&secret,0)) goto done;
    ctx[144]=1;
    if(BCryptDeriveKey(secret,BCRYPT_KDF_HASH,&desc,k,32,&n,0) || n!=32) goto done;
    memcpy(&s->code,k,4); s->code%=100000000;
    ctx[144]=3;
    if(BCryptDeriveKey(secret,BCRYPT_KDF_HASH,&desc,s->bond,32,&n,0) || n!=32) goto done;
    ctx[144]=2;
    if(BCryptDeriveKey(secret,BCRYPT_KDF_HASH,&desc,k,32,&n,0) || n!=32) goto done;
    ok=!BCryptGenerateSymmetricKey(s->aes,&s->key,NULL,0,k,sizeof(k),0);
done:
    SecureZeroMemory(k,sizeof(k)); SecureZeroMemory(ctx,sizeof(ctx));
    if(secret) BCryptDestroySecret(secret);
    if(remote) BCryptDestroyKey(remote);
    return ok;
}
// Nonces are disjoint between directions. Each connection uses a new key.
static bool cryptData(Session *s, Frame *f, Data *data, bool sendMode, bool host) {
    if(!s->key) return false;
    if(sendMode) {
        memset(f,0,sizeof(*f)); f->id=SAMPLE; f->seq=++s->tx;
    } else if(f->id!=SAMPLE || f->seq<=s->rx) return false;
    uint8_t nonce[12]={0};
    nonce[0]=sendMode==host ? 1:2;
    memcpy(nonce+4,&f->seq,8);
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO auth;
    BCRYPT_INIT_AUTH_MODE_INFO(auth);
    auth.pbNonce=nonce; auth.cbNonce=12;
    auth.pbAuthData=(PUCHAR)f; auth.cbAuthData=12;
    auth.pbTag=f->tag; auth.cbTag=16;
    ULONG n=0;
    NTSTATUS st=sendMode
        ? BCryptEncrypt(s->key,(PUCHAR)data,sizeof(*data),&auth,NULL,0,f->bytes,sizeof(f->bytes),&n,0)
        : BCryptDecrypt(s->key,f->bytes,sizeof(f->bytes),&auth,NULL,0,(PUCHAR)data,sizeof(*data),&n,0);
    if(st || n!=sizeof(Data)) return false;
    if(!sendMode) s->rx=f->seq;
    return true;
}

// Run a local interoperability check before a session can be opened.
static bool cipherRound(const uint8_t *psk,uint8_t *next) {
    Session a={0}, b={0}; bool ok=false;
    Data x={.stamp=1234,.flags=APPROVE,.pad={.buttons=0x1000,.ry=-12345}}, y={0};
    Frame msg={0};
    if(!begin(&a) || !begin(&b) || !agreeWith(&a,&b.hello,true,psk) ||
       !agreeWith(&b,&a.hello,false,psk) || a.code!=b.code) goto done;
    if(!cryptData(&a,&msg,&x,true,true)) goto done;
    Frame bad=msg;
    bad.tag[0]^=1;
    if(cryptData(&b,&bad,&y,false,false)) goto done;
    if(!cryptData(&b,&msg,&y,false,false) || memcmp(&x,&y,sizeof(x)) ||
       cryptData(&b,&msg,&y,false,false)) goto done;
    x.stamp=9876;
    if(!cryptData(&b,&msg,&x,true,false) || !cryptData(&a,&msg,&y,false,true) ||
       memcmp(&x,&y,sizeof(x))) goto done;
    if(memcmp(a.bond,b.bond,32)) goto done;
    memcpy(next,a.bond,32);ok=true;
done:
    dispose(&a); dispose(&b);
    return ok;
}

static bool cipherTest(void){
    uint8_t test[32]={0}; bool ok=cipherRound(NULL,test) && cipherRound(test,test);
    SecureZeroMemory(test,32); return ok;
}
