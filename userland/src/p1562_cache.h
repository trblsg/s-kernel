#ifndef P1562_CACHE_H
#define P1562_CACHE_H
#include <stdbool.h>
/* Only a disposable cache, not location delivery. Marker values are
 * exact protocol versions; unknown values never extend freshness. */
static inline unsigned p1562_idle_seconds(bool enabled){return enabled?30u:10u;}
static inline bool p1562_no_fix_skip(bool enabled,bool forced,bool idle,bool fix,bool error,bool same,double now,double last){
    return enabled && !forced && !idle && !fix && !error && same && last>0 && now>=last && now-last<4.0;
}
/* Known startup wait only, not arbitrary error or a position fix.
 * Existing 5s freshness remains, forced and changed state publish immediately. */
static inline bool p1597_wait_skip(bool enabled,bool forced,bool idle,bool fix,bool waiting,bool same,double now,double last){
    return enabled && !forced && !idle && !fix && waiting && same && last>0 && now>=last && now-last<4.0;
}
static inline unsigned p1562_fresh_seconds(bool idle,bool nofix,bool noerror,unsigned idle_hb,unsigned active_hb){
    if(!noerror || !nofix)return 5;
    if(idle && idle_hb==30)return 40;
    if(idle && idle_hb==10)return 15;
    if(!idle && active_hb==4)return 7;
    return 5;
}
/* Same predicate as P1558, explicit reason for each denied skip. */
static inline unsigned p1563_cache_reason(bool forced,bool idle,bool fix,bool same,double now,double last){
    if(forced)return 1;
    if(idle)return 2;
    if(fix)return 3;
    if(!same)return 4;
    if(!(last>0) || !(now>=last))return 5;
    if(!(now-last<3.0))return 6;
    return 0;
}
#endif
