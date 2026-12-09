#include <assert.h>
#include <stdio.h>
#include "../../drivers/power/hakios.p1547_policy.h"
int main(void){
    assert(p1547_gpu_plan(0,0,0,0,0,0)==600);
    assert(p1547_gpu_plan(35001,1,1,3,1,30000)==564);
    assert(p1547_gpu_plan(35001,1,1,3,1,29999)==0);
    assert(p1547_gpu_plan(35001,1,1,3,0,30000)==0);
    for(unsigned stop=1;stop<=6;stop++)if(stop!=3)assert(!p1547_gpu_plan(35001,1,1,stop,1,30000));
    assert(!p1547_gpu_plan(35001,24,1,3,1,30000));
    assert(!p1547_gpu_plan(35001,1,3,3,1,30000));
    assert(!p1547_gpu_plan(570001,1,1,3,1,30000));
    assert(!p1547_gpu_plan(600001,1,1,3,1,30000));
    assert(p1547_gpu_clean(2,0,0,0,1,1));
    assert(p1547_gpu_clean(1,0,0,0,0,0));
    assert(!p1547_gpu_clean(2,1,0,0,1,1));
    assert(!p1547_gpu_clean(2,0,1,0,1,1));
    assert(!p1547_gpu_clean(2,0,0,1,1,1));
    assert(!p1547_gpu_clean(2,0,0,0,2,1));
    assert(!p1547_gpu_clean(4,0,0,0,1,1));
    assert(p1547_sensor_same(1,1,20,20));
    assert(!p1547_sensor_same(0,1,20,20));
    assert(!p1547_sensor_same(1,0,20,20));
    assert(!p1547_sensor_same(1,1,0,0));
    assert(!p1547_sensor_same(1,1,20,50));
    puts("PASS P1547 bounded remaining GPU budget, fault/forced exclusions, exact sensor rate");
    return 0;
}
