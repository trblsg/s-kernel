#include <assert.h>
#include <stdio.h>
#include "../../drivers/power/max77705/hakios.p1549_policy.h"
/* Actual P1551 163637: BC82, CC00/08, CNFG12=60, state3,
 * INT_OK=df, DTLS00=e0. Correct wire predicate, still no current grant. */
static struct p142_charge_in actual(void){
    return (struct p142_charge_in){.valid=true,.temp_valid=true,.host=true,.bc=0x82,.st1=0x2f,
        .ok=0xdf,.dtls00=0xe0,.dtls01=0x33,.dtls02=0,.c00=0x15,.c02=0x49,.c04=0x13,
        .c06=0x0c,.c09=0x13,.temp=3496,.soc=9896,.uv=4228750,.seconds=310};
}
int main(void){
    struct p142_charge_in i=actual();
    assert(p1552_wired_ok(&i,true,0x60));
    assert(!p1552_wired_ok(&i,true,0x20));
    assert(!p1552_wired_ok(&i,true,0x40));
    assert(!p1552_wired_ok(&i,false,0x60));
    assert(p1552_source_guard(&i,true,0,8,1)==4u);
    assert(p1552_source_guard(&i,true,0x71,8,1)&4u);
    assert(!p1552_source_path(&i,true,0,8));
    assert(!p1552_source_path(&i,true,0x71,8));
    assert(p1552_source_path(&i,true,0x51,0)==1);
    assert(!p1552_source_guard(&i,true,0x51,0,1));
    i.ok|=0x20;assert(!p1552_wired_ok(&i,true,0x60));i.ok=0xdf;
    i.dtls00|=0x18;assert(!p1552_wired_ok(&i,true,0x60));i.dtls00=0xe0;
    i.st1=0x2e;assert(!p1552_wired_ok(&i,true,0x60));i.st1=0x2f;
    i.bc=0x81;
    assert(!p1552_source_path(&i,true,0x51,0));
    assert(p1552_source_path(&i,true,0x61,0)==2);
    assert(p1552_source_path(&i,true,0xb1,0)==2);
    assert(!p1552_source_guard(&i,true,0x61,0,1));
    assert(p1552_source_guard(&i,true,0x61,0,0));
    for(unsigned k=1;k<=5;k++)assert(p1552_source_guard(&i,true,0x61,(uint8_t)(1u<<k),1));
    assert(!p1552_source_path(&i,true,0x69,0)); /* VCONN is not UFP source grant */
    i.host=false;assert(p1552_source_guard(&i,true,0x61,0,1));i.host=true;
    i.bc=0x85;assert(!p1552_source_path(&i,true,0x61,0));i.bc=0x81;
    i.dtls02=1;assert(p1552_source_guard(&i,true,0x61,0,1));i.dtls02=0;
    i.c09=0x23;
    struct p1549_state s={.input_epoch=1,.input_path=2,.input_bc=0x81,.input_cc0=0x61,.input_cc1=0};
    assert(p1551_lease_matches(&s,&i,true,0x61,0,1));
    assert(!p1551_lease_matches(&s,&i,true,0x61,0,2));
    assert(!p1551_lease_matches(&s,&i,true,0x71,0,1));
    struct p1549_plan p=p1549_step(&s,&i,true,0x61,0,1,true);
    assert(p.action==P1549_WDT && p1549_write_allowed(&i,&p));
    i.bc=0x82;assert(!p1551_lease_matches(&s,&i,true,0x61,0,1));i.bc=0x81;
    s.input_epoch=0;p=p1549_step(&s,&i,true,0x61,0,1,true);
    assert(p.action==P1549_INPUT_DOWN && p.want==0x12 && p1549_write_allowed(&i,&p));
    assert(p1551_rollback_allowed(0x15,0x0c,0x23));
    puts("PASS P1552 actual CNFG12 regression, contradictory CC denial, CDP/Rp ownership and downward fallback");
    return 0;
}
