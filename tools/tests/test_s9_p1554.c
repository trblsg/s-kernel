#include <assert.h>
#include <stdio.h>
#include "../../drivers/power/max77705/hakios.p1553_lifecycle.h"
#include "../../userland/src/s9_p1553_input.h"
int main(void){
    /* P1553 actual latched UIC84 CC51 PD00: block reason8, not POR. */
    assert(p1554_irq_reason(true,false,0x84,0x51,0,5,0)==8);
    assert(p1554_irq_reason(true,false,0x40,0,0,5,0)==0);
    assert(p1554_irq_reason(true,true,0x40,0,0,5,0)==2);
    assert(p1554_irq_reason(true,true,0,0,0x80,5,0x19)==4);
    assert(p1554_irq_reason(false,true,0,0,0,0,0)==1);
    assert(p1554_irq_reason(true,true,0,0x40,0,5,0)==0);
    assert(p1554_water_class(true,0x51,0x08)==1);
    assert(p1554_water_class(true,0x51,0x0a)==2);
    assert(p1554_water_class(false,0x51,0)==3);
    assert(p1554_water_class(true,0x40,0)==0);
    /* Never convert unknown interval into OFF. */
    assert(p1554_period(-1,0xffffffffu,0)==0xffffffffu);
    assert(p1554_period(0,0xffffffffu,0)==0);
    assert(p1554_period(20000,0xffffffffu,0)==20);
    assert(p1554_period(200000,0xffffffffu,0)==200);
    assert(p1554_period(1,0xffffffffu,0)==5);
    assert(p1554_period(1000001,0xffffffffu,0)==1000);
    assert(p1554_rate_due(20,50,0,true));
    assert(!p1554_rate_due(20,50,0,false));
    assert(p1554_rate_due(20,50,2,true));
    assert(!p1554_rate_due(20,50,3,true));
    assert(!p1554_rate_due(20,20,0,true));
    assert(sizeof(struct p1554_caller_msg)==184);
    assert(offsetof(struct p1554_caller_msg,offsets)==40);
    assert(offsetof(struct p1554_caller_msg,module)==64);
    puts("PASS P1554 actual IRQ reason, demand interval and bounded retry, producer metadata ABI");
    return 0;
}
