#ifndef ALLYPAD_CHARTS_H
#define ALLYPAD_CHARTS_H
static void graphNumber(int i,const wchar_t *title,double value,bool ms,unsigned color){
    wchar_t t[48]=L"—";
    if(value>0){
        swprintf(t,48,ms?L"%.1f ms":L"%.1f",value);
        localDecimal(t);
    }
    metric(i,title,t,color,-1);
}
static void graphGrid(int top,int bottom,unsigned limit,bool time){
    wchar_t tmp[32];
    for(int i=0;i<3;i++){
        int y=top+(bottom-top)*i/2;
        box(112,y,1116,1,0,i==2?EDGE:KEY);
        swprintf(tmp,32,time?L"%u ms":L"%u",limit*(2-i)/2);
        label(21,y-15,80,30,17,500,DIM,2,tmp);
    }
    for(int i=0;i<=6;i++)box(112+i*186,top,1,bottom-top,0,KEY);
}
static void graphChart(const Graph *g){
    const GraphSummary *s=&g->summary;
    wchar_t txt[48];
    unsigned ceiling=30,ms=20;
    for(int i=0;i<GRAPH_BINS;i++){
        unsigned rate=g->samples[i].rate;
        unsigned needed=rate+rate/12+1;
        if(needed>ceiling)ceiling=(needed+9)/10*10;
    }
    if(s->peak10>200)ms=(s->peak10+99)/100*10;
    graphGrid(232,350,ceiling,false);graphGrid(426,551,ms,true);
    if(s->low10){
        int y=350-118*min((unsigned)s->low10,ceiling*10)/(ceiling*10);
        for(int x=112;x<1220;x+=20)box(x,y,10,2,0,RGB(193,142,83));
    }
    int xs[GRAPH_BINS],ys[GRAPH_BINS],n=0;
    for(int i=0;i<=GRAPH_BINS;i++){
        GraphPoint p=i==GRAPH_BINS?(GraphPoint){0}:g->samples[(s->slot%GRAPH_BINS+1+i)%GRAPH_BINS];
        if(!p.rate){
            if(n>1)lineSeries(xs,ys,n,3,JADE);
            if(n==1)box(xs[0]-2,ys[0]-2,5,5,2,JADE);
            if(n && i==GRAPH_BINS)box(xs[n-1]-5,ys[n-1]-5,11,11,5,JADE);
            n=0;continue;
        }
        int x=112+1116*(2*i+1)/(2*GRAPH_BINS);
        int y=350-(p.rate*118+ceiling/2)/ceiling;
        xs[n]=x;ys[n++]=y;
        int h=(int)((unsigned)p.peak10*125/(10*ms));
        if(h>125)h=125;
        if(h<1)h=1;
        bool spike=s->avg10 && (uint64_t)p.peak10*s->avg10>=180000;
        box(x-3,551-h,7,h,0,spike?WARN:RGB(91,156,221));
    }
    for(int i=0;i<=6;i++){
        if(i==6)wcscpy(txt,tr(AP_GraphNow));
        else swprintf(txt,48,L"−%d s",30-5*i);
        label(112+i*186-41,560,82,32,18,500,DIM,1,txt);
    }
}
static void explainFPS(Status v){
    const Graph *g=&v.graph;
    GraphSummary s=g->summary;
    const bool live=v.pmState==FPS_READY && v.fps>0 && v.graphOK && s.frames && !v.touchOnly;
    if(!live)s=(GraphSummary){0};
    wchar_t str[120];
    fpsTile(&v);
    graphNumber(1,tr(AP_GraphAvg),s.avg10/10.,false,WHITE);
    graphNumber(2,appEnglish?L"1% LOW":L"1 % LOW",s.low10/10.,false,WARN);
    graphNumber(3,appEnglish?L"0.1% LOW":L"0,1 % LOW",s.tail10/10.,false,WARN);
    graphNumber(4,tr(AP_GraphTime),s.avg10?10000./s.avg10:0,true,ICE);
    graphNumber(5,tr(AP_GraphPeak),s.peak10/10.,true,WHITE);
    button(PAGE_BACK,1092,78,170,74,tr(AP_Back),2);
    box(18,164,1244,446,19,PLATE);
    compactButton(FPS_HELP,1065,174,175,46,fpsHelp?tr(AP_GraphCurve):tr(AP_GraphInfo),fpsHelp,20);
    if(fpsHelp){
        label(42,176,969,44,25,650,JADE,0,tr(AP_AppFPS));
        const TextId lines[]={AP_GraphSource,AP_GraphSlow,AP_GraphSample,AP_GraphPeakHint,AP_FGLimits,AP_DisableFG,AP_GraphNetwork};
        for(int i=0;i<COUNT(lines);i++)
            label(42,235+51*i,1196,47,21,500,i==5?WARN:i==6?ICE:WHITE,0,tr(lines[i]));
        return;
    }
    // A second tap at the location of Options > FPS also returns.
    if(fromOptions())zone(646,383,303,73,FPS_DETAILS);
    if(!live){
        const wchar_t *state=v.touchOnly?tr(AP_RemoteNoFPS):
            v.pmState==FPS_OFF?tr(AP_EnableFPS):v.pmState==FPS_GRANT?tr(AP_ApproveFPS):
            v.pmState==FPS_ERROR?tr(AP_FailedFPS):v.pmState==FPS_START?tr(AP_LaunchingPM):
            !v.graphOK?tr(AP_GraphUpgrade):!v.fps?tr(AP_FocusGame):tr(AP_GraphWaiting);
        label(42,176,969,44,25,650,JADE,0,tr(AP_AppFPS));
        label(46,275,1188,84,26,600,WHITE,1,state);
        label(46,396,1188,52,21,500,DIM,1,tr(AP_GraphSource));
        label(46,452,1188,52,21,500,DIM,1,tr(AP_GraphSample));
        return;
    }
    box(42,192,25,4,0,JADE);
    label(80,173,170,43,23,650,WHITE,0,tr(AP_GraphFps));
    if(s.low10){
        box(253,192,9,3,0,WARN);box(269,192,9,3,0,WARN);
        label(291,174,345,42,19,600,WARN,0,appEnglish?L"1% low":L"1 % Low");
    }
    swprintf(str,120,tr(AP_GraphStats),(unsigned)s.frames,s.duration10/10.);localDecimal(str);
    label(638,174,398,42,20,500,DIM,2,str);
    box(42,390,25,4,0,ICE);label(80,369,170,44,23,650,WHITE,0,L"Frametime");
    label(253,370,480,42,19,500,DIM,0,tr(AP_GraphInterval));
    swprintf(str,120,L"%ls %.1f ms    ·    %d/s",v.link.measured?L"Ping":L"Echo",v.rtt,v.hz);localDecimal(str);
    label(744,370,482,42,19,500,ICE,2,str);
    graphChart(g);
}
#endif
