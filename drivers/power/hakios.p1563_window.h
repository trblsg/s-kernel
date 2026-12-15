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
/* P1570 early cold-start heat: lower-only BIG ceiling, no LITTLE
 * floor change, no new OPP. Keep the existing late window separately. */
static inline unsigned p1570_early_cap(unsigned existing,unsigned big,unsigned enabled,uint64_t ms){
    if(!enabled || !big || ms<20000u || ms>=60000u)return existing;
    return !existing || existing>1261000u?1261000u:existing;
}
/* P1571: effective early ceiling below the observed 1066 MHz hot cap.
 * Do not raise an existing limit, touch LITTLE or change rail policy. */
static inline unsigned p1571_early_cap(unsigned existing,unsigned big,unsigned enabled,uint64_t ms){
    if(!enabled || !big || ms<15000u || ms>=65000u)return existing;
    return !existing || existing>962000u?962000u:existing;
}
/* c65 intersects both caps at late boot; the LITTLE ceiling is the
 * existing stock restore OPP, never below it on account of this policy. */
static inline unsigned p1565_dual_window(unsigned existing,unsigned big,unsigned enabled,uint64_t ms){
    if(!enabled || ms<315000u || ms>=380000u)return existing;
    unsigned cap=big?962000u:1053000u;
    return !existing || existing>cap?cap:existing;
}
/* P1572: bounded late extension matching the actual extension open
 * window, not a permanent thermal cap. Preserve stock LITTLE restore. */
static inline unsigned p1572_late_cap(unsigned existing,unsigned big,unsigned enabled,uint64_t ms){
    if(!enabled || ms<380000u || ms>=450000u)return existing;
    unsigned cap=big?962000u:1053000u;
    return !existing || existing>cap?cap:existing;
}
/* P1577: existing BIG 858 MHz OPP before the observed 339–391s
 * reactivation. Intersect the prior ceiling only, never change the
 * LITTLE stock restore or thermal policy. Half-open boot-age window. */
static inline unsigned p1577_reactivation_cap(unsigned existing,unsigned big,unsigned enabled,uint64_t ms){
    if(!enabled || !big || ms<325000u || ms>=400000u)return existing;
    return !existing || existing>858000u?858000u:existing;
}
/* P1587 bounded containment trial. Existing BIG OPP, no new voltage,
 * LITTLE floor or thermal override. Preserve any stricter ceiling. */
static inline unsigned p1587_poster_cap(unsigned existing,unsigned big,unsigned enabled,uint64_t ms){
    if(!enabled || !big || ms<325000u || ms>=400000u)return existing;
    return !existing || existing>741000u?741000u:existing;
}
/* P1566 uses the original busy window for safety, never subtracts
 * cluster maxima, and rejects unknown or inconsistent deltas. */
static inline bool p1566_fg_pct(uint64_t span,uint64_t busy,uint64_t before,uint64_t after,unsigned *fg){
    if(!span || busy>span || after<before || after-before>busy || span>UINT64_MAX/100u)return false;
    *fg=(unsigned)((busy-(after-before))*100u/span);return true;
}
/* Bracket both idle and low-priority samples. Upper elapsed and lower
 * elapsed bound the true window. Never subtract unobserved residency.
 * 0 valid, 1 baseline, 2 regression, 3 overlong idle, 4 bad bracket. */
static inline unsigned p1568_window(uint64_t pb,uint64_t pe,uint64_t b,uint64_t e,uint64_t oldidle,uint64_t idle,uint64_t *busy,uint64_t *span,uint64_t *skew){
    if(!pb || !pe)return 1;
    if(pe<pb || e<b || b<=pe)return 4;
    uint64_t lo=b-pe,hi=e-pb;
    if(hi>UINT64_MAX/100u || hi-lo>lo/8u)return 4;
    if(idle<oldidle)return 2;
    if(idle-oldidle>hi)return 3;
    *busy=hi-(idle-oldidle);*span=lo;*skew=hi-lo;return 0;
}
static inline unsigned p1568_upper_pct(uint64_t busy,uint64_t span){
    if(!span || busy>=span)return 100;
    uint64_t x=busy*100u;
    return (unsigned)(x/span+(x%span!=0));
}
static inline bool p1568_fg(uint64_t busy,uint64_t span,uint64_t skew,uint64_t oldlow,uint64_t low,unsigned *fg){
    if(low<oldlow || low-oldlow>busy+skew)return false;
    uint64_t delta=low-oldlow;
    uint64_t lower=delta>skew?delta-skew:0;
    if(lower>busy)return false;
    *fg=p1568_upper_pct(busy-lower,span);return true;
}
/* Preserve foreground demand, with a separate bounded background contribution.
 * Restrict the trial to windows whose foreground demand is small. */
static inline unsigned p1566_rated(unsigned total,unsigned fg,unsigned cur,unsigned bg_cap,bool allow){
    if(!allow || !cur || total>100u || fg>total || fg>20u)return total;
    uint64_t limit=(uint64_t)bg_cap*60u/cur;
    unsigned bg=limit>total?total:(unsigned)limit;
    return fg>bg?fg:bg;
}
/* Only strictly accounted low-priority demand may qualify for one
 * lower existing OPP. Never reduce foreground rating or change floor. */
static inline unsigned p1571_bg_target(unsigned total,unsigned fg,unsigned cur,unsigned lower,unsigned floor,bool qualified){
    if(!qualified || !cur || !lower || lower>=cur || lower<floor || total>100u || fg>20u || fg>total || total-fg<20u)return total;
    return p1566_rated(total,fg,cur,lower,true);
}
#endif
