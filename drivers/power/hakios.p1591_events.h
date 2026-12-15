#ifndef P1591_EVENTS_H
#define P1591_EVENTS_H
/* 1/2 are generic load crossings, 3/4 are reserved for actual Poster
 * syscall/receive activity. Slot mask is immutable after allocation. */
static inline unsigned p1591_event_pick(unsigned mask,unsigned load,unsigned work,
    bool generic_armed,bool poster_armed){
    if(poster_armed&&work>=16u){
        if(!(mask&4u))return 3;
        if(work>=32u&&!(mask&8u))return 4;
    }
    if(generic_armed&&load>=200u){
        if(!(mask&1u))return 1;
        if(!(mask&2u))return 2;
    }
    return 0;
}
#endif
