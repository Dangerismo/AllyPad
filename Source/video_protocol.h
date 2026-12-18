#ifndef ALLYPAD_VIDEO_PROTOCOL_H
#define ALLYPAD_VIDEO_PROTOCOL_H
#include "handoff.h"
#include <stdio.h>
#include <wchar.h>
// Sunshine's own device list maps a Windows display name to a persistent
// display ID. Only a strictly validated UUID ever enters the config file.
static bool displayID(const char *log,unsigned index,char id[40]){
    char key[40];snprintf(key,sizeof(key),"DISPLAY%u\"",index);
    const char *row=strstr(log,"Currently available display devices:");
    while(row && (row=strstr(row,"\"device_id\""))){
        const char *v=strchr(row,':');if(!v)return false;
        row+=11;
        v=strchr(v,'"');if(!v)break;
        v++;
        if(*v!='{' || strlen(v)<39 || v[37]!='}' || v[38]!='"')continue;
        bool valid=true;
        for(int i=1;i<37;i++){
            if(i==9 || i==14 || i==19 || i==24)valid&=v[i]=='-';
            else valid&=strchr("0123456789ABCDEFabcdef",v[i])!=NULL;
        }
        if(!valid)continue;
        const char *next=strstr(row,"\"device_id\"");
        const char *name=strstr(row,"\"display_name\"");
        if(!name || (next && name>=next))continue;
        const char *colon=strchr(name,':');
        if(!colon)continue;
        const char *start=strchr(colon,'"');if(!start)continue;
        const char *end=strchr(start+1,'"');
        const char *hit=strstr(start+1,key);
        if(end && hit && hit<end && hit+strlen(key)-1==end){
            memcpy(id,v,38);id[38]=0;return true;
        }
    }
    return false;
}
static int sunOptions(char *out,size_t size,uint32_t token,const char *profile,const char *id){
    return snprintf(out,size,
      "sunshine_name = AllyPad-%08X\nport = %u\naddress_family = ipv4\n"
      "upnp = disabled\norigin_web_ui_allowed = pc\n"
      "lan_encryption_mode = 2\nwan_encryption_mode = 2\n"
      "file_apps = ally-apps.json\nfile_state = %s.json\ncredentials_file = guard.json\n"
      "system_tray = disabled\nnotify_pre_releases = disabled\n"
      "controller = disabled\nkeyboard = enabled\nmouse = enabled\nnative_pen_touch = enabled\n"
      "stream_audio = enabled\ninstall_steam_audio_drivers = disabled\n"
      "dd_configuration_option = disabled\ndd_resolution_option = disabled\ndd_refresh_rate_option = disabled\ndd_hdr_option = disabled\n"
      "nvenc_latency_over_power = disabled\nnvenc_opengl_vulkan_on_dxgi = disabled\n"
      "min_log_level = info\nlog_path = relay.log\n%s%s\n",
      (unsigned)token,STREAM_PORT,profile,id[0]?"output_name = ":"",id);
}
static const char desktopOnly[]="{\"env\":{},\"apps\":[{\"name\":\"Desktop\",\"image-path\":\"desktop.png\"}]}";
static void addressText(wchar_t *s,uint32_t ip,bool port){
    swprintf(s,48,L"%u.%u.%u.%u",(unsigned)(ip>>24),(unsigned)(ip>>16&255),(unsigned)(ip>>8&255),(unsigned)(ip&255));
    if(port)swprintf(s+wcslen(s),16,L":%u",STREAM_PORT);
}
static bool streamLine(wchar_t *dst,size_t cap,uint32_t ip,VideoPlan plan,bool hostSound,int quality,bool hdr){
    if(!local4(ip))return false;
    wchar_t address[48];addressText(address,ip,true);
    int n=swprintf(dst,cap,
      L"stream %ls Desktop --resolution %dx%d --fps %d --bitrate %d --display-mode borderless "
      L"--video-codec %ls --video-decoder auto --audio-config stereo --%lsaudio-on-host "
      L"--absolute-mouse --no-touchscreen-trackpad --no-quit-after --no-game-optimization --no-background-gamepad --no-multi-controller "
      L"--%lshdr --no-yuv444 --capture-system-keys never --keep-awake --no-frame-pacing --no-vsync",
      address,plan.width,plan.height,plan.fps,plan.rate,quality==0 && !hdr?L"H.264":L"auto",hostSound?L"":L"no-",hdr?L"":L"no-");
    return n>0 && (size_t)n<cap;
}
#endif
