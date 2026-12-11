#include <assert.h>
#include <stdio.h>
#include <math.h>
#include "../../drivers/power/hakios.p1563_window.h"
#include "../../userland/src/p1558_status.h"
#include "../../userland/src/p1562_cache.h"
int main(void){
 assert(p1563_big_window(0,1,1,324999)==0);
 assert(p1563_big_window(0,1,1,325000)==962000);
 assert(p1563_big_window(1261000,1,1,338882)==962000);
 assert(p1563_big_window(650000,1,1,338882)==650000);
 assert(p1563_big_window(1053000,0,1,338882)==1053000);
 assert(p1563_big_window(0,1,0,338882)==0);
 assert(p1563_big_window(0,1,1,365000)==0);
 for(unsigned bits=0;bits<16;bits++){
  bool forced=bits&1,idle=bits&2,fix=bits&4,same=bits&8;
  const double times[]={0,1,2.99,3,4,5,NAN};
  for(unsigned n=0;n<sizeof(times)/sizeof(times[0]);n++)
    for(unsigned m=0;m<sizeof(times)/sizeof(times[0]);m++)
      assert((p1563_cache_reason(forced,idle,fix,same,times[n],times[m])==0)==p1558_status_skip(true,forced,idle,fix,same,times[n],times[m]));
 }
 assert(p1562_idle_seconds(true)==30&&p1562_fresh_seconds(true,true,true,30,0)==40);
 puts("PASS P1563 bounded lower-only BIG window and exact legacy active predicate reasons");
 return 0;
}
