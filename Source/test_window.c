#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#include <assert.h>
#include "keys.h"
typedef unsigned WORD,UINT,DWORD;
enum {INPUT_KEYBOARD,KEYEVENTF_EXTENDEDKEY=1,KEYEVENTF_KEYUP=2,KEYEVENTF_UNICODE=4,VK_MENU=7,VK_TAB,VK_SHIFT,VK_PRIOR,VK_NEXT,VK_LEFT,VK_RIGHT,VK_UP,VK_DOWN,VK_HOME,VK_END,VK_BACK,VK_RETURN,VK_LWIN,VK_CONTROL,VK_ESCAPE,VK_F4,VK_F11,VK_DELETE,VK_SPACE,VK_MEDIA_PLAY_PAUSE,VK_MEDIA_NEXT_TRACK,VK_MEDIA_PREV_TRACK};
typedef struct {int type;struct {WORD wVk,dwFlags,wScan;} ki;}INPUT;
#include <wchar.h>
typedef void *HWND;
#define W(i) ((HWND)(uintptr_t)(i))
static HWND activeWindow=W(4);
static int inactive,appPid=233,changing,changeCount,fd,fu;
static const wchar_t *cls=L"StandardWindow";
static HWND GetForegroundWindow(void){return changing && ++changeCount>1?W(241):activeWindow;}
static HWND GetDesktopWindow(void){return W(1);}
static HWND GetShellWindow(void){return W(2);}
static int IsIconic(HWND w){return inactive;}
static int GetWindowThreadProcessId(HWND w,DWORD *pid){*pid=appPid;return 34;}
static int GetCurrentProcessId(void){return 443;}
static int GetClassNameW(HWND w,wchar_t *buf,int max){wcscpy(buf,cls);return wcslen(cls);}
#ifndef _WIN32
#define _wcsicmp wcscasecmp
#endif
static int alt,taps,up,limit=-1;
static uint64_t now=1000;
static uint64_t clockUs(void){return now;}
enum { VK_F1=0x70,KEYEVENTF_SCANCODE=8,MAPVK_VK_TO_VSC=0 };
static int scanDown,scanUp,scanNum,unmapped,physAlt;
static int GetAsyncKeyState(unsigned v){assert(v==VK_MENU);return (physAlt || alt)?0x8000:0;}
static unsigned MapVirtualKeyW(unsigned v,int m){
    assert(v>=0x70 && v<=0x7b && !m);
    return unmapped?0:(v<=0x79?v-0x70+0x3b:v-0x7a+0x57);
}
static unsigned SendInput(UINT n,INPUT *i,int size){
    if(limit>=0 && limit<n){n=limit;limit=-1;}
    for(int j=0;j<n;j++){
        if((i[j].ki.dwFlags&KEYEVENTF_SCANCODE) || i[j].ki.wVk>=VK_F1){
            assert(i[j].type==INPUT_KEYBOARD && n==1);
            if(!unmapped)assert(i[j].ki.wVk==0 && i[j].ki.wScan==MapVirtualKeyW(VK_F1+scanNum-1,0));
            else assert(i[j].ki.wVk==VK_F1+scanNum-1 && !i[j].ki.wScan);
            if(i[j].ki.dwFlags&KEYEVENTF_KEYUP)scanUp++;else scanDown++;
            assert(scanUp<=scanDown && scanDown-scanUp<=1);
        }
        if(i[j].ki.wVk==VK_F4){assert(alt==1);if(i[j].ki.dwFlags&KEYEVENTF_KEYUP)fu++;else fd++;}
        if(i[j].ki.wVk==VK_MENU)alt+=(i[j].ki.dwFlags&KEYEVENTF_KEYUP)?-1:1;
        if(i[j].ki.wVk==VK_TAB && alt){if(i[j].ki.dwFlags&KEYEVENTF_KEYUP)up++;else taps++;}
        assert(alt>=0 && alt<=1);
    }
    return n;
}
#include "input.h"
int main(void){
    for(int i=1;i<=5;i++){assert(emitKey(KC_SWITCH));assert(alt==1 && taps==i && up==i && switchDeadline==now+800000);now+=520000;}
    finishSwitch();assert(!alt&&!switchDeadline);finishSwitch();assert(!alt);
    assert(emitKey(KC_SWITCH));assert(emitKey(KC_RETURN));assert(!alt && up==taps);
    for(int i=0;i<3;i++){limit=i;assert(!emitKey(KC_SWITCH));assert(!alt && up==taps);}
    limit=-1;assert(closeResponse(now)==CW_READY);
    KeyQueue q={0};uint32_t delivered=0;
    assert(pushKey(&q,KC_CLOSE));Keys repeated=peekKeys(&q);
    assert(takeKeys(&delivered,repeated,emitKey));assert(!alt && fd==1 && fu==1 && closeResponse(now)==CW_SENT);
    now+=230000;assert(emitKey(KC_CLOSE) && fd==1);
    now+=1400000;assert(takeKeys(&delivered,repeated,emitKey) && fd==1);
    assert(emitKey(KC_CLOSE));assert(!alt && fd==2 && fu==2);
    now+=2000000;
    for(int i=0;i<3;i++){activeWindow=W(i);assert(emitKey(KC_CLOSE));assert(closeResponse(now)==CW_NO_TARGET && fd==2);}
    activeWindow=W(21);appPid=443;assert(emitKey(KC_CLOSE) && fd==2);
    appPid=299;inactive=1;assert(emitKey(KC_CLOSE) && fd==2);
    inactive=0;cls=L"Shell_TrayWnd";assert(emitKey(KC_CLOSE) && fd==2);
    cls=L"WorkerW";assert(emitKey(KC_CLOSE) && fd==2);
    cls=L"Progman";assert(emitKey(KC_CLOSE) && fd==2);
    cls=L"gameWindow";changing=1;assert(emitKey(KC_CLOSE) && fd==2 && closeResponse(now)==CW_SWITCHING);
    changing=0;assert(emitKey(KC_SWITCH) && alt==1);assert(emitKey(KC_CLOSE) && !alt && fd==2 && closeResponse(now)==CW_SWITCHING);
    for(int i=0;i<4;i++){limit=i;assert(!emitKey(KC_CLOSE));assert(!alt && fd==fu && closeResponse(now)==CW_FAILED);}
    now+=1000000;assert(emitKey(KC_CLOSE));assert(!alt && fd==fu && closeResponse(now)==CW_SENT);
    puts("PASS: exactly one Alt+F4, disallowed foregrounds, focus race, duplicate delivery, cooldown, partial sends.");
    assert(KC_F11==0xf015 && KC_CLOSE==0xf01e && functionNumber(KC_CLOSE)==0 && !functionCode(13));
    for(unsigned n=1;n<=12;n++){
        scanNum=n;
        uint16_t code=functionCode(n);assert(functionNumber(code)==n && allowedKey(code));
        int d=scanDown;KeyQueue tx={0};uint32_t rx=0;assert(pushKey(&tx,code));Keys sent=peekKeys(&tx);
        assert(takeKeys(&rx,sent,emitKey) && scanDown==d+1 && heldFn.number==n);
        for(int j=0;j<90;j++){assert(takeKeys(&rx,sent,emitKey));now+=7000;assert(syncFn(n,now));}
        assert(scanDown==d+1 && heldFn.number==n && scanUp==d);
        assert(syncFn(0,now) && !heldFn.number && scanUp==scanDown);
        assert(syncFn(n,now) && !heldFn.number);
        d=scanDown;assert(emitKey(code));now+=49500;assert(syncFn(0,now) && heldFn.number==n);
        now+=501;assert(syncFn(0,now) && !heldFn.number && scanDown==d+1 && scanUp==scanDown);
    }
    scanNum=4;assert(emitKey(KC_SWITCH) && !emitKey(KC_F4) && !alt && !heldFn.number);
    physAlt=1;assert(!emitKey(KC_F4));physAlt=0;assert(emitKey(KC_F4));activeWindow=W(828);
    assert(syncFn(4,now) && !heldFn.number);assert(scanUp==scanDown && fu==fd);
    scanNum=9;assert(emitKey(KC_F9));limit=0;assert(!finishFn() && heldFn.number==9);
    assert(syncFn(9,now) && !heldFn.number && scanUp==scanDown);
    limit=0;assert(!emitKey(KC_F9) && !heldFn.number);
    unmapped=1;assert(emitKey(KC_F9) && finishFn() && scanUp==scanDown);
    unmapped=0;assert(emitKey(KC_F9));assert(emitKey(KC_SWITCH) && !heldFn.number);finishSwitch();
    assert(!alt && scanUp==scanDown);
    puts("PASS: 12 F-key scancodes, replay, hold, tap, F4 protection, focus loss, Alt-Tab, partial sends, VK fallback.");
    puts("PASS: Alt+Tab repeat, other command, release and partial SendInput failure");
}
