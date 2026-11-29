#include <assert.h>
#include "../../drivers/power/hakios.p12714_policy.h"
int main(void){
 struct p14_heat s={0};
 assert(p14_heat_step(&s,60000,60000,60000,60000,3300,1,0,1)==60);
 assert(p14_heat_step(&s,74000,70000,70000,74000,3500,2,0,1000)==30);
 assert(p14_heat_step(&s,80000,70000,70000,80000,3600,3,0,2000)==20);
 assert(p14_heat_step(&s,60000,60000,60000,60000,3500,4,0,3000)==20);
 assert(p14_heat_step(&s,60000,60000,60000,60000,3500,5,0,18000)==60);
 assert(p14_heat_step(&s,70000,70000,70000,70000,3500,5,1,19000)==20);
 for(int i=0;i<3;i++)p14_heat_step(&s,92000,90000,90000,92000,4000,6,1,20000+i*1000);
 assert(s.soc_strikes==3 && s.stop_reason==1);
 struct p14_heat b={0};
 for(int i=0;i<10;i++)p14_heat_step(&b,60000,60000,60000,60000,4500,1,0,1000+i*1000);
 assert(b.batt_strikes==1 && !b.stop_reason && b.fps==20);
 p14_heat_step(&b,60000,60000,60000,60000,4500,2,0,11000);
 p14_heat_step(&b,60000,60000,60000,60000,4500,3,0,16000);
 assert(b.batt_strikes==3 && b.stop_reason==2);
 struct p14_heat stale={0};
 p14_heat_step(&stale,85000,83000,80000,85000,3800,1,0,1000);
 p14_heat_step(&stale,-273000,-273000,-273000,-273000,-27300,2,0,2000);
 p14_heat_step(&stale,-273000,-273000,-273000,-273000,-27300,2,0,5000);
 assert(stale.stop_reason==4);
 assert(p14_attainable(455000,1)==598000 && p14_attainable(455000,0)==455000);
 assert(p14_gpu_cap(82000,0,4)==0 && p14_gpu_cap(76000,0,4)==1 && p14_gpu_cap(70000,0,0)==4 && p14_gpu_cap(50000,1,4)==0);
 struct p14_heat rise={0};
 assert(p14_heat_step(&rise,68000,65000,65000,68000,3300,1,0,1000)==60);
 assert(p14_heat_step(&rise,70000,65000,65000,70000,3300,1,0,2000)==30);
 assert(rise.slope_mc_s==2000);
 assert(p14_heat_step(&rise,76000,70000,70000,76000,3300,1,0,3000)==20);
 assert(p14_heat_step(&rise,69000,65000,65000,69000,3300,1,0,4000)==20);
 assert(p14_heat_step(&rise,69000,65000,65000,69000,3300,1,0,20000)==20);
 assert(p14_heat_step(&rise,68000,65000,65000,68000,3300,1,0,21000)==20);
 assert(p14_heat_step(&rise,68000,65000,65000,68000,3300,1,0,36000)==60);
 struct p14_heat gap={0};
 p14_heat_step(&gap,60000,60000,60000,60000,3300,1,0,1000);
 p14_heat_step(&gap,73000,60000,60000,73000,3300,1,0,5000);
 assert(gap.slope_mc_s==0 && gap.fps==60);
 return 0;
}
