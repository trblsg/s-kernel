#ifndef S9_P1564_INIT_H
#define S9_P1564_INIT_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
static inline bool p1564_poster_name(const char *name){
    static const char *const names[]={"PosterBoard","CollectionsPoster","PridePosterExtension","EmojiPosterExtension","GradientPosterExtension"};
    if(!name)return false;
    for(unsigned i=0;i<sizeof(names)/sizeof(names[0]);i++)if(!strcmp(name,names[i]))return true;
    return false;
}
static inline bool p1564_open_window(bool enabled,const char *name,uint64_t us){
    return enabled && p1564_poster_name(name) && us>=325000000ull && us<365000000ull;
}
static inline bool p1564_lock_wait(uint64_t began,uint64_t now){
    return now>=began && now-began<400000ull && now<365000000ull;
}
/* Exact process names from device traces. No substring matches. */
static inline unsigned p1565_poster_rank(const char *name){
    static const char *const names[]={"PosterBoard","CollectionsPoster","PridePosterExtension","EmojiPosterExtension","GradientPosterExtension","WeatherPoster","UnityPosterExtension","ExtragalacticPoster"};
    if(!name)return 0;
    for(unsigned i=0;i<sizeof(names)/sizeof(names[0]);i++)if(!strcmp(name,names[i]))return i+1;
    return 0;
}
static inline unsigned p1565_open_phase(bool enabled,const char *name,uint64_t us){
    if(!enabled || !p1565_poster_rank(name))return 0;
    if(us>=20000000ull && us<90000000ull)return 1;
    if(us>=315000000ull && us<380000000ull)return 2;
    return 0;
}
/* Actual cold-open event is the admission point, not a fixed predicted
 * Poster burst. Preserve old phases; additional phase is extension-only. */
static inline unsigned p1571_open_phase(bool enabled,bool paired,const char *name,uint64_t us){
    unsigned phase=p1565_open_phase(enabled,name,us);
    if(phase || !enabled || !paired || p1565_poster_rank(name)<2)return phase;
    return us>=90000000ull && us<450000000ull?3u:0u;
}
/* Native initialization only: a bounded shared admission window for
 * exact extensions, independent of the loader phase. */
static inline unsigned p1573_native_phase(bool paired,const char *name,uint64_t us){
    return paired && p1565_poster_rank(name)>1 && us>=300000000ull && us<450000000ull?4u:0u;
}
static inline bool p1565_wait(unsigned phase,uint64_t began,uint64_t now){
    if(!phase || now<began)return false;
    return phase==1?(now<90000000ull && now-began<80000ull):
        phase==2?(now<380000000ull && now-began<400000ull):
        phase==3?(now<450000000ull && now-began<160000ull):
        phase==4?(now<450000000ull && now-began<600000ull):false;
}
/* Small one-shot late stagger for extension cold opens only. Never delay
 * PosterBoard or early launch check-in. Not a process-wide scheduler. */
static inline unsigned p1565_stagger_us(unsigned phase,const char *name){
    unsigned rank=p1565_poster_rank(name);
    return phase==2 && rank>1?(rank-1)*10000u:0;
}
/* P1569 paired c68: longer one-shot rank spacing only for late extension cold opens.
 * Do not delay PosterBoard, early boot or a call crossing the window. */
static inline unsigned p1569_stagger_us(bool enabled,unsigned phase,const char *name,uint64_t now){
    unsigned rank=p1565_poster_rank(name);
    if(!enabled || phase!=2 || rank<2 || now<315000000ull || now>=380000000ull)return 0;
    unsigned delay=(rank-1)*90000u;
    return 380000000ull-now>delay?delay:0;
}
/* P1576: move half of the existing late stagger to plugin registration.
 * This is not a process launch gate. No extra requested delay, no lock
 * or sleep for PosterBoard, SpringBoard, or other critical services. */
static inline unsigned p1576_registration_us(bool paired,const char *name,uint64_t now){
    return p1569_stagger_us(paired,2,name,now)/2u;
}
static inline unsigned p1576_remaining_us(unsigned delay,unsigned credit,unsigned phase){
    return phase==2?(credit>=delay?0:delay-credit):delay;
}
/* Early extension cold-open only; bounded below the existing 80ms
 * coordination budget. No SpringBoard, PosterBoard or critical service delay. */
