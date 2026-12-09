#ifndef HAKIOS_P1547_POLICY_H
#define HAKIOS_P1547_POLICY_H
#include <stdint.h>
/* Only completed, clean automatic sessions may use remaining budget.
 * Never clear the legacy used bit, never rearm a manual lease or fault. */
#define P1547_GPU_MAX_SESSIONS 3u
#define P1547_GPU_MAX_MS 600000ull
#define P1547_GPU_MAX_GATES 24u
#define P1547_GPU_COOLDOWN_MS 30000ull
static inline unsigned p1547_gpu_plan(uint64_t spent,unsigned gates,unsigned sessions,unsigned stop,unsigned clean,uint64_t since){
    if(sessions>=P1547_GPU_MAX_SESSIONS || spent>=P1547_GPU_MAX_MS || gates>=P1547_GPU_MAX_GATES)return 0;
    if(sessions && (stop!=3u || !clean || since<P1547_GPU_COOLDOWN_MS))return 0;
    uint64_t seconds=(P1547_GPU_MAX_MS-spent)/1000u;
    return seconds>=30u?(unsigned)seconds:0;
}
static inline unsigned p1547_gpu_clean(unsigned result,unsigned fault,unsigned failed,unsigned forced,unsigned gates,unsigned jobs){
    return !fault && !failed && !forced && (result==1u || result==2u) && gates==jobs;
}
/* Suppress only the identical, previously accepted sensor rate command.
 * No sample is dropped and no requested interval is altered. */
static inline unsigned p1547_sensor_same(unsigned enabled,unsigned known,uint32_t requested,uint32_t applied){
    return enabled && known && requested && requested==applied;
}
#endif
