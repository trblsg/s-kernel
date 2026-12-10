#include <assert.h>
#include <stdio.h>
#include "../../drivers/power/max77705/hakios.p1553_lifecycle.h"
#include "../../drivers/input/ssp/hakios.p1555_mag.h"
int main(void){
    /* Actual P1554 boot events remain blocked, including DRY with VSAFE0V. */
    assert(p1555_irq_reason(true,false,0x84,0x51,0,5,0,0,8)==8);
    assert(p1555_irq_reason(true,true,4,0x0d,0x20,5,0,0x71,8)==0);
    assert(p1555_irq_reason(true,true,4,0,0x80,5,0x19,0x71,8)==4);
    /* Only coherent initial dry notification, no other fault. */
    assert(p1555_irq_reason(true,false,0x84,0x10,0,5,0,0x51,0)==0);
    assert(p1555_irq_reason(true,false,0x84,0x10,0,5,0,0x51,2)==8);
    assert(p1555_irq_reason(true,false,0x84,0x10,0,5,0,0x51,0x20)==8);
    assert(p1555_irq_reason(true,false,0x84,0x90,0,5,0,0x51,0)==8);
    assert(p1555_irq_reason(true,true,0x84,0x10,0,5,0,0x51,0)==8);
    assert(p1555_irq_reason(false,false,0,0x10,0,5,0,0x51,0)!=0);
    assert(p1555_mag_reason(9,true,true,20,true,false,true,61000)==0);
    for(unsigned bit=2;bit<=128;bit*=2)if(bit!=8)
        assert(p1555_mag_reason(9|bit,true,true,20,true,false,true,61000)!=0);
    assert(p1555_mag_reason(9,false,true,20,true,false,true,61000)==256);
    assert(p1555_mag_reason(9,true,false,20,true,false,true,61000)==512);
    assert(p1555_mag_reason(9,true,true,200,true,false,true,61000)==512);
    assert(p1555_mag_reason(9,true,true,20,true,true,true,61000)==1024);
    assert(p1555_mag_reason(9,true,true,20,true,false,false,61000)==2048);
    assert(p1555_mag_reason(9,true,true,20,true,false,true,-1)==2048);
    assert(p1555_mag_reason(9,true,true,20,true,false,true,65000)==2048);
    puts("PASS P1555 actual CCIC tuples and bounded OFF MAG qualification");
    return 0;
}
