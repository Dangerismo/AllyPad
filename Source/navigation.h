#ifndef ALLYPAD_NAVIGATION_H
#define ALLYPAD_NAVIGATION_H
// Only local views enter the history. Never replay a remote command on Back.
typedef struct { int page; bool shifted,symbols,details; } LocalView;
static LocalView trail[18];
static int depth;
static bool fromOptions(void){return depth && trail[depth-1].page==TAB_OPTIONS;}
static void goPage(int id){
    depth=0;autoOpened=false;page=id;shifted=false;symbols=false;editSlot=-1;fpsHelp=false;
}
static void backPage(void){
    if(editSlot>=0){editSlot=-1;return;}
    if(fpsHelp){fpsHelp=false;return;}
    if(!depth){goPage(TAB_PAD);return;}
    LocalView old=trail[--depth];
    page=old.page;shifted=old.shifted;symbols=old.symbols;autoOpened=false;fpsHelp=old.details;
}
static void togglePage(int id){
    if(editSlot>=0)editSlot=-1;
    if(page==id){
        fpsHelp=false;
        backPage();return;
    }
    if(depth>=COUNT(trail)){
        memmove(trail,trail+1,sizeof(trail)-sizeof(*trail));depth--;
    }
    trail[depth++]=(LocalView){page,shifted,symbols,fpsHelp};
    page=id;shifted=false;symbols=false;autoOpened=false;fpsHelp=false;
}
#endif
