#include <assert.h>
#include <stdio.h>
#include "../../drivers/power/hakios.p152_policy.h"
int main(void){
    struct p152_heat p={.gpu=4};
    struct p14_heat h={0};
    assert(p152_step(&p,&h,55000,60000,60000,60000,3300,1,0,1000)==60);
    assert(p152_step(&p,&h,58000,60000,60000,60000,3300,1,0,2000)==60);
    assert(p152_step(&p,&h,61000,60000,60000,61000,3300,1,0,3000)==30);
    assert(p.rise_mask==1 && p.state==P152_RISING && p.slope[0]==3000);
    assert(p152_cpu_limit(p.state,1)==1261000 && p152_cpu_limit(p.state,0)==1053000);
    p152_step(&p,&h,-273000,60000,60000,60000,3300,1,0,4000);
    assert(p.state==P152_BLIND && p.gpu==0 && !h.stop_reason && !p.valid);
    assert(p152_cpu_limit(p.state,1)==1066000);
    p152_step(&p,&h,80000,70000,70000,80000,3300,2,0,5000);
    assert(p.state==P152_HOT && h.fps==20);
    p152_step(&p,&h,-273000,60000,60000,60000,-27300,3,0,6000);
    p152_step(&p,&h,-273000,60000,60000,60000,-27300,3,0,9000);
    assert(p.state==P152_CRITICAL && h.stop_reason==4 && p.gpu==0);
    struct p152_heat q={.gpu=4};struct p14_heat j={0};
    p152_step(&q,&j,55000,60000,60000,60000,3300,1,0,1000);
    p152_step(&q,&j,65000,60000,60000,65000,3300,1,0,4000);
    assert(!q.rise_mask && !q.slope[0]);
    struct p152_ramp r={.start=100};
    assert(!p152_ramp_step(&r,60099,1,3));
    assert(!p152_ramp_step(&r,60100,0,3));
    assert(!p152_ramp_step(&r,100000,1,3));
    assert(!p152_ramp_step(&r,100499,1,3));
    assert(p152_ramp_step(&r,100500,1,3)==1);
    assert(p152_ramp_step(&r,100600,0,3)==1);
    assert(p152_ramp_step(&r,180000,1,3)==1);
    assert(p152_ramp_step(&r,190000,1,3)==2); /* no catch-up */
    assert(p152_ramp_step(&r,190500,1,3)==3 && r.done);
    puts("Rev15.2 actual thermal/ramp pure policy PASS");
    return 0;
}
