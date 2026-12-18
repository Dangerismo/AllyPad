#include "core.h"
#include <assert.h>
#include <stdio.h>
int main(void){
   uint32_t v;
   assert(valid4("192.168.10.3",&v) && v==0xc0a80a03);
   assert(valid4("172.31.5.132",&v) && valid4("10.11.228.255",&v));
   const char *bad[]={"","192","172.32.0.2","172.15.0.1","1.1.1.1","127.0.0.1",
        "10...","10.3.4.256","10.2.3.4.","10.2.3.4a","10.2.3.4.5","10.3.2.0001","224.0.0.1"};
   for(size_t i=0;i<sizeof(bad)/sizeof(*bad);i++) assert(!valid4(bad[i],&v));
   assert(!fresh(1,2) && !fresh(43000,0));
   assert(active(249999+42,42,1,APPROVE));
   assert(!active(250000+42,42,1,APPROVE));
   assert(!active(110,100,0,APPROVE) && !active(110,100,1,0) && !active(110,100,1,APPROVE|LEAVE));
   Touch a={.x=1,.y=4294967294u,.actions={65535,0,1,1,1}};
   Touch b={.x=4294967292u,.y=2,.wheel=4294967295u,.actions={0,1,2,2,2},.hold=1};
   Diff d=delta(a,b,0);
   assert(d.dx==-5 && d.dy==4 && d.wheel==-1 && d.hold==1);
   for(int i=0;i<NUM_ACTIONS;i++) assert(d.actions[i]==1);
   d=delta(b,b,0); assert(!d.dx && !d.dy && !d.wheel && !d.actions[CLICK]);
   d=delta(a,b,1); assert(!d.hold && !d.actions[RIGHT] && !d.dx && !d.dy);
   assert(bounded(65536,0,2048)==2048);
   uint8_t mac[6]={2,17,34,51,68,85},magic[102];
   assert(makeMagic(magic,mac));
   for(int i=0;i<6;i++)assert(magic[i]==255);
   for(int i=1;i<=16;i++)assert(!memcmp(magic+6*i,mac,6));
   assert(!makeMagic(magic,(uint8_t[6]){0}));
   KeyQueue q={0};
   for(unsigned i=0;i<QCAP;i++)assert(pushKey(&q,'A'+(i%26)));
   assert(!pushKey(&q,'a'));assert(!pushKey(&q,1));
   assert(peekKeys(&q).count==8);ackKeys(&q,QCAP+1);assert(!q.ack);
   ackKeys(&q,8);assert(q.ack==8 && peekKeys(&q).key[0]=='I');
   ackKeys(&q,QCAP);assert(!peekKeys(&q).count);
   puts("PASS: Wake-on-LAN structure and keyboard retry queue.");
   puts("PASS: packet layout, IPv4, confirmations, disconnect, 250 ms, mouse, wheel, buttons and counter wrap.");
   return 0;
}
