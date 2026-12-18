#ifndef ALLYPAD_LINK_PANEL_H
#define ALLYPAD_LINK_PANEL_H
static void pingTile(const Status *v,bool back){
    int x=960,y=78,w=148;
    box(x,y,w,74,13,down==LINK_DETAILS?EDGE:back?RGB(28,57,69):PLATE);
    const wchar_t *title=back?(v->link.measured?L"‹  PING":L"‹  ECHO"):
        v->bt?L"BT · ECHO   ›":tr(v->link.measured?AP_PadPing:AP_PadEcho);
    label(x+11,y+3,w-16,25,16,600,back?ICE:DIM,0,title);
    wchar_t text[48]=L"—";
    if(v->rtt>0){swprintf(text,48,L"%.1f ms",v->rtt);localDecimal(text);}
    label(x+11,y+25,w-17,40,26,650,v->rtt>20?WARN:ICE,0,text);
    zone(x,y,w,74,LINK_DETAILS);
}
static void linkMetric(int i,const wchar_t *title,double value,bool show,bool unit,unsigned color){
    int x=18+209*i;
    box(x,418,199,83,13,PLATE);
    label(x+13,422,177,28,17,600,DIM,0,title);
    wchar_t text[48]=L"—";
    if(show){
        swprintf(text,48,unit?L"%.1f ms":L"%.0f",value);localDecimal(text);
    }
    label(x+13,450,176,43,27,650,color,0,text);
}
static void linkDetails(const Status *v){
    const LinkView *m=&v->link;
    wchar_t text[100];
    unsigned color=m->phase==RATE_CHECK?ICE:m->phase==RATE_LIMITED?WARN:JADE;
    box(18,78,930,74,13,PLATE);
    box(37,108,12,12,6,color);
    if(m->target)swprintf(text,100,tr(AP_LinkRate),(unsigned)m->target);
    else wcscpy(text,L"—");
    label(62,84,203,60,26,700,color,0,text);
    label(276,84,264,60,22,600,WHITE,0,tr(m->phase==RATE_CHECK?AP_LinkCheck:
        m->phase==RATE_STEADY?AP_LinkBoost:m->phase==RATE_LIMITED?AP_LinkLimit:AP_LinkNormal));
    if(v->hz>0)swprintf(text,100,tr(AP_LinkIncoming),v->hz);
    else wcscpy(text,tr(AP_LinkReceiving));
    label(544,84,379,60,21,600,DIM,2,text);
    if(fromOptions())zone(18,80,460,48,LINK_DETAILS);
    pingTile(v,true);
    compactButton(PAGE_BACK,1117,78,145,74,tr(AP_Back),false,21);
    box(18,164,1244,243,18,PLATE);
    label(42,172,604,43,23,650,WHITE,0,tr(m->measured?AP_LinkPeaks:AP_LinkEchoPeaks));
    label(660,172,573,43,18,500,DIM,2,tr(AP_LinkTime));
    if(!m->samples)label(45,236,1192,118,23,600,DIM,1,tr(AP_LinkSettling));
    else{
        unsigned scale=m->peak<=5?5:m->peak<=10?10:m->peak<=20?20:m->peak<=50?50:m->peak<=100?100:m->peak<=150?150:250;
        for(int i=0;i<3;i++){
            int y=235+73*i;
            box(117,y,1114,1,0,EDGE);
            if(!i)swprintf(text,100,L"%u ms",scale);
            else if(i==1){swprintf(text,100,L"%g",scale*.5);localDecimal(text);}
            else wcscpy(text,L"0");
            label(29,y-15,74,31,17,500,DIM,2,text);
        }
        for(unsigned i=0;i<LINK_SLOTS;i++){
            unsigned peak=m->chart[i];if(!peak)continue;
            int x=119+(int)i*1114/LINK_SLOTS;
            int height=max(3,(int)(peak*146/(scale*1000)));
            box(x,382-height,16,height,4,peak>13500?WARN:peak>6500?ICE:JADE);
        }
    }
    bool has=m->samples!=0;
    linkMetric(0,L"Jitter",m->jitter,m->samples>1,true,ICE);
    linkMetric(1,tr(AP_LinkP95),m->p95,m->samples>=20,true,WHITE);
    linkMetric(2,tr(AP_LinkHigh),m->peak,has,true,m->peak>13.5?WARN:WHITE);
    linkMetric(3,tr(AP_LinkLostUp),m->skipped,m->capable && has,false,m->skipped?WARN:JADE);
    linkMetric(4,tr(AP_LinkLostBack),m->returns,m->capable && has,false,m->returns?WARN:JADE);
    linkMetric(5,tr(AP_LinkRaw),m->raw,m->raw>0,true,DIM);
    TextId note=v->bt?AP_LinkBT:!m->capable?AP_LinkOld:m->phase==RATE_CHECK?AP_LinkTesting:
        m->phase==RATE_OFF?AP_LinkIdle:AP_LinkDescription;
    label(28,517,1224,40,20,600,WHITE,0,tr(note));
    label(28,560,1224,37,19,500,DIM,0,tr(AP_LinkExplain));
}
#endif
