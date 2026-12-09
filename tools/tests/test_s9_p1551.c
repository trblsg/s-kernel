#include <assert.h>
#include <stdio.h>
#include "../../drivers/power/max77705/hakios.p1549_policy.h"
static struct p142_charge_in live(void){
    return (struct p142_charge_in){.valid=true,.temp_valid=true,.host=true,.bc=0x82,.st1=0x2f,
        .ok=0xdf,.dtls00=0xe0,.dtls01=0x31,.dtls02=0,.c00=0x15,.c02=0x49,.c04=0x13,
        .c06=0x0c,.c09=0x13,.temp=3394,.soc=9892,.uv=4251562,.seconds=230};
}
int main(void){
    struct p142_charge_in i=live();
    /* Actual 144435 and P1549 315s contradictions cannot grant a raise. */
    assert(p1551_source_guard(&i,true,0,8,1)&4);
    assert(p1551_source_guard(&i,true,0x71,8,1)&4);
    /* Valid sink default Rp + independently confirmed CDP is sufficient. */
    assert(!p1551_source_guard(&i,true,0x51,0,1));
    assert(!p1551_source_guard(&i,true,0x61,0,1));
    assert(!p1551_source_guard(&i,true,0x71,0,1));
    assert(p1551_source_guard(&i,true,0x51,0,0));
    assert(p1551_source_guard(&i,false,0x51,0,1));
    for(unsigned k=1;k<=5;k++)assert(p1551_source_guard(&i,true,0x51,(uint8_t)(1u<<k),1));
    i.host=false;assert(p1551_source_guard(&i,true,0x51,0,1));i.host=true;
    i.bc=0x85;assert(p1551_source_guard(&i,true,0x51,0,1));i.bc=0x82;
    i.ok=0x5f;assert(p1551_source_guard(&i,true,0x51,0,1));i.ok=0xdf;
    i.temp=4100;assert(p1551_source_guard(&i,true,0x51,0,1));i.temp=3394;
    i.dtls02=1;assert(p1551_source_guard(&i,true,0x51,0,1));i.dtls02=0;
    i.c00=0x1a;assert(p1551_source_guard(&i,true,0x51,0,1));i.c00=0x15;
    i.c06=0;assert(p1551_source_guard(&i,true,0x51,0,1));i.c06=0x0c;
    i.c02=0x4a;assert(p1551_source_guard(&i,true,0x51,0,1));i.c02=0x49;
    i.c09=0x23;assert(p142_input_ma(i.c09)==900u);
    struct p1549_state s={.input_epoch=1,.input_cc0=0x51,.input_cc1=0};
    assert(p1551_lease_matches(&s,&i,true,0x51,0,1));
    assert(!p1551_lease_matches(&s,&i,true,0x51,0,2));
    assert(!p1551_lease_matches(&s,&i,true,0x61,0,1));
    assert(!p1551_lease_matches(&s,&i,true,0,8,1));
    struct p1549_plan p=p1549_step(&s,&i,true,0x51,0,1,true);
    assert(p.action==P1549_WDT && p1549_write_allowed(&i,&p));
    s.input_epoch=0;
    p=p1549_step(&s,&i,true,0x51,0,1,true);
    assert(p.action==P1549_INPUT_DOWN && p.want==0x13 && p1549_write_allowed(&i,&p));
    assert(p1551_rollback_allowed(0x15,0x0c,0x23));
    assert(p1551_rollback_allowed(0x14,0x0c,0x13));
    assert(!p1551_rollback_allowed(0x1a,0x0c,0x23));
    assert(!p1551_rollback_allowed(0x15,0,0x23));
    assert(!p1551_rollback_allowed(0x15,0x0c,0x12));
    assert(!p1551_rollback_allowed(0x15,0x0c,0x24));
    puts("PASS P1551 coherent CDP gate, owned input cap, watchdog and monotonic rollback");
    return 0;
}
