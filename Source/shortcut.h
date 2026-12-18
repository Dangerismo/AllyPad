#ifndef ALLYPAD_SHORTCUT_H
#define ALLYPAD_SHORTCUT_H
#include "core.h"
#include <stdio.h>
#include <ctype.h>
// Binary Valve KeyValues. Parse before adding and leave all existing bytes
// intact. Unknown encodings and ambiguous entries are never rewritten.
typedef struct {const unsigned char *p,*end;} VReader;
typedef struct {unsigned index;bool found,sameName;} VResult;
static const unsigned char vEmpty[]={0,'s','h','o','r','t','c','u','t','s',0,8,8};
static const char *vText(VReader *v){
    const unsigned char *p=v->p,*end=memchr(p,0,(size_t)(v->end-p));
    if(!end)return NULL;
    v->p=end+1;return (const char*)p;
}
static bool vEquals(const char *a,const char *b){
    while(*a && *b && tolower((unsigned char)*a)==tolower((unsigned char)*b)){a++;b++;}
    return !*a && !*b;
}
static bool vObject(VReader *v,unsigned depth,const char *path,VResult *result){
    if(depth>12)return false;
    bool title=false,exe=false;
    while(v->p<v->end){
        unsigned type=*v->p++;
        if(type==8){
            if(depth==1){result->found|=exe;result->sameName|=title;}
            return true;
        }
        const char *name=vText(v);if(!name)return false;
        if(!depth){
            if(type || !name[0] || strlen(name)>7)return false;
            char *end=NULL;unsigned long k=strtoul(name,&end,10);
            if(*end || k>1000000)return false;
            if(result->index<=k)result->index=(unsigned)k+1;
        }
        if(!type){
            if(!vObject(v,depth+1,path,result))return false;
        }else if(type==1){
            const char *text=vText(v);if(!text)return false;
            if(depth==1 && vEquals(name,"AppName"))title=vEquals(text,"AllyPad");
            if(depth==1 && vEquals(name,"Exe"))exe=vEquals(text,path);
        }else{
            int n=(type==2 || type==3 || type==4 || type==6)?4:(type==7 || type==10)?8:0;
            if(!n || v->end-v->p<n)return false;
            v->p+=n;
        }
    }
    return false;
}
static bool inspectVDF(const unsigned char *src,size_t len,const char *exe,VResult *r){
    *r=(VResult){0};
    if(len<sizeof(vEmpty) || memcmp(src,vEmpty,sizeof(vEmpty)-2))return false;
    VReader v={src+sizeof(vEmpty)-2,src+len};
    return vObject(&v,0,exe,r) && v.end-v.p==1 && *v.p==8;
}
static uint32_t shortcutID(const char *exe){
    uint32_t crc=0xffffffff;
    for(int i=0;i<2;i++){
        const unsigned char *p=(const unsigned char*)(i?"AllyPad":exe);
        while(*p){crc^=*p++;for(int j=0;j<8;j++)crc=(crc>>1)^((crc&1)?0xedb88320u:0);}
    }
    return (~crc)|0x80000000u;
}
typedef struct {unsigned char *p,*end;bool bad;} VWriter;
static void vBytes(VWriter *w,const void *data,size_t n){
    if(w->bad || n>(size_t)(w->end-w->p)){w->bad=true;return;}
    memcpy(w->p,data,n);w->p+=n;
}
static void vField(VWriter *w,unsigned char type,const char *key){
    vBytes(w,&type,1);vBytes(w,key,strlen(key)+1);
}
static void vString(VWriter *w,const char *key,const char *value){
    vField(w,1,key);vBytes(w,value,strlen(value)+1);
}
static void vInteger(VWriter *w,const char *key,uint32_t val){
    vField(w,2,key);vBytes(w,&val,4);
}
static size_t appendVDF(const unsigned char *old,size_t n,const char *exe,const char *directory,
                        unsigned char *out,size_t cap){
    VResult info;
    if(!inspectVDF(old,n,exe,&info)||info.found||info.sameName)return 0;
    VWriter w={out,out+cap,false};char index[24];
    snprintf(index,sizeof(index),"%u",info.index);
    vBytes(&w,old,n-2);vField(&w,0,index);
    vInteger(&w,"appid",shortcutID(exe));vString(&w,"AppName","AllyPad");
    vString(&w,"Exe",exe);vString(&w,"StartDir",directory);
    vString(&w,"icon","");vString(&w,"ShortcutPath","");
    vString(&w,"LaunchOptions","--ally");
    vInteger(&w,"IsHidden",0);vInteger(&w,"AllowDesktopConfig",0);
    vInteger(&w,"AllowOverlay",0);vInteger(&w,"OpenVR",0);
    vInteger(&w,"Devkit",0);vString(&w,"DevkitGameID","");
    vInteger(&w,"DevkitOverrideAppID",0);vInteger(&w,"LastPlayTime",0);
    vString(&w,"FlatpakAppID","");vField(&w,0,"tags");vBytes(&w,"\x08\x08\x08\x08",4);
    size_t size=(size_t)(w.p-out);
    return !w.bad && inspectVDF(out,size,exe,&info) && info.found && info.sameName?size:0;
}
#endif
