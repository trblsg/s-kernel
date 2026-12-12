#ifndef HAKIOS_P1563_WINDOW_H
#define HAKIOS_P1563_WINDOW_H
#include <stdint.h>
#include <stdbool.h>
/* One boot-scoped lower-only containment experiment. Do not touch
 * LITTLE: its verified stock restore is required by the UFS guard. */
static inline unsigned p1563_big_window(unsigned existing,unsigned big,unsigned enabled,uint64_t ms){
    if(!big || !enabled || ms<325000u || ms>=365000u)return existing;
    return !existing || existing>962000u?962000u:existing;
}
/* c65 intersects both caps at late boot; the LITTLE ceiling is the
 * existing stock restore OPP, never below it on account of this policy. */
static inline unsigned p1565_dual_window(unsigned existing,unsigned big,unsigned enabled,uint64_t ms){
    if(!enabled || ms<315000u || ms>=380000u)return existing;
    unsigned cap=big?962000u:1053000u;
    return !existing || existing>cap?cap:existing;
}
/* P1566 uses the original busy window for safety, never subtracts
 * cluster maxima, and rejects unknown or inconsistent deltas. */
static inline bool p1566_fg_pct(uint64_t span,uint64_t busy,uint64_t before,uint64_t after,unsigned *fg){
    if(!span || busy>span || after<before || after-before>busy || span>UINT64_MAX/100u)return false;
    *fg=(unsigned)((busy-(after-before))*100u/span);return true;
}
/* Preserve foreground demand, with a separate bounded background contribution.
 * Restrict the trial to windows whose foreground demand is small. */
static inline unsigned p1566_rated(unsigned total,unsigned fg,unsigned cur,unsigned bg_cap,bool allow){
    if(!allow || !cur || total>100u || fg>total || fg>20u)return total;
    uint64_t limit=(uint64_t)bg_cap*60u/cur;
    unsigned bg=limit>total?total:(unsigned)limit;
    return fg>bg?fg:bg;
}
#endif
