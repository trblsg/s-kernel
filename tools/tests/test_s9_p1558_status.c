#include <assert.h>
#include <stdio.h>
#include "../../userland/src/p1558_status.h"
int main(void){
 assert(p1558_status_skip(true,false,false,false,true,11,10));
 assert(p1558_status_skip(true,false,false,false,true,12.99,10));
 assert(!p1558_status_skip(true,false,false,false,true,13,10));
 assert(!p1558_status_skip(true,true,false,false,true,11,10));
 assert(!p1558_status_skip(true,false,true,false,true,11,10));
 assert(!p1558_status_skip(true,false,false,true,true,11,10));
 assert(!p1558_status_skip(true,false,false,false,false,11,10));
 assert(!p1558_status_skip(false,false,false,false,true,11,10));
 assert(!p1558_status_skip(true,false,false,false,true,11,0));
 assert(!p1558_status_skip(true,false,false,false,true,9,10));
 puts("PASS P1558 exact semantic no-position cache heartbeat, forced and invalidation guards");
 return 0;
}
