// Only the receiving thread owns this short Alt-Tab sequence. Finish on silence,
// focus loss, a different command, a change of mode, or a disconnect.
static uint64_t switchDeadline;
static void finishSwitch(void){
    if(!switchDeadline)return;
    INPUT up={.type=INPUT_KEYBOARD};up.ki.wVk=VK_MENU;up.ki.dwFlags=KEYEVENTF_KEYUP;
    if(SendInput(1,&up,sizeof(up)))switchDeadline=0;
}
static bool cycleWindow(void){
    INPUT e[3]={0};
    for(int i=0;i<3;i++)e[i].type=INPUT_KEYBOARD;
    e[0].ki.wVk=VK_MENU;e[1].ki.wVk=VK_TAB;e[2].ki.wVk=VK_TAB;e[2].ki.dwFlags=KEYEVENTF_KEYUP;
    unsigned skip=switchDeadline?1:0;
    unsigned n=SendInput(3-skip,e+skip,sizeof(INPUT));
    if(n || skip)switchDeadline=clockUs()+800000;
    if(n+skip==3)return true;
    if(n+skip==2)SendInput(1,e+2,sizeof(INPUT));
    finishSwitch();return false;
}
// No titles or process names leave the laptop. Avoid Windows' desktop shutdown
// shortcut and keep AllyPad itself available for recovery.
static uint64_t closeUntil;
static uint8_t closeResult;
static uint8_t closeResponse(uint64_t now){
    return now<closeUntil?closeResult:CW_READY;
}
static void reportClose(uint8_t result){
    closeResult=result;
    closeUntil=clockUs()+(result==CW_SENT?900000:1300000);
}
static HWND closableForeground(void){
    HWND w=GetForegroundWindow();
    DWORD pid=0;wchar_t cls[128];
    if(!w || w==GetDesktopWindow() || w==GetShellWindow() || IsIconic(w) ||
       !GetWindowThreadProcessId(w,&pid) || !pid || pid==GetCurrentProcessId() ||
       !GetClassNameW(w,cls,128))return NULL;
    static const wchar_t *const exclude[]={L"Progman",L"WorkerW",L"Shell_TrayWnd",
        L"Shell_SecondaryTrayWnd",L"MultitaskingViewFrame",L"TaskSwitcherWnd"};
    for(unsigned i=0;i<sizeof(exclude)/sizeof(*exclude);i++)
        if(!_wcsicmp(cls,exclude[i]))return NULL;
    return w;
}
// Begin only from an acknowledged, deduplicated key command. Subsequent
// samples can prolong that press or end it, never generate a new key-down.
// Even if down and up fit between two samples the game gets a short pulse.
static struct {unsigned number;uint64_t earliestUp;HWND window;INPUT up;bool releasing;} heldFn;
static bool finishFn(void){
    if(!heldFn.number)return true;
    heldFn.releasing=true;
    if(SendInput(1,&heldFn.up,sizeof(INPUT))!=1)return false;
    memset(&heldFn,0,sizeof(heldFn));return true;
}
static bool beginFn(unsigned n,bool switching){
    if(!n || n>12 || switchDeadline)return false;
    // A standalone F4 must never complete an outstanding Alt+Tab as Alt+F4.
    if(n==4 && (switching || (GetAsyncKeyState(VK_MENU)&0x8000)))return false;
    HWND w=GetForegroundWindow();if(!w)return false;
    WORD vk=(WORD)(VK_F1+n-1);
    UINT scan=MapVirtualKeyW(vk,MAPVK_VK_TO_VSC);
    INPUT key={.type=INPUT_KEYBOARD};
    if(scan && scan<=255){key.ki.wScan=(WORD)scan;key.ki.dwFlags=KEYEVENTF_SCANCODE;}
    else key.ki.wVk=vk;
    if(w!=GetForegroundWindow() || SendInput(1,&key,sizeof(INPUT))!=1)return false;
    key.ki.dwFlags|=KEYEVENTF_KEYUP;
    heldFn.number=n;heldFn.earliestUp=clockUs()+50000;heldFn.window=w;heldFn.up=key;
    return true;
}
static bool syncFn(unsigned held,uint64_t now){
    if(heldFn.number && (heldFn.releasing || heldFn.window!=GetForegroundWindow() ||
        (held!=heldFn.number && now>=heldFn.earliestUp)))return finishFn();
    return true;
}
static bool emitKey(uint16_t k) {
    if(!finishFn())return false;
    if(k==KC_SWITCH)return cycleWindow();
    bool switching=switchDeadline!=0;
    finishSwitch();
    unsigned fn=functionNumber(k);
    if(fn)return beginFn(fn,switching);
    HWND target=NULL;
    if(k==KC_CLOSE){
        if(closeResponse(clockUs())==CW_SENT)return true;
        // Never defer a close across a focus change: it could hit a different app.
        if(switching || switchDeadline){reportClose(CW_SWITCHING);return true;}
        target=closableForeground();
        if(!target){reportClose(CW_NO_TARGET);return true;}
    }
    WORD vk=0,mod=0; DWORD extra=0;
    if(k>=KC_BACK){
        switch(k){
        case KC_BACK:vk=VK_BACK;break;
        case KC_RETURN:vk=VK_RETURN;break;
        case KC_TAB:vk=VK_TAB;break;
        case KC_ESCAPE:vk=VK_ESCAPE;break;
        case KC_LEFT:vk=VK_LEFT;break;
        case KC_RIGHT:vk=VK_RIGHT;break;
        case KC_UP:vk=VK_UP;break;
        case KC_DOWN:vk=VK_DOWN;break;
        case KC_DELETE:vk=VK_DELETE;break;
        case KC_HOME:vk=VK_HOME;break;
        case KC_END:vk=VK_END;break;
        case KC_PAGEUP:vk=VK_PRIOR;break;
        case KC_PAGEDOWN:vk=VK_NEXT;break;
        case KC_START:vk=VK_LWIN;break;
        case KC_PREVTAB:mod=VK_SHIFT;vk=VK_TAB;break;
        case KC_DESKTOP:mod=VK_LWIN;vk='D';break;
        case KC_ALL:mod=VK_CONTROL;vk='A';break;
        case KC_COPY:mod=VK_CONTROL;vk='C';break;
        case KC_PASTE:mod=VK_CONTROL;vk='V';break;
        case KC_UNDO:mod=VK_CONTROL;vk='Z';break;
        case KC_CUT:mod=VK_CONTROL;vk='X';break;
        case KC_FULLSCREEN:mod=VK_MENU;vk=VK_RETURN;break;
        case KC_CLOSE:mod=VK_MENU;vk=VK_F4;break;
        case KC_SPACE:vk=VK_SPACE;break;
        case KC_PROJECT:mod=VK_LWIN;vk='P';break;
        case KC_GAMEBAR:mod=VK_LWIN;vk='G';break;
        case KC_PLAY:vk=VK_MEDIA_PLAY_PAUSE;extra=KEYEVENTF_EXTENDEDKEY;break;
        case KC_NEXT:vk=VK_MEDIA_NEXT_TRACK;extra=KEYEVENTF_EXTENDEDKEY;break;
        case KC_PREVIOUS:vk=VK_MEDIA_PREV_TRACK;extra=KEYEVENTF_EXTENDEDKEY;break;
        default:return false;
        }
    }
    if((vk>=VK_PRIOR && vk<=VK_DOWN)||vk==VK_DELETE || vk==VK_LWIN) extra=KEYEVENTF_EXTENDEDKEY;
    INPUT e[4]={0}; unsigned i=0;
    if(mod){
        e[i].type=INPUT_KEYBOARD; e[i].ki.wVk=mod;
        if(mod==VK_LWIN)e[i].ki.dwFlags=KEYEVENTF_EXTENDEDKEY;
        i++;
    }
    e[i].type=INPUT_KEYBOARD; e[i].ki.wVk=vk; e[i].ki.dwFlags=extra;
    if(!vk){e[i].ki.dwFlags=KEYEVENTF_UNICODE;e[i].ki.wScan=k;}
    e[i+1]=e[i]; e[i+1].ki.dwFlags|=KEYEVENTF_KEYUP;i+=2;
    if(mod){e[i]=e[0];e[i++].ki.dwFlags|=KEYEVENTF_KEYUP;}
    if(target && GetForegroundWindow()!=target){reportClose(CW_SWITCHING);return true;}
    UINT n=SendInput(i,e,sizeof(INPUT));
    if(n && n<i){
        if(n==(mod?2u:1u)) SendInput(1,&e[n],sizeof(INPUT));
        if(mod) SendInput(1,&e[3],sizeof(INPUT));
    }
    if(k==KC_CLOSE)reportClose(n==i?CW_SENT:CW_FAILED);
    return n==i;
}
