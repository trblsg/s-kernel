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
 struct s9_p1543_wake retained=w;
 w.sum[W_FRAMES]=999;w.gen=99;
 assert(retained.sum[W_FRAMES]==2 && retained.partial==2 && retained.gen!=w.gen);
 memset(&w,0,sizeof(w));memset(end,0,sizeof(end));w.first=100;w.until=16000;w.frame_live=1;
 end[W_FRAMES]=1;end[W_COMPARE_BYTES]=8192;end[W_COMPARE_N]=1;end[W_EQUAL]=1;w.extra[W_MODE1]=1;
 assert(s9_p1543_accumulate(&w,end,200)&&w.sum[W_COMPARE_BYTES]==8192&&w.sum[W_MODE1]==1);
 memset(&w,0,sizeof(w));memset(end,0,sizeof(end));w.first=100;w.until=16000;w.frame_live=1;
 struct s9_p1544_surface *s=s9_p1544_surface_slot(w.frame_surfaces,125,341,0x10501,8192);
 assert(s);s->hash_n=1;s->hash_bytes=8192;s->same=1;
 assert(s9_p1543_accumulate(&w,end,201)&&w.surfaces[0].hash_bytes==8192);
 memset(w.frame_surfaces,0,sizeof(w.frame_surfaces));w.frame_live=1;
 s=s9_p1544_surface_slot(w.frame_surfaces,125,341,0x10501,8192);s->compare_n=1;s->compare_bytes=8192;
 assert(s9_p1543_accumulate(&w,end,202)&&w.surfaces[0].hash_n==1&&w.surfaces[0].compare_n==1);
 w.frame_live=1;assert(!s9_p1543_accumulate(&w,end,16001)&&w.surfaces[0].compare_n==1);
 puts("PASS P1544 completed frame deltas, independent copy, exact mode, per-surface accumulation and crossing boundary");return 0;
}
