#include <assert.h>
#include <stdio.h>
#include "../../userland/src/p1562_cache.h"
int main(void){
 assert(p1562_idle_seconds(true)==30&&p1562_idle_seconds(false)==10);
 assert(p1562_fresh_seconds(true,true,true,30,0)==40);
 assert(p1562_fresh_seconds(true,true,true,10,0)==15);
 assert(p1562_fresh_seconds(false,true,true,0,4)==7);
 assert(p1562_fresh_seconds(true,false,true,30,0)==5);
 assert(p1562_fresh_seconds(false,true,false,0,4)==5);
 assert(p1562_fresh_seconds(true,true,true,31,0)==5);
 assert(p1562_fresh_seconds(true,true,true,0,4)==5);
 assert(p1562_no_fix_skip(true,false,false,false,false,true,4.99,1));
 assert(!p1562_no_fix_skip(true,false,false,false,false,true,5,1));
 assert(!p1562_no_fix_skip(true,true,false,false,false,true,2,1));
 assert(!p1562_no_fix_skip(true,false,false,true,false,true,2,1));
 assert(!p1562_no_fix_skip(true,false,false,false,true,true,2,1));
 assert(!p1562_no_fix_skip(true,false,false,false,false,false,2,1));
 assert(!p1562_no_fix_skip(true,false,true,false,false,true,2,1));
 assert(!p1562_no_fix_skip(true,false,false,false,false,true,0,1));
 puts("PASS P1562 cache producer consumer exact markers, forced transitions and no-fix bounds");
 return 0;
}
