#ifndef HAKIOS_P1546_POLICY_H
#define HAKIOS_P1546_POLICY_H
#include <stdint.h>
/* Lower only. The thermal state machine retains its own uncapped budget. */
static inline unsigned p1546_notify_budget(unsigned thermal,unsigned enabled){
    if(!enabled)return thermal;
    if(!thermal)return 20u; /* enabled before first thermal publication */
    return thermal<30u?thermal:30u;
}
static inline uint32_t p1546_cpu_ceiling(uint32_t existing,unsigned big,unsigned ready,unsigned enabled){
    if(!enabled || !ready)return existing;
    uint32_t cap=big?1261000u:1248000u;
    return existing<cap?existing:cap;
}
static inline unsigned p1546_quiet_step(unsigned streak,unsigned ready){
    return ready?(streak<2?streak+1:2):0;
}
#endif
