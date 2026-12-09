#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include "../../drivers/power/max77705/hakios.p1549_policy.h"
#include "../../userland/src/s9_ioshash4.h"
static struct p142_charge_in live(void){
    return (struct p142_charge_in){.valid=true,.temp_valid=true,.host=true,.bc=0x82,.st1=0x2f,
        .ok=0xdf,.dtls00=0xe0,.dtls01=0x31,.dtls02=0,.c00=0x15,.c02=0x49,.c04=0x13,
        .c06=0x0c,.c09=0x13,.temp=3461,.soc=9843,.uv=4228750,.seconds=315};
}
int main(void){
    struct p142_charge_in i=live();
    struct p1549_state s={.integrated=true,.legacy_wdt_epoch=1};
    struct p1549_plan p=p1549_step(&s,&i,true,0x71,8,1,true);
    assert(p.action==P1549_WDT && p.reg==0xbd && p.want==0x0d && p1549_write_allowed(&i,&p));
    assert(p.rp==0 && p.bc_candidate_ma==0 && (p.guard&P1549_BAD_CC) && (p.guard&P1549_NO_RAISE));
    s=(struct p1549_state){.integrated=true};
    assert(!p1549_step(&s,&i,true,0x71,8,1,true).action);
    s=(struct p1549_state){.legacy_wdt_epoch=1};
    assert(!p1549_step(&s,&i,true,0x71,8,1,true).action);
    s=(struct p1549_state){.integrated=true,.legacy_wdt_epoch=1};
    assert(!p1549_step(&s,&i,true,0x71,8,2,true).action && !s.legacy_wdt_epoch);
    s=(struct p1549_state){.integrated=true,.legacy_wdt_epoch=1};i.bc=0x85;
    assert(!p1549_step(&s,&i,true,0x71,8,1,true).action && !s.legacy_wdt_epoch);
    i=live();
    for(unsigned bit=1;bit<=5;bit++){
        s=(struct p1549_state){.integrated=true,.legacy_wdt_epoch=1};
        assert(!p1549_step(&s,&i,true,0x71,(uint8_t)(8u^(1u<<bit)),1,true).action || bit==3);
    }
    /* CC71/00 can be valid ordinary sink Rp, unlike 71/08 fallback. */
    s=(struct p1549_state){.integrated=true,.legacy_wdt_epoch=1};i.ok=0x5f;
    assert(!p1549_step(&s,&i,true,0x71,8,1,true).action && !s.legacy_wdt_epoch);
    i=live();i.c09=0x23;s=(struct p1549_state){.integrated=true,.legacy_wdt_epoch=1};
    assert(!p1549_step(&s,&i,true,0x71,8,1,true).action);
    i=live();i.dtls01=0x3b;s=(struct p1549_state){.integrated=true,.legacy_wdt_epoch=1};
    assert(!p1549_step(&s,&i,true,0x71,8,1,true).action && s.terminal);
    i=live();i.temp=4100;s=(struct p1549_state){.integrated=true,.legacy_wdt_epoch=1};
    assert(!p1549_step(&s,&i,true,0x71,8,1,true).action);
    i=live();s=(struct p1549_state){.integrated=true,.legacy_wdt_epoch=1,.expired=true};
    assert(!p1549_step(&s,&i,true,0x71,8,1,true).action);
    i=live();i.bc=0;i.st1=0;i.ok=0x9f;i.dtls00=0;i.dtls01=0x78;
    s=(struct p1549_state){.integrated=true,.legacy_wdt_epoch=1,.attached=true,.session=1};
    assert(!p1549_step(&s,&i,true,0x71,8,1,true).action && !s.legacy_wdt_epoch);
    i=live();i.valid=false;s=(struct p1549_state){.integrated=true,.legacy_wdt_epoch=1};
    assert(!p1549_step(&s,&i,true,0x71,8,1,true).action && !s.legacy_wdt_epoch);
    uint8_t bytes[4352];uint64_t rng=UINT64_C(0x731c825d2ee1b9a7);
    for(size_t j=0;j<sizeof(bytes);j++){rng^=rng<<7;rng^=rng>>9;rng^=rng<<8;bytes[j]=(uint8_t)rng;}
    assert(s9_ioshash4_unroll(NULL,0)==s9_ioshash4_reference(NULL,0));
    for(unsigned off=0;off<16;off++)for(size_t n=0;n<=4097;n++){
        uint64_t a=s9_ioshash4_unroll(bytes+off,n);
        assert(a==s9_ioshash4_fast(bytes+off,n));
        assert(a==s9_ioshash4_reference(bytes+off,n));
    }
    puts("PASS P1550 restricted watchdog continuation and full-byte digest equivalence");
    return 0;
}
