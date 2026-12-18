static void denyShare(void){
    videoReport(VR_FAIL,0,RE_BLOCKED);
    InterlockedExchange(&videoPrompt,0);
    if(HOST)ShowWindow(win,SW_MINIMIZE);
}
static void videoConsent(bool yes){
    if(!HOST || !videoPrompt || !videoAccessible)return;
    VideoWire peer=videoSnapshot(false);
    if(!yes || !goodRequest(peer) || peer.request!=previousRequest){denyShare();return;}
    remember(videoPreference,1);videoAllowed=true;
    InterlockedExchange(&videoPrompt,0);
    ShowWindow(win,SW_MINIMIZE);
    beginWorker(peer);
}
static void revokeShare(void){
    if(!HOST)return;
    if(videoAccessible)remember(videoPreference,0);
    videoAllowed=false;cancelStream();
    if(videoPrompt)denyShare();
    else if(!videoTask)clearOffer();
}
static void manageStream(Status view,uint64_t now){
    static uint64_t promptDeadline,refreshScreens,offline,localRead;
    VideoWire remote=view.video;
    if(view.online)offline=0;
    else if(!offline)offline=now;
    if(!running || cancel || (offline && now-offline>1350000)){
        if(videoTask)cancelStream();
        if(videoPrompt)denyShare();
    }
    if(recovery.due && (!view.online || !running || cancel || !videoAccessible || page!=TAB_PAD ||
                          askSleep || askForget || dark || editSlot>=0))recovery.due=0;
    if(videoTask){
        if(view.online && HOST && (!goodRequest(remote) || remote.request!=previousRequest))
            cancelStream();
        stageLocal=videoSnapshot(true);
        if(!HOST && view.online && remote.request==transfer.request.request &&
           stageLocal.phase!=VR_FAIL && stageLocal.phase!=VR_STOP){
            if(remote.phase==VR_FAIL || remote.phase==VR_STOP){
                if(!videoStop)videoLocalError=remote.error?remote.error:RE_STOP;
                cancelStream();
            }
        }
        if(!HOST && stageLocal.phase==VR_PLAY && !videoQuick){
            videoQuick=true;remember(videoPreference,1);
        }
        if(!HOST)returnControl(now);
        if(WaitForSingleObject(videoTask,0)!=WAIT_OBJECT_0)return;
        DWORD error=0;if(!GetExitCodeThread(videoTask,&error))error=HOST?RE_SUN:RE_MOON;
        CloseHandle(videoTask);videoTask=NULL;
        InterlockedExchange(&videoPID,0);hideReturn();
        videoActive=false;
        if(error==RE_RESTORE){
            videoLocalError=RE_RESTORE;reopenStream=false;
            if(HOST){ShowWindow(win,SW_RESTORE);FlashWindow(win,TRUE);}
        }else if(!videoLocalError && error && error<RE_TOTAL && !videoStop)videoLocalError=error;
        if(HOST){
            if(error)videoReport(VR_FAIL,0,error<RE_TOTAL?error:RE_SUN);
            else videoReport(VR_STOP,0,RE_STOP);
        }else{
            clearOffer();
            if(running && !cancel){
                if(reopenStream && view.online && !videoLocalError){
                    goPage(TAB_PAD);recovery=(Recovery){.due=now+800000,.expires=now+18000000};
                }else if(videoLocalError==RE_LOST && view.online && !recovery.tried){
                    goPage(TAB_PAD);recoveryArm(&recovery,now);
                }else if(videoLocalError && view.online){
                    if(page!=VIDEO_VIEW)togglePage(VIDEO_VIEW);
                }else goPage(TAB_PAD);
                if(IsIconic(win))ShowWindow(win,SW_RESTORE);
                SetForegroundWindow(win);
                lastTouch=now;dark=false;
                InvalidateRect(win,NULL,FALSE);
            }
        }
        reopenStream=false;videoStop=0;videoClosing=false;videoHoldUntil=now+800000;
        SecureZeroMemory(&transfer.request,sizeof(transfer.request));
        return;
    }
    if(!view.online || !running || !videoAccessible || cancel)return;
    if(HOST){
        if(role!=GAMING)return;
        if(videoPrompt){
            if(now>promptDeadline || remote.request!=previousRequest || !goodRequest(remote))denyShare();
            return;
        }
        if(goodRequest(remote) && remote.request!=previousRequest){
            previousRequest=remote.request;
            if(videoAllowed)beginWorker(remote);
            else{
                InterlockedExchange(&videoPrompt,1);
                EnterCriticalSection(&guard);
                videoOut=(VideoWire){.request=remote.request,.phase=VR_ALLOW};
                LeaveCriticalSection(&guard);
                promptDeadline=now+90000000;liveSince=0;
                ShowWindow(win,SW_RESTORE);SetForegroundWindow(win);FlashWindow(win,TRUE);
                InvalidateRect(win,NULL,FALSE);
            }
        }else if(!remote.request){
            if(videoSnapshot(true).request)clearOffer();
            if((remote.flags&MONITOR_INFO) && now>=refreshScreens){
                previewScreens();refreshScreens=now+1200000;
            }else if(!(remote.flags&MONITOR_INFO) && refreshScreens){
                refreshScreens=0;clearOffer();
            }
        }
    }else{
        if(page==VIDEO_VIEW && now>=localRead && !down){
            localRead=now+1200000;refreshPanelSize();
        }
        if(recovery.due){
            bool ready=remote.protocol==STREAM_PROTOCOL && !remote.request;
            if(recoveryStep(&recovery,now,ready,focused && !down && !IsIconic(win))){
                togglePage(VIDEO_VIEW);
                launchVideo();
                return;
            }
        }
        EnterCriticalSection(&guard);
        videoOut.flags=page==VIDEO_VIEW?MONITOR_INFO:0;
        LeaveCriticalSection(&guard);
    }
}
static bool videoAction(int id){
    if(HOST && id==VIDEO_REVOKE){revokeShare();return true;}
    if(videoPrompt){
        if(id==VIDEO_ALLOW || id==VIDEO_DENY)videoConsent(id==VIDEO_ALLOW);
        return true;
    }
    if(videoTask){
        if(id==VIDEO_CANCEL || id==VIDEO_TILE || id==PAGE_BACK){
            videoLocalError=0;reopenStream=false;cancelStream();
        }
        if(id==VIDEO_RESUME && videoPID)EnumWindows(focusPlayer,(LPARAM)videoPID);
        return true;
    }
    if(HOST)return false;
    if(id==VIDEO_CANCEL && recovery.due){
        recovery=(Recovery){0};videoLocalError=0;goPage(TAB_PAD);return true;
    }
    if(id==VIDEO_START && recovery.due){
        recovery.due=clockUs();recovery.seconds=0;
        return true;
    }
    if(id==VIDEO_TILE || id==VIDEO_VIEW || id==VIDEO_START)recovery=(Recovery){0};
    if(id==VIDEO_TILE || id==VIDEO_VIEW){
        originalOnce=false;videoLocalError=0;hdrChoice=hostChoice=COLOR_AUTO;refreshPanelSize();
        togglePage(VIDEO_VIEW);
        // Even trusted devices preview both displays before an explicit launch.
        EnterCriticalSection(&guard);
        videoOut.flags=page==VIDEO_VIEW?MONITOR_INFO:0;
        LeaveCriticalSection(&guard);
        return true;
    }
    if(page!=VIDEO_VIEW)return false;
    if(id==VIDEO_START){
        if(clockUs()<videoHoldUntil || videoSnapshot(false).request){videoLocalError=RE_BUSY;return true;}
        VideoWire target=videoSnapshot(false);
        if(target.protocol==STREAM_PROTOCOL){
            originalOnce=false;refreshPanelSize();
            int selected=previewIndex(target,selectedScreen);
            if(selectedScreen && selected<0){videoLocalError=RE_SCREEN;return true;}
            sessionSource=selected>=0?selected+1:0;
            launchVideo();
        }
        return true;
    }
    if(id>=VIDEO_LOW && id<=VIDEO_FAST){
        preset=id-VIDEO_LOW;remember(L"VideoQuality",preset);return true;
    }
    if(id==VIDEO_SCREEN){
        unsigned n=videoSnapshot(false).count;
        selectedScreen=n && selectedScreen<(int)n?selectedScreen+1:0;hostChoice=COLOR_AUTO;
        remember(profile?L"Screen2":L"Screen1",selectedScreen);
        return true;
    }
    if(id==VIDEO_COLOR){
        if(panelHdrKnown && panelHdrCapable)hdrChoice=toggleHdr(hdrChoice,panelHDR);
        return true;
    }
    if(id==VIDEO_HOST_COLOR){
        VideoWire target=videoSnapshot(false);
        int index=previewIndex(target,selectedScreen);
        unsigned flags=previewColor(target,index);
        if((flags&(PREVIEW_KNOWN|PREVIEW_CAP))==(PREVIEW_KNOWN|PREVIEW_CAP)){
            hostChoice=toggleHdr(hostChoice,!!(flags&PREVIEW_HDR));
            // Bind an explicit user change to the screen that was previewed.
            if(!selectedScreen)selectedScreen=index+1;
        }
        return true;
    }
    if(id==VIDEO_HIDE_PANEL){hidePanel=!hidePanel;remember(L"ExternalOnly",hidePanel);return true;}
    if(id==VIDEO_FIT){
        matchPanel=!matchPanel;remember(L"FollowAlly",matchPanel);return true;
    }
    if(id==VIDEO_STATS){
        viewerStats=!viewerStats;remember(L"StreamStats",viewerStats);return true;
    }
    if(id==VIDEO_AUDIO){
        mirrorSound=!mirrorSound;remember(L"SoundTV",mirrorSound);return true;
    }
    return false;
}
