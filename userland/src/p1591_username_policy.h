#ifndef P1591_USERNAME_POLICY_H
#define P1591_USERNAME_POLICY_H
#include <stdbool.h>
#include <stdint.h>
/* 26 MHz S9 clock, non-sliding lifetime. All state serialized by caller. */
#define P1591_TTL (50ull*26000ull)
#define P1591_MAX_HITS 16u
#define P1591_MAX_MISSES 32u
struct p1591_key {uint32_t uid,gid;uintptr_t thread;int incoming;};
struct p1591_policy {struct p1591_key key;uint64_t at;unsigned hits,streak;bool valid,confirmed,disabled;};
static inline bool p1591_same(struct p1591_key a,struct p1591_key b){
 return a.uid==b.uid&&a.gid==b.gid&&a.thread==b.thread&&a.incoming==b.incoming;
}
static inline bool p1591_reuse(const struct p1591_policy *p,struct p1591_key k,uint64_t now){
 return !p->disabled&&p->valid&&p->confirmed&&p1591_same(p->key,k)&&now>=p->at&&now-p->at<P1591_TTL&&p->hits<P1591_MAX_HITS;
}
static inline void p1591_hit(struct p1591_policy *p){p->hits++;p->streak=0;}
static inline bool p1591_miss(struct p1591_policy *p){
 if(p->disabled||p->streak>=P1591_MAX_MISSES){p->disabled=true;return false;}
 p->streak++;return true;
}
static inline void p1591_fill(struct p1591_policy *p,struct p1591_key k,uint64_t now,bool confirmed){
 p->key=k;p->at=now;p->hits=0;p->valid=true;p->confirmed=confirmed;
}
#endif
