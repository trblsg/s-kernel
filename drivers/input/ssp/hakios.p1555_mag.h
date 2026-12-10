#ifndef HAKIOS_P1555_MAG_H
#define HAKIOS_P1555_MAG_H
#include <stdbool.h>
#include <stdint.h>
/* Existing deny bits: request absent and one qualified reader are the
 * only exceptions. Never infer zero compass clients from boot rate. */
static inline unsigned p1555_mag_reason(unsigned deny,bool sole_backboard,bool boot,unsigned rate,bool enabled,bool busy,bool ready,int thermal){
    return (deny&~(1u|8u)) | (!sole_backboard?256u:0u) |
        (!boot || rate!=20u || !enabled?512u:0u) | (busy?1024u:0u) |
        (!ready || thermal<=0 || thermal>=65000?2048u:0u);
}
#endif
