/* Rev14: one TMU sample per step; battery sequence comes from successful
 * MAX77705 ADC measurements, not repeated reads of a cached temperature. */
#ifndef HAKIOS_P12714_POLICY_H
#define HAKIOS_P12714_POLICY_H
#include <stdint.h>
struct p14_heat {
    unsigned fps,soc_strikes,batt_strikes,batt_seq,last_hot,stop_reason;
    uint64_t cool_since,bad_since,last_at;
    int last_mc,slope_mc_s;
};
static inline unsigned p14_heat_step(struct p14_heat *s,int big,int lit,int gpu,int hottest,
    int battery_hundredths,unsigned battery_seq,unsigned unsatisfied,uint64_t now){
    unsigned valid=big>=1000 && lit>=1000 && gpu>=1000 && hottest>=1000;
    unsigned batt_valid=battery_hundredths>=-4000 && battery_hundredths<=10000 && battery_seq;
    /* Only use a consecutive valid sample, and bound derivative arithmetic.
     * A rapid rise near WARM is an anticipatory brake, not a new stop trip. */
    s->slope_mc_s=0;
    if(valid && s->last_at && now>s->last_at && now-s->last_at>=500 && now-s->last_at<=2500)
        s->slope_mc_s=(int)(((int64_t)hottest-s->last_mc)*1000/(int64_t)(now-s->last_at));
    s->last_at=valid?now:0;s->last_mc=hottest;
    unsigned hot=hottest>=80000 || unsatisfied ||
        (valid && hottest>=76000 && s->slope_mc_s>=2000) || (batt_valid && battery_hundredths>=4200);
    unsigned warm=hottest>=74000 || (valid && hottest>=70000 && s->slope_mc_s>=2000) || !valid || !batt_valid;
    s->soc_strikes=hottest>=92000?(s->soc_strikes<3?s->soc_strikes+1:3):0;
    if(batt_valid && battery_seq!=s->batt_seq){
        s->batt_seq=battery_seq;
        s->batt_strikes=battery_hundredths>=4500?(s->batt_strikes<3?s->batt_strikes+1:3):0;
    }
    if(hot)s->last_hot=1;
    if(!valid || !batt_valid){if(!s->bad_since)s->bad_since=now?now:1;}
    else s->bad_since=0;
    if(s->soc_strikes>=3 || hottest>=95000)s->stop_reason|=1;
    if(s->batt_strikes>=3 || (batt_valid && battery_hundredths>=4700))s->stop_reason|=2;
    if(s->last_hot && s->bad_since && now>=s->bad_since && now-s->bad_since>=3000)s->stop_reason|=4;
    unsigned want=(hot || s->stop_reason || (s->last_hot && (!valid || !batt_valid)))?20:warm?30:60;
    if(!s->fps)s->fps=60;
    if(want<s->fps){s->fps=want;s->cool_since=0;}
    if(valid && batt_valid && !unsatisfied && hottest<69000 && battery_hundredths<4200 && !s->stop_reason) {
        if(!s->cool_since)s->cool_since=now?now:1;
        if(now>=s->cool_since && now-s->cool_since>=15000){s->fps=60;s->last_hot=0;}
    }else s->cool_since=0;
    return s->fps;
}
static inline unsigned p14_attainable(unsigned requested,unsigned protected_profile) {
    return protected_profile && requested<598000u ? 598000u : requested;
}
static inline unsigned p14_gpu_cap(int mc,unsigned stale,unsigned previous) {
    if(stale || mc>=82000 || (previous==0 && mc>=78000))return 0;
    if(mc>=76000 || (previous<=1 && mc>=72000))return 1;
    return 4; /* no new cap */
}
#endif
