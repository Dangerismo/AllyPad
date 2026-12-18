#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#define UNICODE
#define _UNICODE
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <windowsx.h>
#include <ws2bth.h>
#include <bluetoothapis.h>
#include <mmsystem.h>
#include <iphlpapi.h>
#include <xinput.h>
#include <shellapi.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <math.h>
#include <wchar.h>
#include "core.h"
#include "crypto.h"
#include "desktop.h"
enum { CHOOSE, HANDHELD, GAMING, CONTROL };
static int role;
static bool HOST;
static HANDLE statsThread,soundThread,focusThread;
#define PORT 36972
#define COUNT(a) (int)(sizeof(a)/sizeof((a)[0]))
static HWND win;
static HANDLE quit,worker;
static CRITICAL_SECTION guard;
static LARGE_INTEGER freq;
static uint64_t clockUs(void) {
    LARGE_INTEGER n; QueryPerformanceCounter(&n);
    return (uint64_t)(n.QuadPart/freq.QuadPart)*1000000ULL+
        (uint64_t)(n.QuadPart%freq.QuadPart)*1000000ULL/freq.QuadPart;
}
static volatile LONG cancel,confirm,focused,haptics=1;
static volatile LONG desktopMode,autoKeyboard=1,gain=1,wantFocus,editFocus,toggleKeys,testVibration;
static Touch touch;
#include "config.h"
#include "trust.h"
#include "input.h"
#include "runtime.h"
#include "power.h"
#include "devices.h"
#include "discovery.h"
#include "install.h"
#include "textfocus.h"
#include "frames.h"
#include "network.h"
#include "video.h"
#include "display.h"
int WINAPI WinMain(HINSTANCE instance,HINSTANCE last,LPSTR args,int show) {
    (void)last; (void)args; (void)show;
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    SetProcessDPIAware();
    if(args && !strncmp(args,"--display-session ",18))return displayGuard(args+18);
    selectLanguages(preference(L"UILanguage",2),preference(L"KeyLayout",2),
        PRIMARYLANGID(GetUserDefaultUILanguage())==LANG_GERMAN);
    QueryPerformanceFrequency(&freq);
    InitializeCriticalSection(&guard); quit=CreateEventW(NULL,TRUE,FALSE,NULL);
    WSADATA wd;
    if(WSAStartup(MAKEWORD(2,2),&wd) || !quit) return 1;
    if(!cipherTest()) {
        MessageBoxW(NULL,tr(AP_CryptoFailed),L"AllyPad",MB_ICONERROR);
        return 2;
    }
    const wchar_t *appClass=L"AllyPad1";
    HANDLE single=CreateMutexW(NULL,FALSE,appClass);
    if(single && GetLastError()==ERROR_ALREADY_EXISTS){
        HWND other=FindWindowW(appClass,NULL);
        if(other){ShowWindow(other,SW_RESTORE);SetForegroundWindow(other);}return 0;
    }
    role=(int)preference(L"Role",CHOOSE);
    if(role<0 || role>CONTROL)role=CHOOSE;
    if(args && !strcmp(args,"--ally"))role=HANDHELD;
    HOST=role!=HANDHELD;
    WNDCLASSW cls={0};
    cls.hInstance=instance; cls.lpfnWndProc=proc; cls.hCursor=LoadCursor(NULL,IDC_ARROW);
    cls.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(101)); cls.lpszClassName=appClass;
    if(!RegisterClassW(&cls)) return 1;
    int w=GetSystemMetrics(SM_CXSCREEN),h=GetSystemMetrics(SM_CYSCREEN);
    int cw=min(w*9/10,min(h*14/10,max(1000,w/2))), ch=cw*9/16;
    DWORD style=HOST?(WS_OVERLAPPEDWINDOW & ~WS_MAXIMIZEBOX & ~WS_THICKFRAME):WS_POPUP;
    RECT outer={0,0,cw,ch}; AdjustWindowRect(&outer,style,FALSE);
    int ww=outer.right-outer.left,wh=outer.bottom-outer.top;
    win=CreateWindowExW(0,cls.lpszClassName,L"AllyPad",style,
        HOST?(w-ww)/2:0,HOST?(h-wh)/2:0,HOST?ww:w,HOST?wh:h,NULL,NULL,instance,NULL);
    if(!win) return 1;
    ShowWindow(win,SW_SHOW);UpdateWindow(win);
    if(role)boot();
    SetTimer(win,1,50,NULL);
    MSG msg;
    while(GetMessage(&msg,NULL,0,0)>0) { TranslateMessage(&msg); DispatchMessage(&msg); }
    InterlockedExchange(&cancel,1); SetEvent(quit);stopScan();videoShutdown();
    if(worker && WaitForSingleObject(worker,2500)!=WAIT_OBJECT_0) return 1;
    stopMeter();
    if(focusThread)WaitForSingleObject(focusThread,500);
    if(soundThread)WaitForSingleObject(soundThread,1500);
    if(statsThread) WaitForSingleObject(statsThread,1000);
    if(HOST) closeVG(); else vibrate(0,0);
    removeRadio();SecureZeroMemory(&pair,sizeof(pair));
    WSACleanup(); return 0;
}
