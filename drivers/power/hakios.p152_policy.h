/* Rev15.2 pure policy: existing hard-stop rules remain in p14_heat_step.
 * One TMU writer; battery has its own age/sequence. No hardware writes here. */
#ifndef HAKIOS_P152_POLICY_H
#define HAKIOS_P152_POLICY_H
#include <stdint.h>
#include "hakios.p12714_policy.h"
enum { P152_NORMAL,P152_RISING,P152_WARM,P152_HOT,P152_BLIND,P152_CRITICAL };
struct p152_heat {
    uint64_t at;
    int last[3],slope[3];
    unsigned streak[3],rise_mask,state,gpu,valid;
};
static inline unsigned p152_step(struct p152_heat *p,struct p14_heat *h,
    int big,int lit,int gpu,int hottest,int bat,unsigned seq,unsigned unsat,uint64_t now){
    unsigned fps=p14_heat_step(h,big,lit,gpu,hottest,bat,seq,unsat,now);
    int z[3]={big,lit,gpu};
    unsigned valid=big>=1000 && lit>=1000 && gpu>=1000 && hottest>=1000 &&
        bat>=-4000 && bat<=10000 && seq;
    uint64_t dt=now>p->at?now-p->at:0;
    unsigned mask=0;
    for(unsigned i=0;i<3;i++){
        p->slope[i]=0;
        if(p->at && dt>=500 && dt<=1500 && z[i]>=1000 && p->last[i]>=1000){
            p->slope[i]=(int)(((int64_t)z[i]-p->last[i])*1000/(int64_t)dt);
            if(z[i]>=55000 && p->slope[i]>=3000){
                if(p->streak[i]<2)p->streak[i]++;
            }else p->streak[i]=0;
        }else p->streak[i]=0;
        if(p->streak[i]>=2)mask|=1u<<i;
        p->last[i]=z[i];
    }
    p->at=now;p->rise_mask=mask;p->valid=valid;
    if(valid && mask && !h->stop_reason){
        if(fps>30)fps=30;
        h->fps=fps;h->cool_since=0;
    }
    unsigned next=h->stop_reason?P152_CRITICAL:!valid?P152_BLIND:
        fps<=20?P152_HOT:mask?P152_RISING:fps<=30?P152_WARM:P152_NORMAL;
    /* Keep prior throttling across invalid samples. HOT already latches
     * through p14_heat_step; BLIND is at least as conservative in CPU/GPU. */
    p->state=next;
    unsigned gc=p14_gpu_cap(gpu,!valid,p->gpu);
    if(next==P152_CRITICAL || next==P152_BLIND)gc=0;
    else if(next==P152_HOT && gc>1)gc=1;
    p->gpu=gc;
    return fps;
}
/* Valid sample must continuously permit one step; no catch-up after pause. */
struct p152_ramp {uint64_t start,last;unsigned rows,done;};
static inline unsigned p152_ramp_step(struct p152_ramp *r,uint64_t now,unsigned ready,unsigned maxrows){
    if(r->done)return r->rows;
    if(!r->start || now<r->start || now-r->start<60000 || !ready){r->last=0;return r->rows;}
    if(!r->last){r->last=now;return r->rows;}
    if(now>=r->last && now-r->last>=500){
        r->last=now;if(r->rows<maxrows)r->rows++;
        if(r->rows>=maxrows)r->done=1;
    }
    return r->rows;
}
static inline unsigned p152_cpu_limit(unsigned state,unsigned big){
    if(state==P152_NORMAL)return 0;
    if(!big)return 1053000u; /* preserve mandatory stock restore headroom */
    switch(state){
        case P152_RISING:return 1261000u;
        case P152_WARM:return 1170000u;
        case P152_HOT:case P152_BLIND:return 1066000u;
        default:return 650000u;
    }
}
#endif
