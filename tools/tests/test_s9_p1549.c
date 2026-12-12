#include <assert.h>
#include <stdio.h>
#include "../../drivers/power/max77705/hakios.p1549_policy.h"
static struct p142_charge_in live(void){
    return (struct p142_charge_in){.valid=true,.temp_valid=true,.host=true,.bc=0x82,.st1=0x2f,
        .ok=0xdf,.dtls00=0xe0,.dtls01=0x31,.dtls02=0,.c00=0x15,.c02=0x49,.c04=0x13,
        .c06=0x0c,.c09=0x13,.temp=3387,.soc=9973,.uv=4312500,.seconds=15};
}
static struct p1549_plan step(struct p1549_state *s,struct p142_charge_in *i,uint64_t epoch,bool due){
    struct p1549_plan p=p1549_step(s,i,true,0,8,epoch,due);
    if(p.action){assert(p1549_write_allowed(i,&p));}
    return p;
}
int main(void){
    struct p142_charge_in i=live();
    struct p1549_state s={0};
    struct p1549_plan p=step(&s,&i,1,true);
    assert(p.action==P1549_WDT && p.want==0x0d && p.rp==0 && p.bc_candidate_ma==0);
    i.seconds+=5;p=step(&s,&i,1,false);assert(p.action==0 && p.source_stable==2);
    i.seconds+=5;p=step(&s,&i,1,false);assert(p.action==0 && p.bc_candidate_ma==900 && p.rp==0);
    assert(p.guard&P1549_NO_RAISE);
    /* A BC transition invalidates candidate but cannot clear session state. */
    s.full=true;s.charging_s=300;s.expired=false;
    i.bc=0x85;i.seconds+=5;i.uv=4300000;i.soc=9950;
    p=step(&s,&i,2,true);
    assert(p.source==P142_UNKNOWN && p.source_stable==0 && p.bc_candidate_ma==0);
    assert(p.action==P1549_INPUT_DOWN && p.want==0x12 && s.full && s.charging_s==305 && s.session==1);
    i.c09=p.want;i.seconds+=5;p=step(&s,&i,2,true);
    assert(p.action==P1549_WDT && p142_input_ma(i.c09)==475);
    p=(struct p1549_plan){.action=P1549_INPUT_DOWN,.reg=0xc0,.want=0x23};
    assert(!p1549_write_allowed(&i,&p)); /* no increase even if caller corrupt */
    p=(struct p1549_plan){.action=P1549_CHARGE_OFF,.reg=0xb7,.want=0x15};
    assert(!p1549_write_allowed(&i,&p));
    i.c00=0x1a;assert(step(&s,&i,2,true).action==0);
    i=live();i.c06=0;assert(step(&s,&i,2,true).action==0);
    i=live();i.dtls02=1;assert(step(&s,&i,2,true).action==0 && s.terminal);
    i=live();i.bc=0x85;assert(step(&s,&i,3,true).action==0 && s.terminal);
    i.bc=0;i.st1=0;i.ok=0x9f;i.dtls00=0x40;i.dtls01=0x78;
    assert(step(&s,&i,4,true).action==0 && s.absent==0 && s.terminal);
    i.dtls00=0x00;step(&s,&i,5,true);assert(s.absent==1 && s.attached);
    step(&s,&i,5,true);assert(s.absent==2 && !s.attached && s.terminal);
    i=live();assert(step(&s,&i,6,true).action==0 && s.terminal && s.session==2);
    s=(struct p1549_state){0};i=live();i.temp=4100;
    p=step(&s,&i,1,true);assert(p.action==P1549_CHARGE_OFF && p.want==0x14 && s.hot);
    i.c00=0x14;i.dtls01=0x38;i.ok=0xcf;i.temp=4000;
    s.owned_off=true;s.off_epoch=1;
    p=step(&s,&i,1,true);assert(p.action==0 && s.hot);
    i.temp=3900;p=step(&s,&i,1,true);
    assert(p.action==P1549_WDT && !s.hot && s.owned_off);
    p=step(&s,&i,2,true);assert(p.action==0 && !s.owned_off);
    s=(struct p1549_state){0};i=live();i.temp=4500;
    p=step(&s,&i,1,true);assert(p.action==P1549_CHARGE_OFF && s.terminal);
    i.temp=3400;assert(step(&s,&i,1,true).action==0);
    s=(struct p1549_state){0};i=live();i.temp=500;
    assert(step(&s,&i,1,true).action==P1549_CHARGE_OFF && s.cold);
    s=(struct p1549_state){0};i=live();i.temp_valid=false;
    assert(step(&s,&i,1,true).action==P1549_CHARGE_OFF);
    s=(struct p1549_state){0};i=live();i.valid=false;
    assert(step(&s,&i,1,true).action==0);
    s=(struct p1549_state){0};i=live();i.seconds=1;step(&s,&i,1,false);
    i.seconds=18001;assert(step(&s,&i,1,true).action==P1549_CHARGE_OFF && s.expired);
    s=(struct p1549_state){0};i=live();i.dtls01=0x3b;i.ok=0xcf;
    assert(step(&s,&i,1,true).action==0 && s.terminal);
    s=(struct p1549_state){0};i=live();i.ok=0x5f;
    assert(step(&s,&i,1,true).action==P1549_INPUT_DOWN); /* AICL bad: lower only */
    s=(struct p1549_state){0};i=live();i.ok=0x9f;assert(step(&s,&i,1,true).action==0);
    s=(struct p1549_state){0};i=live();assert(step(&s,&i,0,true).action==P1549_WDT);
    i.temp=4100;assert(step(&s,&i,0,true).action==0);
    s=(struct p1549_state){0};i=live();
    assert(p1549_step(&s,&i,true,0,0x0a,1,true).action==0);
    /* Verified CC and higher inherited limit can only reduce, never increase. */
    s=(struct p1549_state){0};i=live();i.c09=0x3b;i.c02=0x5e;
    p=p1549_step(&s,&i,true,0x61,0,1,true);
    assert(p.action==P1549_INPUT_DOWN && p.want==0x13 && p1549_write_allowed(&i,&p));
    i.c09=p.want;p=p1549_step(&s,&i,true,0x61,0,1,true);
    assert(p.action==P1549_CHARGE_DOWN && p.want==0x49 && p1549_write_allowed(&i,&p));
    /* Exact P1566 transition: raw sink/Rp is not coherent CC.
     * Do not renew the inherited WDT-only exception or rearm terminal state.
     * If clean CC returns BEFORE expiry, ordinary maintenance can resume. */
    s=(struct p1549_state){.integrated=true,.legacy_wdt_epoch=1};i=live();i.dtls01=0x33;
    assert(p1549_step(&s,&i,true,0xb1,8,1,true).action==0 && !s.legacy_wdt_epoch);
    assert(p1549_step(&s,&i,true,0x91,8,1,true).action==0);
    assert(p1552_source_path(&i,true,0xb1,8)==0);
    p=p1549_step(&s,&i,true,0xb1,0,1,true);
    assert(p.action==P1549_WDT && p1549_write_allowed(&i,&p));
    i.dtls01=0x3b;assert(p1549_step(&s,&i,true,0xb1,8,1,true).action==0 && s.terminal);
    i.dtls01=0x33;assert(p1549_step(&s,&i,true,0xb1,0,1,true).action==0 && s.terminal);
    /* Replay exact P1567 inherited 900/900, dry contradictory sink.
     * c68 changes only downward protection, never establishes a WDT lease. */
    i=live();i.dtls01=0x33;i.c02=0x52;i.c09=0x23;i.soc=10000;
    s=(struct p1549_state){.integrated=true,.protect68=true};
    p=p1549_step(&s,&i,true,0x71,8,1,true);
    assert(p.action==P1549_INPUT_DOWN && p.want==0x12 && p.guard&P1549_BAD_CC && p1549_write_allowed(&i,&p));
    i.c09=p.want;i.seconds+=5;
    p=p1549_step(&s,&i,true,0x71,8,1,true);
    assert(p.action==P1549_CHARGE_DOWN && p.want==0x49 && p1549_write_allowed(&i,&p));
    i.c02=p.want;i.seconds+=5;
    p=p1549_step(&s,&i,true,0x71,8,1,true);
    assert(!p.action && !s.legacy_wdt_epoch && !p.bc_candidate_ma);
    assert(!p1549_step(&s,&i,true,0xb1,8,1,true).action);
    assert(!p1549_step(&s,&i,true,0x91,8,1,true).action);
    assert(p1568_wdt_pd_block(true,0,8,0x19));
    assert(p1568_wdt_pd_block(true,0x71,0,0x16));
    assert(p1568_wdt_pd_block(false,0x71,0,0));
    assert(!p1568_wdt_pd_block(true,0,8,0));
    s.wdt_block68=true;assert(!p1549_step(&s,&i,true,0,8,1,true).action);
    s.wdt_block68=false;
    /* If coherent sink returns before expiry, original WDT policy applies. */
    assert(p1549_step(&s,&i,true,0x71,0,1,true).action==P1549_WDT);
    i.c02=0x52;i.c09=0x23;
    for(unsigned fault=0;fault<11;fault++){
        struct p142_charge_in j=i;struct p1549_state t={.integrated=true,.protect68=true};
        bool cv=true;uint8_t c0=0x71,c1=8;uint64_t ep=1;
        switch(fault){
        case 0: t.protect68=false;break;
        case 1: t.terminal=true;break;
        case 2: t.io_fault=true;break;
        case 3: cv=false;break;
        case 4: c1=0x0a;break;
        case 5: j.dtls00=0x40;break;
        case 6: j.temp_valid=false;break;
        case 7: j.uv=4360000;break;
        case 8: ep=0;break;
        case 9: c0=0x72;break;
        case 10: j.dtls01=0x3b;break;
        }
        assert(p1549_step(&t,&j,cv,c0,c1,ep,true).action==0);
    }
    s=(struct p1549_state){.protect68=true};i.temp=4100;
    p=p1549_step(&s,&i,true,0x71,8,1,true);
    assert(p.action==P1549_CHARGE_OFF && p.want==0x14 && p1549_write_allowed(&i,&p));
    puts("PASS P1568 lower-only inherited protection, independent gate, no WDT grant, faults rejected");
    puts("PASS P1549 independent CDP preview, no-raise gate, fault/session and one-way protective transactions");
    return 0;
}
