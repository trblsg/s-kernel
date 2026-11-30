#include <assert.h>
#include <stdio.h>
#include "../../drivers/power/max77705/hakios.p127142_charge.h"
#include "../../userland/src/p127142_var_policy.h"
static struct p142_charge_in good(unsigned bc){
    return (struct p142_charge_in){.valid=true,.temp_valid=true,.bc=(uint8_t)bc,.st1=0x20,.ok=0x40,
        .dtls00=0x60,.dtls01=0x31,.c00=0x15,.c02=11,.c04=0x13,.c06=12,.c09=0x13,
        .temp=3500,.soc=8000,.uv=4100000,.seconds=10};
}
int main(void){
    struct p142_charge_state s={0};struct p142_charge_in i=good(0x81);
    struct p142_charge_out o=p142_charge_step(&s,&i);
    assert(o.source==P142_SDP && o.input_ma==475 && o.charge_ma==550 && o.allow_charge);
    assert(o.actual_input_ma==500 && p142_input_ma(0x23)==900 && p142_input_ma(0x27)==1000 && p142_input_ma(0)==100);
    i.bc=0x82;i.siop=true;i.host=true;o=p142_charge_step(&s,&i);
    assert(o.input_ma==1200 && o.charge_ma==1000);
    i.siop=false;o=p142_charge_step(&s,&i);assert(o.input_ma==1500 && o.charge_ma==1500);
    i.bc=0x83;o=p142_charge_step(&s,&i);assert(o.input_ma==475);
    i.host=false;o=p142_charge_step(&s,&i);assert(o.input_ma==1800 && o.charge_ma==2100);
    i.dtls01=0x34;o=p142_charge_step(&s,&i);assert(!o.allow_charge && o.input_ma==1800 && !o.charge_ma);
    i.dtls01=0x3b;i.soc=9700;o=p142_charge_step(&s,&i);assert(o.wdt_expired && o.allow_charge);
    i.temp=4100;o=p142_charge_step(&s,&i);assert(!o.allow_charge && o.reason&P142_HOT);
    i.temp=4000;o=p142_charge_step(&s,&i);assert(o.reason&P142_HOT);
    i.temp=3900;o=p142_charge_step(&s,&i);assert(o.allow_charge);
    i.temp=4500;o=p142_charge_step(&s,&i);assert(s.fault && !o.allow_charge);
    i.temp=3500;i.bc=0x82;o=p142_charge_step(&s,&i);assert(s.fault && !o.allow_charge);
    i.bc=0;i.ok=0;i.st1=0;i.dtls00=0;o=p142_charge_step(&s,&i);assert(s.fault);
    i.valid=false;o=p142_charge_step(&s,&i);assert(s.fault && s.absent==0 && !o.allow_charge);
    i.valid=true;o=p142_charge_step(&s,&i);assert(s.fault);
    o=p142_charge_step(&s,&i);assert(!s.fault && !o.allow_charge);
    i=good(0x82);i.temp_valid=false;o=p142_charge_step(&s,&i);assert(!o.allow_charge && o.reason&P142_INVALID);
    i=good(0x82);i.st1=0x50;o=p142_charge_step(&s,&i);assert(!o.allow_charge && o.input_ma==0);
    i=good(0x82);i.c06=0;o=p142_charge_step(&s,&i);assert(!o.allow_charge && o.reason&P142_LOCKED);
    i=good(0x82);i.c00=0x18;o=p142_charge_step(&s,&i);assert(!o.allow_charge && o.reason&P142_MODE);
    i=good(0x82);i.temp=1500;o=p142_charge_step(&s,&i);assert(o.allow_charge && o.charge_ma==700);
    i=good(0x82);i.c09=0xa3;i.c02=0xd2;
    o=p142_charge_step(&s,&i);
    struct p143_charge_plan plan=p143_charge_preview(&i,&o);
    assert(!plan.change && plan.c09==i.c09 && (plan.blockers&3)==3);
    i.bc=0x81;o=p142_charge_step(&s,&i);plan=p143_charge_preview(&i,&o);
    assert(plan.change && plan.input_ma==475 && plan.charge_ma==550 && plan.c09==0x92 && plan.c02==0xcb && plan.c00==i.c00);
    i.soc=10000;o=p142_charge_step(&s,&i);plan=p143_charge_preview(&i,&o);
    assert(!plan.change && (plan.blockers&P143_CHG_UNSAFE));
    i.valid=false;o=p142_charge_step(&s,&i);plan=p143_charge_preview(&i,&o);
    assert(!plan.change && (plan.blockers&P143_CHG_UNSAFE));
    assert(!p142_var_wait(5,15,0,5001,1));
    assert(p142_var_wait(5,15,15,6000,1000));
    assert(p142_var_wait(10,15,15,11000,1000));
    assert(!p142_var_wait(15,15,15,16000,1000));
    assert(!p142_var_wait(10,15,15,20000,1000));
    assert(!p142_var_wait(5,0,15,6000,1000));
    assert(!p142_var_wait(5,15,15,0,1000));
    assert(!p142_var_wait(5,15,15,999,1000));
    puts("Rev14.2 charger shadow/var lifecycle PASS");return 0;
}