static inline unsigned p1570_early_stagger_us(bool enabled,unsigned phase,const char *name,uint64_t now){
    unsigned rank=p1565_poster_rank(name);
    if(!enabled || phase!=1 || rank<2 || now<20000000ull || now>=90000000ull)return 0;
    unsigned delay=(rank-1)*10000u;
    return 90000000ull-now>delay?delay:0;
}
static inline unsigned p1571_stagger_us(unsigned phase,const char *name,uint64_t now){
    unsigned rank=p1565_poster_rank(name);
    if(phase!=3 || rank<2 || now>=450000000ull)return 0;
    unsigned delay=(rank-1)*20000u;
    return 450000000ull-now>delay?delay:0;
}
/* Extend existing rank spacing across the 380s phase boundary only.
 * Never delay registration, PosterBoard or an already-open device. */
static inline unsigned p1587_late_stagger_us(bool paired,unsigned phase,const char *name,uint64_t now){
    unsigned rank=p1565_poster_rank(name);
    if(!paired || phase!=3 || rank<2 || now<380000000ull || now>=450000000ull)return 0;
    unsigned delay=(rank-1)*90000u;
    return 450000000ull-now>delay?delay:0;
}
static inline size_t p1564_forward_room(size_t count,size_t room){
    if(count<room)return room;
    if(count>=SIZE_MAX/sizeof(void *))return 0;
    size_t max=SIZE_MAX/sizeof(void *);
    if(!room)return max>=128?128:count+1;
    return room<=max/2 && room*2>count?room*2:count+1;
}
/* Constructor-only set: record only successful forwarding installations.
 * On collision saturation fall back to the original Objective-C lookup. */
#define P1592_SELECTOR_SLOTS 2048u
struct p1592_selectors {uintptr_t slots[P1592_SELECTOR_SLOTS];unsigned skipped,inserted,overflow;};
static inline unsigned p1592_slot(uintptr_t v){return (unsigned)((v>>3)^(v>>13)^(v>>23))&(P1592_SELECTOR_SLOTS-1u);}
static inline bool p1592_seen(struct p1592_selectors *s,uintptr_t v){
    if(!v)return false;
    unsigned n=p1592_slot(v);
    for(unsigned i=0;i<16;i++,n=(n+1)&(P1592_SELECTOR_SLOTS-1u)){
        if(s->slots[n]==v){s->skipped++;return true;}
        if(!s->slots[n])return false;
    }
    return false;
}
static inline void p1592_record(struct p1592_selectors *s,uintptr_t v){
    if(!v)return;
    unsigned n=p1592_slot(v);
    for(unsigned i=0;i<16;i++,n=(n+1)&(P1592_SELECTOR_SLOTS-1u)){
        if(s->slots[n]==v)return;
        if(!s->slots[n]){s->slots[n]=v;s->inserted++;return;}
    }
    s->overflow++;
}
static inline bool p1592_routine_log(const char *s){
    static const char *const prefixes[]={"p1577-registration:","p1579-poster-init:","p1585-poster-init-tid:","p1580-poster-dispatch:","p1587-cold-open:","p1587-late-stagger:","p1592-registration:"};
    if(!s)return false;
    for(unsigned i=0;i<sizeof(prefixes)/sizeof(prefixes[0]);i++)if(!strncmp(s,prefixes[i],strlen(prefixes[i])))return true;
    return false;
}
/* Only routine success/registration rows use one sink. All other rows,
 * including exception, missing selector and MPS evidence, keep old sinks. */
static inline bool p1564_routine_log(const char *s){
    static const char *const prefixes[]={
      "p1542-poster-backend:","P1275 typed layout shim ABI=1",
      "the class HakiosMetalDevice is registered","a device for the accelerator port ",
      "P12751 layout early_nil=","P12751 deferred_layout=","the device is opened, at -",
      "p1564-registration:","p1564-open-coord:","p1564-open-stage:","p1565-open-coord:","p1565-stagger:","p1565-dlopen:",
      "p1569-stagger:","p1569-loader:","p1570-early-stagger:","p1570-early-loader:","p1571-event-stagger:","p1571-event-loader:"};
    if(!s)return false;
    if(!strncmp(s,"P12751 layout source=",21))return strstr(s," ABI=1 reason=installed")!=NULL;
    for(unsigned i=0;i<sizeof(prefixes)/sizeof(prefixes[0]);i++)if(!strncmp(s,prefixes[i],strlen(prefixes[i])))return true;
    return false;
}
#endif
