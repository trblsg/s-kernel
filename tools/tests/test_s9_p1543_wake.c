#include <assert.h>
#include <stdio.h>
#include "../../userland/src/s9_p1543_wake.h"
int main(void){
 struct s9_p1543_wake w={0};uint64_t end[W_N]={0};
 w.first=100;w.until=16000;w.frame_live=1;w.base[W_FRAMES]=30;end[W_FRAMES]=31;
 w.extra[W_READBACK_N]=2;w.extra[W_READBACK_BYTES]=8192;
 assert(s9_p1543_accumulate(&w,end,101));assert(w.sum[W_FRAMES]==1&&w.sum[W_READBACK_N]==2&&w.sum[W_READBACK_BYTES]==8192);
 assert(!s9_p1543_accumulate(&w,end,102)); /* no duplicate frame */
 memset(w.base,0,sizeof(w.base));memset(w.extra,0,sizeof(w.extra));memset(end,0,sizeof(end));w.frame_live=1;end[W_FRAMES]=1;end[W_G2_SKIP]=4;
 assert(s9_p1543_accumulate(&w,end,102)&&w.sum[W_FRAMES]==2&&w.sum[W_G2_SKIP]==4); /* legacy reset */
 w.frame_live=1;w.base[W_FRAMES]=3;assert(!s9_p1543_accumulate(&w,end,103)&&w.partial==1&&w.sum[W_FRAMES]==2);
 w.frame_live=1;assert(!s9_p1543_accumulate(&w,end,16001)&&w.partial==2);
 puts("PASS P1543 completed frame deltas, reset, duplicate and crossing boundary");return 0;
}
