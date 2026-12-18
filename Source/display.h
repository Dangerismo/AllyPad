static bool askSleep;static uint64_t wakeUntil,powerNotice;
static bool running,known,knownRadio,dark,shifted,symbols,paused,askForget,needSetup,waitingInstall;
static bool needMode,needPC,needForget,hadSession,forceBT,avoidBT,switching,controllerOnly;
static int page,dimMode,visibleCount,tickIndex;
static Candidate visible[5];
static uint64_t nextAction,lastTouch,liveSince,nextBattery;
static TextId messageId;
static int messageCode;
static wchar_t batteryLabel[40]=L"Ally",peerName[48],localName[48];
static void setMessage(TextId id){messageId=id;messageCode=0;}
static const wchar_t *currentMessage(void){
    if(!messageCode)return tr(messageId);
    static wchar_t line[192];
    swprintf(line,COUNT(line),L"%ls  (%d)",tr(messageId),messageCode);
    return line;
}
static HDC dc;
static int sw,sh;
static int leftBar,topBar;
static int sx(int v){return leftBar+MulDiv(v,sw,1280);}
static int sy(int v){return topBar+MulDiv(v,sh,720);}
static void box(int x,int y,int w,int h,int r,unsigned color) {
    if(w<1 || h<1) return;
    SetDCBrushColor(dc,color);
    if(!r){
        RECT q={sx(x),sy(y),sx(x+w),sy(y+h)};
        FillRect(dc,&q,(HBRUSH)GetStockObject(DC_BRUSH));
    }else RoundRect(dc,sx(x),sy(y),sx(x+w),sy(y+h),sx(r*2)-leftBar,sy(r*2)-topBar);
}
static void label(int x,int y,int w,int h,int size,int weight,unsigned c,int align,const wchar_t *txt) {
    RECT q={sx(x),sy(y),sx(x+w),sy(y+h)};
    HFONT font=CreateFontW(topBar-sy(size),0,0,0,weight,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
    HGDIOBJ old=SelectObject(dc,font);
    SetTextColor(dc,c);
    DrawTextW(dc,txt,-1,&q,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_END_ELLIPSIS|
        (align==2?DT_RIGHT:align==1?DT_CENTER:DT_LEFT));
    SelectObject(dc,old); DeleteObject(font);
}
static void lineSeries(const int *x,const int *y,int count,int width,unsigned color){
    POINT points[GRAPH_BINS];
    if(count<2 || count>GRAPH_BINS)return;
    for(int i=0;i<count;i++)points[i]=(POINT){sx(x[i]),sy(y[i])};
    HPEN pen=CreatePen(PS_SOLID,max(1,sy(width)-topBar),color);
    if(!pen)return;
    HGDIOBJ old=SelectObject(dc,pen);
    Polyline(dc,points,count);
    SelectObject(dc,old);DeleteObject(pen);
}
#include "layout.h"
#include "steam.h"
#include "video_return.h"
#include "video_ui.h"
static void slotPref(int i,bool write){
    wchar_t name[24];swprintf(name,24,L"Shortcut%d",i);
    if(write)remember(name,(DWORD)bindings[i]);
    else{
        DWORD val=preference(name,(DWORD)i);
        bindings[i]=val<COUNT(availableKeys)?(int)val:i;
    }
}
static void syncPair(void){
    EnterCriticalSection(&guard);
    known=paired();knownRadio=known&&pair.radio;
    if(known){
        memcpy(peerName,pair.name,sizeof(pair.name));peerName[31]=0;
    }
    LeaveCriticalSection(&guard);
}
static void fitWindow(bool desktop){
    DWORD style=desktop?(WS_OVERLAPPEDWINDOW & ~WS_MAXIMIZEBOX & ~WS_THICKFRAME):WS_POPUP;
    int w=GetSystemMetrics(SM_CXSCREEN),h=GetSystemMetrics(SM_CYSCREEN);
    int cw=min(w*9/10,min(h*14/10,max(1000,w/2))),ch=cw*9/16;
    RECT rect={0,0,cw,ch};AdjustWindowRect(&rect,style,FALSE);
    int ww=rect.right-rect.left,wh=rect.bottom-rect.top;
    SetWindowLongPtrW(win,GWL_STYLE,(LONG_PTR)(style|WS_VISIBLE));
    SetWindowPos(win,HWND_TOP,desktop?(w-ww)/2:0,desktop?(h-wh)/2:0,desktop?ww:w,desktop?wh:h,SWP_FRAMECHANGED|SWP_SHOWWINDOW);
}
static void boot(void){
    goPage(TAB_PAD);lastTouch=clockUs();paused=false;needSetup=false;avoidBT=false;forceBT=false;
    HOST=role!=HANDHELD;controllerOnly=role==CONTROL;
    if(HOST)profile=0;else profile=!!preference(L"Profile",0);
    identify();readPair();syncPair();
    memcpy(localName,machine,sizeof(machine));localName[31]=0;
    SetWindowTextW(win,HOST?L"AllyPad   /   Laptop":L"AllyPad   /   Ally");
    fitWindow(HOST);
    if(HOST){
        meterTried=false;
        if(!focusThread)focusThread=CreateThread(NULL,0,focusLoop,NULL,0,NULL);
        if(role==GAMING){
            openVG();needSetup=!virtualReady;
            if(vgError==1)installInfo=AP_LibraryError;
            else if(vgError==3)installInfo=AP_NoSlot;
        }
        if(!statsThread)statsThread=CreateThread(NULL,0,telemetry,NULL,0,NULL);
        if(!soundThread)soundThread=CreateThread(NULL,0,soundLoop,NULL,0,NULL);
    }
    if(!HOST && known && pair.preferBT && pair.radio && radio)forceBT=true;
    if(!HOST){
        videoPreferences();refreshPanelSize();
        for(int i=0;i<SLOTS;i++)slotPref(i,false);
        InterlockedExchange(&autoKeyboard,!!preference(L"AutoKeys",1));
        InterlockedExchange(&desktopMode,0);
        gain=(int)min(2,preference(L"Gain",1));dimMode=(int)min(2,preference(L"Dim",0));
        InterlockedExchange(&haptics,!!preference(L"Vibration",1));
    }
    focused=GetForegroundWindow()==win;nextAction=0;
}
static void resetRole(void){
    stopMeter();
    removeRadio();if(HOST)closeVG();else vibrate(0,0);
    role=CHOOSE;remember(L"Role",CHOOSE);
    SecureZeroMemory(&pair,sizeof(pair));known=false;peerName[0]=0;radio=0;
    needSetup=false;paused=false;forceBT=false;switching=false;
    setMessage(AP_Empty);installInfo=AP_Empty;savedOK=1;
    SetWindowTextW(win,L"AllyPad");fitWindow(true);
}
static void startSession(bool useBT,DWORD ip){
    if(videoTask || running || setupThread || paused || waitingInstall || needSetup)return;
    resetVideoLink();
    stopScan();
    sendSleepUntil=0;askSleep=false;powerNotice=0;
    InterlockedExchange(&suspendRequest,0);InterlockedExchange(&suspendError,0);
    config=(Config){.bluetooth=useBT,.ip=ip,.address=pair.radio};
    memset(&shown,0,sizeof(shown));memset(&touch,0,sizeof(touch));SecureZeroMemory(&keys,sizeof(keys));
    InterlockedExchange(&cancel,0);InterlockedExchange(&confirm,0);
    liveSince=0;hadSession=false;goPage(TAB_PAD);wasText=false;
    InterlockedExchange(&toggleKeys,0);InterlockedExchange(&testVibration,0);
    dark=false;shifted=false;symbols=false;
    lastTouch=clockUs();
    if(!avoidBT)setMessage(AP_Empty);
    worker=CreateThread(NULL,0,run,NULL,0,NULL);running=worker!=NULL;
    if(!running){nextAction=clockUs()+1600000;setMessage(AP_RetryStart);}
}
static void requestStop(bool pause){
    cancelStream();paused=pause;dark=false;
    if(running)InterlockedExchange(&cancel,1);
    stopScan();visibleCount=0;nextAction=clockUs()+240000;
}
static void typeKey(uint16_t code){
    EnterCriticalSection(&guard);
    unsigned number=functionNumber(code);
    if(shown.online && focused && (!number || shown.fnOK || code==KC_F11)){
        if(pushKey(&keys,code) && number && down==TYPE+code && shown.fnOK)
            localFn=(uint16_t)number;
    }
    LeaveCriticalSection(&guard);
    if(code>=32 && code<KC_BACK && shifted)shifted=false;
}
static void act(int id){
    if(!id)return;
    lastTouch=clockUs();
    if(videoAction(id))return;
    if(id==UI_LANGUAGE){
        changeLanguage();remember(L"UILanguage",appEnglish);
        shifted=symbols=false;nextBattery=0;
        InvalidateRect(win,NULL,FALSE);return;
    }
    if(id==KEY_LAYOUT && role==HANDHELD && page==TAB_KEYS){
        layoutChosen=true;keyboardEnglish=!keyboardEnglish;
        remember(L"KeyLayout",keyboardEnglish);
        shifted=symbols=false;return;
    }
    if(id==WINDOW_EXIT){PostMessage(win,WM_CLOSE,0,0);return;}
    if(id==STEAM_ADD && role==HANDHELD){addSteam();return;}
    if(id==METER_TOGGLE && role==GAMING){
        if(fpsProcess){stopMeter();remember(L"FPS",0);}
        else{remember(L"FPS",1);startMeter(meterState==FPS_GRANT);}
        return;
    }
    if(id==INFO){licenses();return;}
    if(role==CHOOSE){
        if(id==PICK_GAME || id==PICK_CONTROL || id==PICK_ALLY){
            role=id==PICK_GAME?GAMING:id==PICK_CONTROL?CONTROL:HANDHELD;
            remember(L"Role",role);boot();
        }
        return;
    }
    if(id>=SLOT && id<SLOT+SLOTS){
        if(editSlot>=0){if(editSlot==id-SLOT)backPage();else editSlot=id-SLOT;return;}
        id=availableKeys[bindings[id-SLOT]].id;
        if(id==VIDEO_TILE){videoAction(id);return;}
        if(locked && (id==SCROLLUP || id==SCROLLDOWN))return;
    }
    if(id==CONFIGURE){if(editSlot>=0)backPage();else editSlot=0;autoOpened=false;return;}
    if(id==CONFIG_DONE || id==PAGE_BACK){backPage();return;}
    if(id==FPS_HELP && page==FPS_DETAILS){fpsHelp=!fpsHelp;return;}
    if(id==CONFIG_RESET && editSlot>=0){
        for(int i=0;i<SLOTS;i++){bindings[i]=i;slotPref(i,true);}
        return;
    }
    if(id>=BIND && id<BIND+COUNT(availableKeys) && editSlot>=0){
        bindings[editSlot]=id-BIND;slotPref(editSlot,true);return;
    }
    if(id==OPEN_HOME){if(editSlot>=0)backPage();else togglePage(TAB_OPTIONS);return;}
    if(id==MODE){needMode=true;requestStop(false);return;}
    if(id==CHANGE_PC && !HOST){InterlockedExchange(&desktopMode,0);needPC=true;requestStop(false);return;}
    if(id==WAKE){dark=false;return;}
    if(id==MINIMIZE){ShowWindow(win,SW_MINIMIZE);return;}
    if(id==FORGET){askForget=true;return;}
    if(id==SLEEP_PC && !HOST && running){askSleep=!askSleep;return;}
    if(id==DO_SLEEP && askSleep && !HOST && running){
        askSleep=false;
        EnterCriticalSection(&guard);
        if(shown.online){sendSleepUntil=clockUs()+1000000;powerNotice=clockUs()+5200000;}
        LeaveCriticalSection(&guard);return;
    }
    if(id==WAKE_PC && !HOST && known && !running){
        wakeUntil=wakePeer()?clockUs()+27000000:0;
        setMessage(wakeUntil?AP_WakeSent:AP_WakeLocal);
        return;
    }
    if(id==BACK){askForget=false;askSleep=false;return;}
    if(id==ACCEPT_FORGET){
        askForget=false;needForget=true;requestStop(false);return;
    }
    if(id==DRIVER){needSetup=true;requestStop(false);return;}
    if(id==SKIP){
        if(!setupThread && !waitingInstall && !running){closeVG();role=CONTROL;remember(L"Role",role);needSetup=false;controllerOnly=true;paused=false;}
        return;
    }
    if(id==INSTALL && HOST && needSetup && !waitingInstall && !setupThread){
        waitingInstall=true;installInfo=AP_Empty;progress=0;requestStop(false);return;
    }
    if(id==STOP){requestStop(true);return;}
    if(id==RESUME){
        paused=false;nextAction=0;setMessage(AP_Empty);avoidBT=false;
        if(!HOST && known && pair.preferBT && knownRadio && radio)forceBT=true;
        return;
    }
    if(id==REFRESH){stopScan();visibleCount=0;setMessage(AP_Empty);nextAction=0;return;}
    if(id>=TARGET && id<TARGET+visibleCount && !running && !known){
        Candidate pick=visible[id-TARGET];wcsncpy(peerName,pick.name,31);peerName[31]=0;
        startSession(false,pick.ip);return;
    }
    if((id==BT || id==WIFI) && !HOST && known){
        if(running && config.bluetooth==(id==BT))return;
        forceBT=id==BT;avoidBT=false;switching=true;requestStop(false);return;
    }
    if(!running)return;
    if(id==ACCEPT){InterlockedExchange(&confirm,1);return;}
    if(id==CLOSE_ACTIVE && !HOST){
        EnterCriticalSection(&guard);
        if(shown.online && focused && shown.closeState!=CW_UNSUPPORTED && shown.closeState!=CW_SENT)
            pushKey(&keys,KC_CLOSE);
        LeaveCriticalSection(&guard);
        return;
    }
    if(id>=TYPE){typeKey((uint16_t)(id-TYPE));return;}
    if((id>=TAB_PAD && id<=TAB_OPTIONS) || id==SHOW_MAP || id==FPS_DETAILS || id==LINK_DETAILS || id==STICK_VIEW){togglePage(id);return;}
    if(id==SWITCH_MODE && !HOST){
        EnterCriticalSection(&guard);touch.hold=0;
        InterlockedExchange(&desktopMode,!desktopMode);LeaveCriticalSection(&guard);
        if(editSlot>=0 || page==SHOW_MAP)backPage();
        return;
    }
    if(id==VIBE_TEST && !HOST){testNotice=clockUs()+500000;InterlockedExchange(&testVibration,1);return;}
    if(id==AUTO_KEYS){InterlockedExchange(&autoKeyboard,!autoKeyboard);remember(L"AutoKeys",autoKeyboard);wasText=false;return;}
    if(id==LOCK)locked=!locked;
    if(id==VIBE){InterlockedExchange(&haptics,!haptics);remember(L"Vibration",haptics);}
    if(id==SENS){InterlockedExchange(&gain,(gain+1)%3);remember(L"Gain",gain);}
    if(id==SLEEP_MODE){dimMode=(dimMode+1)%3;remember(L"Dim",dimMode);}
    if(id==SHIFT)shifted=!shifted;
    if(id==SYMBOLS){symbols=!symbols;shifted=false;}
    if(id==DARK)dark=true;
    EnterCriticalSection(&guard);
    if(id==TAP)touch.actions[CLICK]++;
    if(id==SECONDARY)touch.actions[RIGHT]++;
    if(id==SCROLLUP)touch.wheel++;
    if(id==SCROLLDOWN)touch.wheel--;
    if(id==PLUS)touch.actions[LOUDER]++;
    if(id==MINUS)touch.actions[QUIETER]++;
    if(id==SILENCE)touch.actions[MUTE]++;
    LeaveCriticalSection(&guard);
}
static UINT pointerID,secondaryID;
static uint64_t repeated;
static bool two,multiScrolled;
static int secondY,firstY,scrollBase;
static PadRail mainRail;
static void release(void) {
    EnterCriticalSection(&guard);touch.hold=0;
    if(down>=TYPE && functionNumber((uint16_t)(down-TYPE)))localFn=0;
    LeaveCriticalSection(&guard);
    down=0;pointerID=0;secondaryID=0;two=false;multiScrolled=false;drag=false;moved=false;
}
static void input(int type,int px,int py,UINT pid){
    if(sw<1||sh<1)return;
    int x=MulDiv(px-leftBar,1280,sw),y=MulDiv(py-topBar,720,sh);
    if(!down && type!=1)return;
    lastTouch=clockUs();
    if(type==1){
        if(down>=TYPE && pid && pid!=pointerID && hit(x,y)>=TYPE){
            if(!repeated)act(down);
            release();
        }
        if(down){
            if(down==SURFACE && !two && !drag && pid && pid!=pointerID && hit(x,y)==SURFACE){
                secondaryID=pid;two=true;secondY=y;firstY=lastY;scrollBase=(firstY+secondY)/2;
            }
            return;
        }
        down=hit(x,y);if(!down)return;
        pointerID=pid;downX=lastX=x;downY=lastY=y;
        downAt=clockUs();repeated=0;moved=false;drag=false;
        if(down==SCROLL_RAIL)mainRail=railBegin(y,175,recovery.due?324:424,false);
        if(down>=TYPE && down!=TYPE+KC_BACK) {
            // Keyboard uses touch-down for lower delay; allow a second thumb immediately.
            act(down);repeated=downAt;
        }
    } else if(two && (pid==pointerID || pid==secondaryID)){
        if(type==3){
            if(!multiScrolled && !moved && clockUs()-downAt<390000)act(SECONDARY);
            release();
        }else{
            if(pid==pointerID)firstY=y;else secondY=y;
            int units=(scrollBase-(firstY+secondY)/2)/21;
            if(units){
                scrollBase-=units*21;multiScrolled=true;
                EnterCriticalSection(&guard);touch.wheel+=(uint32_t)units;LeaveCriticalSection(&guard);
            }
        }
        return;
    }else if(pointerID!=pid)return;
    if(down==SCROLL_RAIL && type!=1){
        int units=railWheel(&mainRail,y,type==3);
        if(units){
            EnterCriticalSection(&guard);touch.wheel+=(uint32_t)units;LeaveCriticalSection(&guard);
        }
        lastY=y;
        if(type==3)release();
        InvalidateRect(win,NULL,FALSE);return;
    }
    if(down==SURFACE && type!=1){
        if(!moved && (abs(x-downX)>4||abs(y-downY)>4))moved=true;
        if(moved||drag){
            const int speed[]={14,20,32};int scale=speed[gain];
            EnterCriticalSection(&guard);
            touch.x+=(uint32_t)MulDiv(x-lastX,scale,10);
            touch.y+=(uint32_t)MulDiv(y-lastY,scale,10);
            LeaveCriticalSection(&guard);lastX=x;lastY=y;
        }
    }
    if(type==3){
        int action=0;
        if(down==SURFACE){
            if(!moved && !drag && clockUs()-downAt<400000)action=TAP;
        }else if(hit(x,y)==down && !repeated)action=down;
        release();act(action);
    }
    InvalidateRect(win,NULL,FALSE);
}
static void updateInstall(void){
    if(waitingInstall && !running){
        waitingInstall=false;closeVG();
        setupThread=CreateThread(NULL,0,installWorker,NULL,0,NULL);
        if(!setupThread)installInfo=AP_InstallError;
    }
    if(!setupThread || WaitForSingleObject(setupThread,0)!=WAIT_OBJECT_0)return;
    DWORD result=6;GetExitCodeThread(setupThread,&result);CloseHandle(setupThread);setupThread=NULL;
    const TextId reasons[]={
        AP_DriverPending,
        AP_DownloadError,
        AP_VerifyError,
        AP_SaveError,
        AP_InstallCancelled,
        AP_RestartNeeded,
        AP_IncompleteSetup
    };
    openVG();
    installInfo=reasons[result<=6?result:6];
    if(virtualReady){needSetup=false;controllerOnly=false;installInfo=AP_Empty;nextAction=0;}
}
static void timer(HWND h){
    checkSteam();
    uint64_t now=clockUs();
    if(HOST && running && !cancel && InterlockedExchange(&suspendRequest,0)){
        if(suspendLocal())InterlockedExchange(&cancel,1);
        else InterlockedExchange(&suspendError,1);
    }
    if(wakeUntil && now>wakeUntil && !running){
        wakeUntil=0;setMessage(AP_WakeTimeout);
    }
    if(powerNotice && now>powerNotice)powerNotice=0;
    tickIndex=(int)((now/100000)%20);
    EnterCriticalSection(&guard);Status vs=shown;LeaveCriticalSection(&guard);
    manageStream(vs,now);
    if(running && WaitForSingleObject(worker,0)==WAIT_OBJECT_0){
        CloseHandle(worker);worker=NULL;running=false;release();dark=false;askSleep=false;powerNotice=0;
        ackKeys(&keys,keys.sent);syncPair();
        if(!HOST)SetThreadExecutionState(ES_CONTINUOUS);
        if(!cancel && shown.error){setMessage(shown.error);messageCode=shown.errorCode;}
        if(!cancel && config.bluetooth && !HOST){
            avoidBT=true;forceBT=false;setMessage(AP_BluetoothLost);
        }
        if(!cancel && HOST && shown.ready==0)nextAction=now+1800000;
        else nextAction=now+(switching?440000:250000);
        if(!cancel && HOST && hadSession)setMessage(AP_ReadyAgain);
        InterlockedExchange(&cancel,0);
        memset(&shown,0,sizeof(shown));
    }
    if(!running && videoTask)return;
    if(!running && needMode){
        needMode=false;resetRole();InvalidateRect(h,NULL,FALSE);return;
    }
    if(role==CHOOSE)return;
    if(!running && needPC){
        needPC=false;profile=!profile;remember(L"Profile",profile);
        SecureZeroMemory(&pair,sizeof(pair));known=false;peerName[0]=0;
        savedOK=1;readPair();syncPair();videoPreferences();
        forceBT=known && pair.preferBT && pair.radio && radio;
        switching=false;avoidBT=false;paused=false;nextAction=0;
        setMessage(AP_Empty);
    }
    if(!running && needForget){
        removeRadio();needForget=false;switching=false;forceBT=false;avoidBT=false;
        if(forgetPair()){peerName[0]=0;setMessage(AP_Empty);}
        else setMessage(AP_ForgetError);
        syncPair();
    }
    if(HOST){
        updateInstall();checkMeter();
        if(role==GAMING && !needSetup && !waitingInstall && !setupThread && !meterTried && preference(L"FPS",1))
            startMeter(false);
    }
    if(testNotice && now>testNotice)testNotice=0;

    if(!running && !paused && !needSetup && !askForget && !setupThread && now>=nextAction){
        if(HOST){startSession(false,0);}
        else if(forceBT && known && knownRadio && radio){
            forceBT=false;switching=false;startSession(true,0);
        }else{
            if(searchTask && WaitForSingleObject(searchTask,0)==WAIT_OBJECT_0){stopScan();nextAction=now+800000;}
            else if(!searchTask)scan();
            EnterCriticalSection(&guard);
            int k=nCandidates;
            if(!down){visibleCount=k;memcpy(visible,candidates,sizeof(visible));}
            DWORD foundIP=k?candidates[0].ip:0;
            LeaveCriticalSection(&guard);
            if(known && foundIP){switching=false;startSession(false,foundIP);}
        }
    }
    if(running){
        EnterCriticalSection(&guard);Status view=shown;LeaveCriticalSection(&guard);
        if(!HOST && focused)SetThreadExecutionState(ES_CONTINUOUS|ES_DISPLAY_REQUIRED|ES_SYSTEM_REQUIRED);
        if(view.online){
            if(!hadSession){
                hadSession=true;wakeUntil=0;syncPair();identifyVideo();liveSince=now;lastTouch=now;
                if(!HOST && known && pair.preferBT!=config.bluetooth && !avoidBT){
                    pair.preferBT=config.bluetooth;InterlockedExchange(&savedOK,savePair());
                }
            }
            if(!HOST && focused && !down && !videoActive && !askSleep && !askForget && !powerNotice && editSlot<0){
                bool editing=autoKeyboard && view.textFocus;
                if(InterlockedExchange(&toggleKeys,0)){
                    dark=false;togglePage(TAB_KEYS);lastTouch=now;
                }else if(editing && !wasText && (page==TAB_PAD || page==TAB_ACTIONS)){
                    dark=false;togglePage(TAB_KEYS);autoOpened=true;lastTouch=now;
                }else if(!editing && autoOpened && page==TAB_KEYS){
                    backPage();lastTouch=now;
                }
                wasText=editing;
            }
            if(HOST && !videoPrompt && liveSince && now-liveSince>1150000){
                if(GetForegroundWindow()==h && !askForget && (view.padOK||controllerOnly))ShowWindow(h,SW_MINIMIZE);
                liveSince=0;
            }
            if(!HOST && editSlot<0 && dimMode && !down && !askForget && page==TAB_PAD && now-lastTouch>(dimMode==1?60000000ULL:300000000ULL))dark=true;
        }else if(hadSession){dark=false;lastTouch=now;wasText=false;}
    }
    if(!HOST && now>=nextBattery){
        SYSTEM_POWER_STATUS b={0};nextBattery=now+4000000;
        if(GetSystemPowerStatus(&b) && b.BatteryLifePercent<=100)
            swprintf(batteryLabel,COUNT(batteryLabel),tr(AP_Battery),(int)b.BatteryLifePercent,b.ACLineStatus==1?L" +":L"");
    }
    if(down>=SLOT && down<SLOT+SLOTS && !repeated && editSlot<0 && now-downAt>=570000){
        editSlot=down-SLOT;repeated=now;autoOpened=false;
    }
    if(down==SURFACE && !two && !moved && !drag && now-downAt>=400000){
        drag=true;EnterCriticalSection(&guard);touch.hold=1;LeaveCriticalSection(&guard);
    }
    if((down==SCROLLDOWN || down==SCROLLUP || down==TYPE+KC_BACK || down==PLUS || down==MINUS)
       && now-downAt>395000 && now-repeated>90000){act(down);repeated=now;}
    if(!IsIconic(h)){
        static uint64_t nextGraphDraw;
        if(videoPID && streamingFocus())return;
        if(HOST || (page!=FPS_DETAILS && page!=LINK_DETAILS) || !running || !hadSession || down || now>=nextGraphDraw){
            InvalidateRect(h,NULL,FALSE);
            nextGraphDraw=now+100000;
        }
    }
}
static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM p){
    switch(m){
    case WM_CREATE:return 0;
    case WM_ACTIVATEAPP:
        InterlockedExchange(&focused,!!w);
        if(!w){
            release();if(!HOST)SetThreadExecutionState(ES_CONTINUOUS);
            EnterCriticalSection(&guard);ackKeys(&keys,keys.sent);LeaveCriticalSection(&guard);
        }
        return 0;
    case WM_CLOSE:
        if(setupThread || waitingInstall || steamTask){MessageBeep(MB_OK);return 0;}
        cancelStream();hideReturn();DestroyWindow(h);return 0;
    case WM_DISPLAYCHANGE:
        if(!HOST){refreshPanelSize();hideReturn();fitWindow(false);}
        InvalidateRect(h,NULL,FALSE);return 0;
    case WM_POWERBROADCAST:
        if(w==PBT_APMRESUMEAUTOMATIC || w==PBT_APMRESUMESUSPEND){
            if(running)InterlockedExchange(&cancel,1);
            if(!HOST){stopScan();visibleCount=0;}
            dark=false;
        }
        return TRUE;
    case WM_TIMER:timer(h);return 0;
    case WM_KEYDOWN:
        if(w==VK_ESCAPE && !(p&(1L<<30))){
            if(videoPrompt)denyShare();else if(videoActive || recovery.due)act(VIDEO_CANCEL);else if(dark)act(WAKE);else if(askForget || askSleep)act(BACK);
            else if(!HOST && running && (editSlot>=0 || page!=TAB_PAD || depth))backPage();else if(!setupThread)act(WINDOW_EXIT);
        }
        return 0;
    case WM_POINTERDOWN:case WM_POINTERUPDATE:case WM_POINTERUP:{
        UINT id=GET_POINTERID_WPARAM(w);
        if(IS_POINTER_CANCELED_WPARAM(w)) {if(pointerID==id || secondaryID==id) release();return 0;}
        POINT xy={GET_X_LPARAM(p),GET_Y_LPARAM(p)}; ScreenToClient(h,&xy);
        input(m==WM_POINTERDOWN?1:m==WM_POINTERUP?3:2,xy.x,xy.y,id);return 0;
    }
    case WM_POINTERCAPTURECHANGED:if(pointerID==GET_POINTERID_WPARAM(w) || secondaryID==GET_POINTERID_WPARAM(w)) release();return 0;
    case WM_CANCELMODE:release();return 0;
    case WM_CAPTURECHANGED:if(!pointerID) release();return 0;
    case WM_LBUTTONDOWN:case WM_LBUTTONUP:case WM_MOUSEMOVE:
        if(((ULONG_PTR)GetMessageExtraInfo() & 0xFFFFFF00)==0xFF515700) return 0;
        if(m==WM_LBUTTONDOWN) SetCapture(h);
        input(m==WM_LBUTTONDOWN?1:m==WM_LBUTTONUP?3:2,GET_X_LPARAM(p),GET_Y_LPARAM(p),0);
        if(m==WM_LBUTTONUP) ReleaseCapture();
        return 0;
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{
        PAINTSTRUCT ps; HDC target=BeginPaint(h,&ps);
        RECT rect;GetClientRect(h,&rect);
        Fit f=fitUI(rect.right,rect.bottom);
        sw=f.w;sh=f.h;leftBar=f.x;topBar=f.y;
        if(sw && sh){
            dc=CreateCompatibleDC(target);
            HBITMAP image=CreateCompatibleBitmap(target,rect.right,rect.bottom);
            HGDIOBJ old=SelectObject(dc,image);
            SelectObject(dc,GetStockObject(NULL_PEN));SelectObject(dc,GetStockObject(DC_BRUSH));SetBkMode(dc,TRANSPARENT);
            EnterCriticalSection(&guard);Status copy=shown;LeaveCriticalSection(&guard);
            if(sw!=rect.right || sh!=rect.bottom){
                SetDCBrushColor(dc,INK);FillRect(dc,&rect,(HBRUSH)GetStockObject(DC_BRUSH));
            }
            layout(copy);
            if(steamTask){
                box(327,322,626,76,15,ICE);
                label(337,322,606,76,24,600,INK,1,tr(AP_SteamBusy));
            }
            BitBlt(target,0,0,rect.right,rect.bottom,dc,0,0,SRCCOPY);
            SelectObject(dc,old); DeleteObject(image); DeleteDC(dc);
        }
        EndPaint(h,&ps);return 0;
    }
    case WM_DESTROY: PostQuitMessage(0);return 0;
    }
    return DefWindowProc(h,m,w,p);
}
