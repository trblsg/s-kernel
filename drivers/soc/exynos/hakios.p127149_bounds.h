/* Read-only conditional MINLOCK model. A cap is hypothetical until
 * hardware enforcement and live rates are proved. Never use as SET authority. */
#ifndef HAKIOS_P149_BOUNDS_H
#define HAKIOS_P149_BOUNDS_H
#include "hakios.p127545_int_bounds.h"
struct p149_bound { uint32_t floor,mask,missing; bool valid; };
static inline struct p149_bound p149_bound_cap(const struct p545_ect_snapshot *ect,
    const uint32_t *mif,uint32_t nm,const uint32_t *intr,uint32_t ni,
    const uint32_t *fsys,uint32_t nf,uint32_t cap,uint32_t held_fsys){
    struct p149_bound r={0};
    if(!p545_int_opp_list(mif,nm) || !p545_int_opp_list(intr,ni) ||
       !p545_int_opp_list(fsys,nf) || ni!=6 ||
       !p545_int_has(mif,nm,cap) || !p545_int_has(fsys,nf,held_fsys))return r;
    const uint32_t expected[]={534000,400000,336000,267000,178000,107000};
    uint32_t need[6]={0};
    for(uint32_t i=0;i<ni;i++){
        if(intr[i]!=expected[i] ||
           !p545_int_lookup(ect->intr,ect->int_n,intr[i],&need[i]) ||
           !p545_int_has(fsys,nf,need[i]))return r;
    }
    for(uint32_t i=0;i<nm;i++){
        if(mif[i]>cap)continue; /* safe ONLY if cap is actually enforced */
        uint32_t v=0;
        if(!p545_int_lookup(ect->mif,ect->mif_n,mif[i],&v) ||
           !p545_int_has(intr,ni,v)){r.missing=mif[i];return r;}
        if(v>r.floor)r.floor=v;
    }
    if(!r.floor)return r;
    for(uint32_t i=0;i<ni;i++)if(intr[i]>=r.floor && need[i]<=held_fsys)r.mask|=1u<<i;
    r.valid=r.mask!=0;return r;
}
#endif
