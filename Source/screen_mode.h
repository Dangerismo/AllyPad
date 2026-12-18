#ifndef ALLYPAD_SCREEN_MODE_H
#define ALLYPAD_SCREEN_MODE_H
// Never substitute an arbitrary resolution or change an unrelated display.
// Prefer the current refresh rate, then the closest non-interlaced timing.
static bool panelSize(unsigned w,unsigned h){
    return w>=640 && h>=480 && w<=7680 && h<=4320 && w>=h && w<=4*h;
}
static int modeRank(unsigned hz,unsigned current){
    if(hz==current)return 0;
    if(hz<48 || hz>1000)return 3000;
    if(current<=1 || current>1000)current=60;
    return hz<current?(int)(current-hz):(int)(1000+hz-current);
}
static bool shouldRestore(unsigned originalW,unsigned originalH,unsigned selectedW,unsigned selectedH,
                          unsigned actualW,unsigned actualH,bool sameOutput){
    return sameOutput && (originalW!=selectedW || originalH!=selectedH) &&
        selectedW==actualW && selectedH==actualH;
}
#endif
