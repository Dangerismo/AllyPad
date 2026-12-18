#ifndef ALLYPAD_KEYS_H
#define ALLYPAD_KEYS_H
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
// One whitelisted action per event. Alt+Tab repetition is timed by the receiver.
enum {
    KC_BACK=0xf000,KC_RETURN,KC_TAB,KC_ESCAPE,KC_LEFT,KC_RIGHT,KC_UP,KC_DOWN,
    KC_DELETE,KC_HOME,KC_END,KC_START,KC_SWITCH,KC_DESKTOP,KC_ALL,KC_COPY,
    KC_PASTE,KC_UNDO,KC_CUT,KC_FULLSCREEN,KC_SPACE,KC_F11,KC_PAGEUP,KC_PAGEDOWN,KC_PROJECT,KC_PLAY,KC_NEXT,KC_PREVIOUS,KC_GAMEBAR,KC_PREVTAB,KC_CLOSE,
    // Preserve all earlier wire IDs including F11 in the shortcut editor.
    KC_F1,KC_F2,KC_F3,KC_F4,KC_F5,KC_F6,KC_F7,KC_F8,KC_F9,KC_F10,KC_F12,KC_COUNT
};
static inline unsigned functionNumber(uint16_t code){
    if(code>=KC_F1 && code<=KC_F10)return 1u+code-KC_F1;
    return code==KC_F11?11u:code==KC_F12?12u:0u;
}
static inline uint16_t functionCode(unsigned number){
    if(number>=1 && number<=10)return (uint16_t)(KC_F1+number-1);
    return number==11?KC_F11:number==12?KC_F12:0;
}
// Former receivers zero this byte. Existing key IDs remain unchanged.
enum { CW_UNSUPPORTED=0,CW_READY,CW_SENT,CW_NO_TARGET,CW_SWITCHING,CW_FAILED };
enum { BATCH=8, QCAP=128 };
#pragma pack(push,1)
typedef struct { uint32_t base; uint16_t key[BATCH]; uint8_t count; } Keys;
#pragma pack(pop)
typedef struct { uint32_t ack,sent; uint16_t buf[QCAP]; } KeyQueue;
static bool allowedKey(uint16_t k){
    return (k>=32 && k<=126) || (k>=160 && k<=255) || k==0x20ac || k==0x1e9e || (k>=KC_BACK && k<KC_COUNT);
}
static bool pushKey(KeyQueue *q,uint16_t k){
    if(q->sent-q->ack>=QCAP || !allowedKey(k)) return false;
    q->buf[q->sent++%QCAP]=k;return true;
}
static void ackKeys(KeyQueue *q,uint32_t ack){
    if(ack-q->ack>q->sent-q->ack) return;
    while(q->ack!=ack) q->buf[q->ack++%QCAP]=0;
}
static Keys peekKeys(KeyQueue *q){
    Keys keys={.base=q->ack};
    while(keys.count<BATCH && keys.base+keys.count!=q->sent) {
        keys.key[keys.count]=q->buf[(keys.base+keys.count)%QCAP];keys.count++;
    }
    return keys;
}
static bool takeKeys(uint32_t *done,Keys k,bool (*emit)(uint16_t)){
    if(k.count>BATCH) return false;
    // A jumped base means the sender dropped pending keys after a loss of focus.
    if((int32_t)(k.base-*done)>0) *done=k.base;
    bool ok=true;
    for(unsigned i=0;i<k.count;i++) if(k.base+i==*done){
        if(!allowedKey(k.key[i]) || !emit(k.key[i])) ok=false;
        ++*done;
    }
    return ok;
}
#endif
