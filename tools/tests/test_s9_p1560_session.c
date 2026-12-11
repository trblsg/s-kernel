#include <assert.h>
#include <stdio.h>
#include "../../userland/src/p1560_session.h"
int main(void){
    assert(p1560_session_live(true,true,1,1));
    assert(!p1560_session_live(true,false,1,1));
    assert(!p1560_session_live(true,true,1,2));
    assert(!p1560_session_live(true,true,0,0));
    assert(p1560_session_live(false,true,1,2));
    assert(!p1560_session_live(false,false,1,1));
    assert(!p1560_flush_due(false,10,1));
    assert(!p1560_flush_due(true,1.99,0));
    assert(p1560_flush_due(true,2,0));
    assert(p1560_flush_due(true,0,1));
    puts("PASS P1560 cancelled generation, STOP/START, legacy and bounded flush");
    return 0;
}
