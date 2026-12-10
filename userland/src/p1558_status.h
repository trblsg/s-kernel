#ifndef P1558_STATUS_H
#define P1558_STATUS_H
#include <stdbool.h>
/* A disposable, no-fix status cache only. Keep 3s heartbeat inside
 * existing 5s app freshness window; never coalesce fixes or explicit writes. */
static inline bool p1558_status_skip(bool enabled,bool forced,bool idle,bool has_fix,bool same,double now,double last){
    return enabled && !forced && !idle && !has_fix && same &&
        last>0 && now>=last && now-last<3.0;
}
#endif
