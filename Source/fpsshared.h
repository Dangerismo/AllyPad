#ifndef ALLYPAD_FPSSHARED_H
#define ALLYPAD_FPSSHARED_H
#include "fpsgraph.h"
typedef struct { volatile LONG stop,state,fps,revision; Graph graph; } PMShared;
static void meterName(wchar_t *out,DWORD pid,DWORD a,DWORD b,DWORD c){
    swprintf(out,96,L"Local\\AllyPad.FPS.%lu.%08lX%08lX%08lX",pid,a,b,c);
}
#endif
