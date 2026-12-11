#ifndef HAKIOS_P1563_WINDOW_H
#define HAKIOS_P1563_WINDOW_H
#include <stdint.h>
/* One boot-scoped lower-only containment experiment. Do not touch
 * LITTLE: its verified stock restore is required by the UFS guard. */
static inline unsigned p1563_big_window(unsigned existing,unsigned big,unsigned enabled,uint64_t ms){
    if(!big || !enabled || ms<325000u || ms>=365000u)return existing;
    return !existing || existing>962000u?962000u:existing;
}
#endif
