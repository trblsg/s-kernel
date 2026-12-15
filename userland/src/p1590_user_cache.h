/* P1590 bounded positive passwd snapshot for one verified CF username caller.
 * No negative cache, no invented account fields, no global credentials.
 * Portable policy/fixture: the caller supplies exact real lookup results. */
#ifndef P1590_USER_CACHE_H
#define P1590_USER_CACHE_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#define P1590_TTL_TICKS (50ull*26000ull)
#define P1590_REFRESH 16u
struct p1590_key {uint32_t uid,euid,egid;};
struct p1590_policy {struct p1590_key key;uint64_t at;unsigned hits;bool valid,confirmed;};
static inline bool p1590_same_key(struct p1590_key a,struct p1590_key b){
    return a.uid==b.uid && a.euid==b.euid && a.egid==b.egid;
}
static inline bool p1590_reuse(const struct p1590_policy *p,struct p1590_key key,uint64_t now,bool stable){
    return stable && p->valid && p->confirmed && p1590_same_key(p->key,key) && now>=p->at &&
        now-p->at<P1590_TTL_TICKS && p->hits<P1590_REFRESH;
}
static inline void p1590_fill(struct p1590_policy *p,struct p1590_key key,uint64_t now){
    p->key=key;p->at=now;p->hits=0;p->valid=true;p->confirmed=false;
}
#endif
