#ifndef ALLYPAD_WAKE_H
#define ALLYPAD_WAKE_H
#include <stdint.h>
#include <string.h>
#include <stdbool.h>
typedef struct { uint8_t mac[3][6]; } WakeList;
static bool validMac(const uint8_t *m){
    const uint8_t zero[6]={0};return !(m[0]&1) && memcmp(m,zero,6);
}
static bool makeMagic(uint8_t *b,const uint8_t *m){
    if(!validMac(m))return false;
    memset(b,255,6);
    for(int i=1;i<=16;i++)memcpy(b+6*i,m,6);
    return true;
}
#endif
