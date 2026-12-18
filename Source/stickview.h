#ifndef ALLYPAD_STICKVIEW_H
#define ALLYPAD_STICKVIEW_H
static void stickReadout(Status v){
    label(26,79,1000,59,31,650,WHITE,0,tr(AP_AnalogView));
    button(PAGE_BACK,1017,80,245,58,tr(AP_Back),2);
    for(int i=0;i<2;i++){
        int x=18+628*i, cx=x+164, cy=339;
        int ax=i?v.pad.rx:v.pad.lx,ay=i?v.pad.ry:v.pad.ly,t=i?v.pad.rt:v.pad.lt;
        unsigned tint=i?ICE:JADE;
        wchar_t tmp[64];
        box(x,151,616,390,18,PLATE);
        label(x+23,163,438,44,24,600,tint,0,i?tr(AP_RightStick):tr(AP_LeftStick));
        box(cx-118,cy-118,236,236,118,EDGE);
        box(cx-116,cy-116,232,232,116,INK);
        box(cx-60,cy-60,120,120,60,KEY);box(cx-58,cy-58,116,116,58,INK);
        box(cx-117,cy-1,235,2,0,EDGE);box(cx-1,cy-117,2,235,0,EDGE);
        int px=cx+ax*116/32768,py=cy-ay*116/32768;
        int xs[2]={cx,px},ys[2]={cy,py};
        lineSeries(xs,ys,2,3,tint);
        box(px-9,py-9,18,18,9,tint);
        if(v.pad.buttons&(i?128:64))box(px-4,py-4,8,8,4,INK);
        for(int j=0;j<2;j++){
            int y=235+101*j,val=j?ay:ax;
            label(x+324,y,36,39,23,600,DIM,0,j?L"Y":L"X");
            swprintf(tmp,64,L"%+d",val);
            label(x+363,y,219,39,31,600,WHITE,2,tmp);
            box(x+324,y+60,258,8,3,EDGE);
            int len=abs(val)*128/32768;
            if(len)box(x+453-(val<0?len:0),y+60,len,8,3,tint);
            box(x+452,y+54,2,20,0,DIM);
        }
        swprintf(tmp,64,L"%ls   %d / 255",i?L"RT":L"LT",t);
        label(x+24,472,191,45,21,600,WHITE,0,tmp);
        box(x+215,490,373,10,5,EDGE);
        if(t)box(x+215,490,373*t/255,10,5,tint);
    }
    label(24,552,1232,52,22,600,!v.found?WARN:ICE,1,
          !v.found?tr(AP_PadMissing):desktopMode||v.touchOnly?tr(AP_StickDesktop):tr(AP_StickDirect));
    if(fromOptions())zone(960,216,302,48,STICK_VIEW);
}
#endif
