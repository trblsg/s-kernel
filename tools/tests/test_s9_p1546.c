#include <assert.h>
#include <stdio.h>
#include "../../drivers/power/hakios.p1546_policy.h"
int main(void){
    assert(p1546_notify_budget(60,0)==60);
    assert(p1546_notify_budget(0,0)==0);
    assert(p1546_notify_budget(0,1)==20);
    assert(p1546_notify_budget(60,1)==30);
    assert(p1546_notify_budget(30,1)==30);
    assert(p1546_notify_budget(20,1)==20);
    assert(p1546_notify_budget(10,1)==10);
    assert(p1546_cpu_ceiling(1794000,0,0,1)==1794000);
    assert(p1546_cpu_ceiling(1794000,0,1,0)==1794000);
    assert(p1546_cpu_ceiling(1794000,0,1,1)==1248000);
    assert(p1546_cpu_ceiling(1794000,1,1,1)==1261000);
    assert(p1546_cpu_ceiling(1053000,0,1,1)==1053000);
    assert(p1546_cpu_ceiling(1066000,1,1,1)==1066000);
    assert(p1546_cpu_ceiling(650000,1,1,1)==650000);
    unsigned streak=0;streak=p1546_quiet_step(streak,1);assert(streak==1);
    streak=p1546_quiet_step(streak,0);assert(streak==0);
    streak=p1546_quiet_step(streak,1);streak=p1546_quiet_step(streak,1);assert(streak==2);
    assert(p1546_quiet_step(streak,1)==2 && p1546_quiet_step(streak,0)==0);
    puts("PASS P1546 lower-only notification/CPU ceilings, quiet admission streak");
    return 0;
}
