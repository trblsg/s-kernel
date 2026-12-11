#ifndef P1560_SESSION_H
#define P1560_SESSION_H
#include <stdbool.h>
static inline bool p1560_session_live(bool enabled,bool wanted,unsigned owner,unsigned current){
    return wanted && (!enabled || (owner!=0 && owner==current));
}
static inline bool p1560_flush_due(bool pending,double now,double last){
    return pending && (now<last || now-last>=2.0);
}
#endif
