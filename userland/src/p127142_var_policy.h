#ifndef HAKIOS_P127142_VAR_POLICY_H
#define HAKIOS_P127142_VAR_POLICY_H
#include <stdint.h>
#include <stdbool.h>
/* A requested interval is not a guaranteed power-loss window. Clock failures
 * and unknown display state force stock flush; no coalescing on a transition. */
static inline bool p142_var_wait(unsigned elapsed,unsigned policy,int previous,uint64_t now,uint64_t completed){
    if(!policy || previous!=(int)policy || !now || !completed || now<completed)return false;
    return elapsed<policy && now-completed<(uint64_t)policy*1000u;
}
#endif
