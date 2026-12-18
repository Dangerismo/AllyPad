#include "pacing.h"
typedef struct {
    SOCKET s,listener;
    SOCKADDR_IN peer;
    bool bt,hasPeer;
    int used,offset;
    Frame part,pending;
} Transport;
static bool stopping(void){return cancel!=0;}
static bool fail(Status *u,TextId msg,int err){
    u->error=msg;u->errorCode=err;return false;
}
static bool nonblock(SOCKET sock){ u_long on=1; return !ioctlsocket(sock,FIONBIO,&on); }
static bool setup(Transport *t, Status *u) {
    t->bt=config.bluetooth;
    if(!t->bt) {
        t->s=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
        if(t->s==INVALID_SOCKET) return fail(u,AP_NoUDP,WSAGetLastError());
        SOCKADDR_IN ip={0};
        ip.sin_family=AF_INET; ip.sin_addr.s_addr=htonl(config.ip); ip.sin_port=htons(PORT);
        if(HOST) {
            BOOL exclusive=TRUE;
            setsockopt(t->s,SOL_SOCKET,SO_EXCLUSIVEADDRUSE,(char*)&exclusive,sizeof(exclusive));
            if(bind(t->s,(SOCKADDR*)&ip,sizeof(ip))) return fail(u,AP_PortInUse,WSAGetLastError());
        } else {
            t->peer=ip; t->hasPeer=true;
            if(connect(t->s,(SOCKADDR*)&ip,sizeof(ip))) return fail(u,AP_AddressError,WSAGetLastError());
        }
        if(!nonblock(t->s)) return fail(u,AP_UDPError,WSAGetLastError());
        return true;
    }
    SOCKET s=socket(AF_BTH,SOCK_STREAM,BTHPROTO_RFCOMM);
    t->s=s;
    if(s==INVALID_SOCKET) return fail(u,AP_NoBluetooth,WSAGetLastError());
    ULONG on=TRUE;
    if(setsockopt(s,SOL_RFCOMM,SO_BTH_AUTHENTICATE,(const char*)&on,sizeof(on)))
        return fail(u,AP_NoBluetoothAuth,WSAGetLastError());
    SOCKADDR_BTH b={0}; b.addressFamily=AF_BTH;
    {
        b.btAddr=config.address; b.port=0;b.serviceClassId=serviceID;
        if(!nonblock(s)) return fail(u,AP_BluetoothError,WSAGetLastError());
        if(connect(s,(SOCKADDR*)&b,sizeof(b))==SOCKET_ERROR) {
            int e=WSAGetLastError();
            if(e!=WSAEWOULDBLOCK && e!=WSAEINPROGRESS) return fail(u,AP_BluetoothFailed,e);
            uint64_t end=clockUs()+12000000;
            for(;;){
                if(stopping()) return false;
                if(clockUs()>=end) return fail(u,AP_BluetoothTimeout,0);
                fd_set w,err; FD_ZERO(&w); FD_ZERO(&err); FD_SET(s,&w); FD_SET(s,&err);
                struct timeval tv={0,50000};
                int n=select(0,NULL,&w,&err,&tv);
                if(n<0 || FD_ISSET(s,&err)) return fail(u,AP_BluetoothUnavailable,0);
                if(n>0 && FD_ISSET(s,&w)) break;
            }
        }
    }
    t->hasPeer=true;
    if(!nonblock(t->s)) return fail(u,AP_BluetoothError,WSAGetLastError());
    return true;
}
static bool flushFrame(Transport *t) {
    if(!t->offset) return true;
    int n=send(t->s,((char*)&t->pending)+(sizeof(Frame)-t->offset),t->offset,0);
    if(n==SOCKET_ERROR) return WSAGetLastError()==WSAEWOULDBLOCK;
    if(n==0) return false;
    t->offset-=n; return true;
}
static bool sendFrame(Transport *t,const Frame *p) {
    if(!t->hasPeer) return true;
    if(t->bt){
        if(t->offset && !flushFrame(t)) return false;
        if(t->offset) return true; // do not queue stale gamepad states
        t->pending=*p; t->offset=sizeof(Frame); return flushFrame(t);
    }
    int n=HOST?sendto(t->s,(const char*)p,sizeof(*p),0,(SOCKADDR*)&t->peer,sizeof(t->peer)):
        send(t->s,(const char*)p,sizeof(*p),0);
    if(n==sizeof(*p)) return true;
    int e=WSAGetLastError();
    return e==WSAEWOULDBLOCK||e==WSAENOBUFS||e==WSAECONNRESET;
}
// 1 frame, 0 no data, -1 disconnected, 2 ignore. Read a full frame on RFCOMM.
static int receive(Transport *t,Frame *in,SOCKADDR_IN *from) {
    if(t->bt){
        int n=recv(t->s,((char*)&t->part)+t->used,(int)sizeof(Frame)-t->used,0);
        if(n==SOCKET_ERROR) return WSAGetLastError()==WSAEWOULDBLOCK?0:-1;
        if(!n) return -1;
        t->used+=n; if(t->used<(int)sizeof(Frame)) return 2;
        *in=t->part; t->used=0; return 1;
    }
    int len=sizeof(*from);
    if(!HOST) *from=t->peer;
    int n=HOST?recvfrom(t->s,(char*)in,sizeof(*in),0,(SOCKADDR*)from,&len):
        recv(t->s,(char*)in,sizeof(*in),0);
    if(n==SOCKET_ERROR){
        int e=WSAGetLastError();
        if(e==WSAEWOULDBLOCK || e==WSAECONNRESET) return 0;
        return e==WSAEMSGSIZE?2:-1;
    }
    if(!local4(ntohl(from->sin_addr.s_addr))) return 2;
    if(HOST && n==sizeof(Beacon) && !t->hasPeer){answerSearch(t->s,from,in);return 2;}
    if(n!=sizeof(Frame))return 2;
    if(t->hasPeer && (from->sin_addr.s_addr!=t->peer.sin_addr.s_addr || from->sin_port!=t->peer.sin_port)) return 2;
    return 1;
}
static void resetInput(void) {
    if(HOST){
        finishFn();finishSwitch();InterlockedExchange(&wantFocus,0);
        if(role==GAMING)submit((Pad){0});
        InterlockedExchange(&motors,0);apply((Diff){0});
    }
    else {EnterCriticalSection(&guard);localFn=0;LeaveCriticalSection(&guard);vibrate(0,0);}
}
static DWORD WINAPI run(void *unused) {
    (void)unused;
    Status u={0}; Transport t={.s=INVALID_SOCKET,.listener=INVALID_SOCKET};
    Session session={0}; Data remote={0}; Touch prev={0};
    bool asleep=false,desk=false;
    ExitChord chord={0};VideoWire videoIncoming={0};
    Link link={0};RxClock arrivals={0};
    unsigned targetHz=250;
    Mapper mapper={0};uint64_t testEnd=0;
    bool trusted=paired(),remembered=false;
    uint32_t delivered=0;uint64_t blockUntil=0,btCheck=0;
    bool receiving=false,wasLive=false,gotData=false;
    uint64_t started=clockUs(),valid=0,heard=0,nextSend=0,nextHello=0,nextDraw=0,countStart=0;
    int count=0,speed=0;unsigned graphPart=0;
    timeBeginPeriod(1);
    PadPace pace=pacingBegin(HOST);
    if(!begin(&session)){fail(&u,AP_CryptoUnavailable,0); goto finish;}
    if(!setup(&t,&u)) goto finish;
    if(!HOST && !t.bt)pacingWatch(&pace,t.s);
    targetHz=t.bt?125:250;
    if(HOST){refreshWake();publishRadio();}
    u.ready=1; u.bt=t.bt; u.volume=255;
    started=clockUs(); countStart=started;
    while(!stopping()){
        uint64_t now=clockUs();
        if(HOST && switchDeadline && now>=switchDeadline)finishSwitch();
        // Keep retrying a failed key-up even when the stream has gone idle.
        if(HOST && !syncFn(receiving && (remote.mode&FN_LINK)?remote.fnHeld:0,now))blockUntil=now+2400000;
        if(HOST && !t.hasPeer && !t.bt && now>=btCheck){
            btCheck=now+80000;
            SOCKET pairedSocket=acceptPaired();
            if(pairedSocket!=INVALID_SOCKET){
                closesocket(t.s);t.s=pairedSocket; t.bt=true; t.hasPeer=true; u.bt=true; started=now;
            }
        }
        if(!gotData && t.hasPeer && !session.key && now>=nextHello){
            if(!sendFrame(&t,&session.hello)) goto lost;
            nextHello=now+180000;
        }
        if(t.bt && !flushFrame(&t)) goto lost;
        for(int i=0;i<32;i++){
            Frame in={0}; SOCKADDR_IN from={0};
            int r=receive(&t,&in,&from);
            if(!r) break;
            if(r<0) goto lost;
            if(r==2) continue;
            if(in.id==HELLO && !session.key){
                if(!agreeWith(&session,&in,HOST,trusted?pair.secret:NULL)) continue;
                if(!t.bt && HOST) {t.hasPeer=true; t.peer=from;}
                now=started=clockUs(); u.code=session.code; nextHello=0;
                continue;
            }
            uint64_t arrived=clockUs();
            Data read={0};
            if(!cryptData(&session,&in,&read,false,HOST)) continue;
            if(read.flags&LEAVE){u.ready=2;goto lost;}
            bool reports=!t.bt && !!(read.mode&CAP_LINK);
            uint32_t dwell=UINT32_MAX;
            if(reports){
                if(HOST)linkReceive(&arrivals,in.seq,arrived);
                else dwell=linkUnpack(&read);
            }
            videoIncoming=readVideo(&read);
            remote=read; heard=now=clockUs(); count++;
            if(!gotData){
                nextSend=0; gotData=true;
                if(trusted)InterlockedExchange(&confirm,1);
            }
            if(fresh(now,read.echo)){
                if(!HOST && confirm && (read.flags&APPROVE)){
                    linkSample(&link,&read,in.seq,arrived,dwell,reports);
                    u.rtt=reports && link.rtt>0?link.rtt:link.raw;
                }
                valid=now;
            } else valid=0;
            bool use=!videoPrompt && active(now,valid,confirm!=0,read.flags) && (read.flags&FOCUSED);
            if(HOST && use && read.power==1 && !asleep){
                asleep=true;resetInput();receiving=false;InterlockedExchange(&suspendRequest,1);
            }
            if(HOST && read.power==0 && suspendError)asleep=false;
            if(HOST && use && !asleep) {
                bool nextDesk=role==CONTROL || (read.mode&DESKTOP_MODE);
                if(nextDesk!=desk){finishFn();finishSwitch();InterlockedExchange(&motors,0);desk=nextDesk;}
                InterlockedExchange(&wantFocus,!!(read.mode&REQUEST_TEXT));
                if(role==GAMING)submit(desk?(Pad){0}:read.pad);
                Diff step=delta(prev,read.touch,!receiving);
                if(step.hold || step.actions[CLICK] || step.actions[RIGHT] || step.wheel)finishSwitch();
                apply(step);
                if(!takeKeys(&delivered,read.keys,emitKey))blockUntil=now+2400000;
                if(!syncFn((read.mode&FN_LINK)?read.fnHeld:0,now))blockUntil=now+2400000;
                prev=read.touch; receiving=true;
            }
            if(HOST && !use && receiving){resetInput(); receiving=false;}
            if(!HOST && confirm && (read.flags&APPROVE)){
                EnterCriticalSection(&guard);ackKeys(&keys,read.keys.base);LeaveCriticalSection(&guard);
                u.graphOK=!!(read.mode&GRAPH_MODE);
                receiveGraph(&u.graph,&read);
            }
        }
        now=clockUs();
        if(!trusted && gotData && !remembered && now-started>90000000ULL)goto lost;
        if((!HOST || t.bt || session.key) && now-(heard?heard:started)> (gotData?2600000ULL:trusted && !t.bt?3200000ULL:10000000ULL)) {
            fail(&u,gotData?AP_SignalLost:AP_NoAnswer,0); break;
        }
        if(!gotData && t.hasPeer && now>=nextHello) {
            if(!sendFrame(&t,&session.hello)) goto lost;
            nextHello=now+180000;
        }
        // Resend the host public key if the first response was lost.
        if(HOST && gotData && !remote.echo && now>=nextHello){
            if(!sendFrame(&t,&session.hello)) goto lost;
            nextHello=now+180000;
        }
        bool live=active(now,valid,confirm!=0,remote.flags);
        if(!live && (wasLive||receiving)){
            resetInput(); receiving=false;
            memset(&link,0,sizeof(link));arrivals=(RxClock){0};
            u.link=(LinkView){0};u.rtt=0;targetHz=t.bt?125:250;
            EnterCriticalSection(&guard);ackKeys(&keys,keys.sent);LeaveCriticalSection(&guard);
        }
        if(live && !remembered){
            remembered=true;
            bool update=!trusted;
            EnterCriticalSection(&guard);
            if(!trusted) {
                memcpy(pair.secret,session.bond,32);pair.version=PAIR_FORMAT;
            }
            if(remote.radio && remote.radio!=pair.radio){
                pair.radio=remote.radio; update=true;
            }
            if(!HOST && validMac(remote.wake.mac[0]) && memcmp(&pair.wake,&remote.wake,sizeof(pair.wake))){
                pair.wake=remote.wake;update=true;
            }
            if(!HOST && !t.bt && pair.ip!=config.ip){pair.ip=config.ip;update=true;}
            if(remote.name[0] && memcmp(pair.name,remote.name,sizeof(pair.name))){
                memcpy(pair.name,remote.name,sizeof(pair.name));pair.name[31]=0;update=true;
            }
            LeaveCriticalSection(&guard);
            if(update)InterlockedExchange(&savedOK,savePair());
            if(HOST)publishRadio();
        }
        if(!HOST && live && remembered && validMac(remote.wake.mac[0]) && memcmp(&pair.wake,&remote.wake,sizeof(pair.wake))){
            pair.wake=remote.wake;InterlockedExchange(&savedOK,savePair());
        }
        if(live && !wasLive){
            // Begin immediately, excluding the slower discovery and pairing
            // phase from the receive rate displayed to the player.
            nextSend=0;countStart=now;count=0;speed=0;
        }
        wasLive=live;
        if(now-countStart>=500000){
            speed=(int)((uint64_t)count*1000000/(now-countStart)); count=0; countStart=now;
        }
        if(session.key && now>=nextSend){
            int motorLarge=0,motorSmall=0;
            Data out={0};out.echo=remote.stamp;
            if(!t.bt)out.mode|=CAP_LINK;
            if(confirm) {
                out.flags|=APPROVE;
                memcpy(out.name,machine,sizeof(out.name));out.radio=radio;
            }
            if(HOST){
                if(confirm){
                    EnterCriticalSection(&guard);out.wake=adapters;LeaveCriticalSection(&guard);
                }
                out.power=(uint8_t)(suspendError?2:asleep?1:0);
                out.mode|=FN_LINK;out.keys.base=delivered;out.blocked=now<blockUntil;
                if(btServer!=INVALID_SOCKET)out.flags|=64;
                if(role==CONTROL)out.flags|=128;
                out.volume=(uint8_t)currentVolume;out.muted=(uint8_t)!!soundMute;
                if(virtualReady) out.flags|=VIRTUAL;
                if(vg.notifications) out.flags|=RUMBLE;
                if(live){
                    LONG v=desk?0:motors;
                    out.info.textFocus=!!(wantFocus && editFocus);
                    out.info.closeState=closeResponse(now);
                    if(role==GAMING){out.info.fps=(uint16_t)measuredFPS;out.info.pmState=(uint8_t)meterState;}
                    if(desk)out.mode|=DESKTOP_MODE;
                    out.large=(BYTE)v; out.small=(BYTE)(v>>8); out.hz=(uint16_t)speed;
                    bool graph=role==GAMING && (remote.mode&GRAPH_MODE);
                    GraphReply reply={0};
                    EnterCriticalSection(&guard); out.stats=readings;
                    if(graph)reply=graphReply(&meterGraph,graphPart++);
                    if(role==GAMING)writeVideo(&out,videoOut);
                    LeaveCriticalSection(&guard);
                    if(graph)packGraph(&out,reply);
                }
            }else{
                Pad p={0};
                u.found=pollPad(&p,now);
                desk=desktopMode || (remote.flags&128);
                bool watching=streamingFocus(),inControl=focused || watching;
                bool boost=live && inControl && !desk && u.found && (remote.mode&CAP_LINK) && (remote.flags&VIRTUAL);
                targetHz=rateSend(&link.rate,now,boost,t.bt);
                if(videoPID && u.found){
                    if(takeExitChord(&chord,&p,now))InterlockedExchange(&videoStop,1);
                }else if(chord.armed && u.found){
                    takeExitChord(&chord,&p,now);
                }else chord=(ExitChord){0};
                if(live){
                    EnterCriticalSection(&guard);writeVideo(&out,videoOut);LeaveCriticalSection(&guard);
                }
                if(live && inControl) {
                    out.flags|=FOCUSED;out.mode|=GRAPH_MODE;
                    if(u.found)out.flags|=FOUND;
                    if(desk)out.mode|=DESKTOP_MODE;
                    if(autoKeyboard)out.mode|=REQUEST_TEXT;
                    if(!u.found)mapper=(Mapper){0};
                    else if(!desk)out.pad=gamepadSample(&mapper,p,now);
                    EnterCriticalSection(&guard);
                    if(u.found && desk && mapDesktop(&mapper,p,true,now,gain,&touch,&keys))InterlockedExchange(&toggleKeys,1);
                    out.touch=touch;out.touch.hold|=mapper.hold;
                    if(remote.mode&FN_LINK){out.mode|=FN_LINK;out.fnHeld=localFn;}
                    out.keys=peekKeys(&keys);out.power=now<sendSleepUntil;
                    LeaveCriticalSection(&guard);
                } else {mapper=(Mapper){0};testEnd=0;}
                if(testVibration){
                    InterlockedExchange(&testVibration,0);
                    if(live && inControl && u.found)testEnd=now+440000;
                }
                bool rumble=live && inControl && !desk && haptics && u.found && !(remote.mode&DESKTOP_MODE);
                if(testEnd>now && live && inControl && u.found){
                    motorLarge=testEnd-now>220000?130:0;
                    motorSmall=testEnd-now>220000?0:160;
                }else if(rumble){motorLarge=remote.large;motorSmall=remote.small;}
                u.pad=p;
            }
            out.stamp=clockUs();
            if(HOST && !t.bt && (remote.mode&CAP_LINK))linkReply(&out,&arrivals);
            Frame encrypted;
            if(!cryptData(&session,&encrypted,&out,true,HOST) || !sendFrame(&t,&encrypted)) goto lost;
            // Dispatch the sampled state before a possibly blocking XInput
            // vibration update on the handheld.
            if(!HOST)vibrate(motorLarge,motorSmall);
            int interval=live?(HOST?(t.bt?32000:20000):(int)(1000000/targetHz)):40000;
            nextSend=(nextSend+interval>now && nextSend+interval<=now+interval)?nextSend+interval:now+interval;
        }
        if(now>=nextDraw) {
            u.closeState=HOST?closeResponse(now):remote.info.closeState;
            u.desktop=desk;u.textFocus=!HOST && !!remote.info.textFocus;
            u.fps=HOST?measuredFPS:remote.info.fps;u.pmState=HOST?meterState:remote.info.pmState;
            u.otherOK=!!(remote.flags&APPROVE);
            u.online=live;u.video=live?videoIncoming:(VideoWire){0};
            if(live) u.phase=LIVE; else if(!trusted && gotData && u.phase!=LIVE) u.phase=COMPARE;
            u.volume=HOST?currentVolume:remote.volume;u.muted=HOST?soundMute:remote.muted;
            u.power=remote.power;u.touchOnly=HOST?role==CONTROL:!!(remote.flags&128);u.blocked=remote.blocked;u.radioOK=HOST?btServer!=INVALID_SOCKET:!!(remote.flags&64);
            if(HOST){u.found=!!(remote.flags&FOUND); u.pad=live?remote.pad:(Pad){0};}
            u.padOK=HOST?virtualReady:!!(remote.flags&VIRTUAL);
            u.rumble=HOST?vg.notifications:!!(remote.flags&RUMBLE);
            u.fg=HOST?!!(remote.flags&FOCUSED):focused;
            u.fnOK=!HOST && live && !!(remote.mode&FN_LINK);
            u.hz=HOST?speed:remote.hz;
            if(!HOST && live)linkView(&link,&u.link,now,targetHz,!t.bt && (remote.mode&CAP_LINK));
            EnterCriticalSection(&guard);
            u.stats=HOST?readings:remote.stats; shown=u;
            LeaveCriticalSection(&guard);
            nextDraw=now+30000;
        }
        if(HOST && !t.bt){
            // Wake on datagram arrival even when Windows throttles a hidden window.
            fd_set rd; FD_ZERO(&rd); FD_SET(t.s,&rd);
            struct timeval wait={0,session.key?4500:30000};
            if(select((int)t.s+1,&rd,NULL,NULL,&wait)<0) goto lost;
        } else pacingWait(&pace,nextSend,live);
    }
    if(session.key) {
        for(int i=0;i<3;i++){
            Data bye={.flags=LEAVE}; Frame out;
            if(cryptData(&session,&out,&bye,true,HOST)) sendFrame(&t,&out);
        }
    }
    goto finish;
lost:
    fail(&u,AP_Disconnected,0);
finish:
    resetInput(); dispose(&session);
    pacingEnd(&pace);
    if(t.s!=INVALID_SOCKET) closesocket(t.s);
    if(t.listener!=INVALID_SOCKET) closesocket(t.listener);
    EnterCriticalSection(&guard);localFn=0;shown=u;LeaveCriticalSection(&guard);
    timeEndPeriod(1); return 0;
}
