#include <assert.h>
#include <stdio.h>
#include "../../drivers/power/max77705/hakios.p1548_charge.h"
int main(void){
    struct p142_charge_in i={.valid=true,.temp_valid=true,.host=true,.bc=0x82,.st1=0x2f,
      .ok=0xdf,.dtls00=0xe0,.dtls01=0x33,.dtls02=0,.c00=0x15,.c02=0x49,
      .c04=0x13,.c06=0x0c,.c09=0x13,.temp=3200,.soc=10000,.uv=4329218};
    assert(p1548_rp_ma(0x51,0)==500);
    assert(p1548_rp_ma(0x61,0)==1500);
    assert(p1548_rp_ma(0xb1,0)==3000);
    assert(!p1548_rp_ma(0x62,0)); /* source role */
    assert(!p1548_rp_ma(0x21,0)); /* no active CC pin */
    for(unsigned bit=1;bit<=5;bit++)assert(!p1548_rp_ma(0x61,1u<<bit));
    assert(!p1548_wdt_guard(&i,true,0x51,0,false)); /* default Rp, keepalive only */
    assert(!p1548_wdt_guard(&i,true,0x61,0,false)); /* full is not a restart */
    assert(p1548_hub_target(&i,0,500,3)==0);
    assert(p1548_hub_target(&i,0,1500,2)==0);
    assert(p1548_hub_target(&i,0,1500,3)==900);
    assert(p1548_hub_target(&i,0,3000,3)==900);
    assert(p1548_hub_target(&i,P1548_LATCH,3000,3)==0);
    i.host=false;assert(!p1548_hub_target(&i,0,1500,3));i.host=true;
    i.bc=0x81;assert(!p1548_hub_target(&i,0,1500,3));i.bc=0x82;
    i.ok=0x5f;assert(!p1548_hub_target(&i,0,1500,3));i.ok=0xdf;
    i.c09=0x23;assert(!p1548_hub_target(&i,0,1500,3));i.c09=0x13;
    i.dtls01=0x3b;assert(p1548_wdt_guard(&i,true,0x51,0,false)&P1548_WDT_EXPIRED);i.dtls01=0x33;
    i.c00=5;assert(p1548_wdt_guard(&i,true,0x51,0,false)&P1548_WDT_OFF);i.c00=0x15;
    i.c06=0;assert(p1548_wdt_guard(&i,true,0x51,0,false)&P1548_PROTECT);i.c06=0x0c;
    i.temp=3901;assert(p1548_wdt_guard(&i,true,0x51,0,false)&P1548_TEMP);
    i.temp=999;assert(p1548_wdt_guard(&i,true,0x51,0,false)&P1548_TEMP);i.temp=3200;
    i.uv=4350001;assert(p1548_wdt_guard(&i,true,0x51,0,false)&P1548_VOLT);i.uv=4200000;
    i.dtls02=1;assert(p1548_wdt_guard(&i,true,0x51,0,false)&P1548_STATE);i.dtls02=0;
    i.dtls00=0x40;assert(p1548_wdt_guard(&i,true,0x51,0,false)&P1548_SOURCE);i.dtls00=0xe0;
    assert(p1548_wdt_guard(&i,false,0x51,0,false)&P1548_READ);
    assert(p1548_wdt_guard(&i,true,0x51,0,true)&P1548_LATCH);
    i.valid=false;assert(p1548_wdt_guard(&i,true,0x51,0,false)&P1548_READ);
    /* Exact healthy boot and post-user-replug records from 115106.
     * A legacy witness is not a Type-C current entitlement. */
    i=(struct p142_charge_in){.valid=true,.temp_valid=true,.host=false,.bc=0x82,.st1=0x2f,
      .ok=0xdf,.dtls00=0xe0,.dtls01=0x31,.dtls02=0,.c00=0x15,.c02=0x49,
      .c04=0x13,.c06=0x0c,.c09=0x13,.temp=3387,.soc=9973,.uv=4312500};
    assert(p1548_cc_path(&i,true,0,8)==P1548_CC_LEGACY_WITNESS);
    assert(p1548_rp_ma(0,8)==0);
    assert(!p1548_wdt_guard(&i,true,0,8,false));
    assert(!p1548_hub_target(&i,0,0,3));
    i.bc=0x85;i.host=true;i.temp=3400;i.uv=4005937;
    assert(p142_source_of(i.bc)==P142_UNKNOWN);
    assert(!p1548_wdt_guard(&i,true,0,8,false));
    assert(p1548_preview_guard(&i,0,0,0)==(P1548_PRE_CC|P1548_PRE_BC|P1548_PRE_STABLE));
    assert(!p1548_hub_target(&i,0,1500,3));
    i.host=false;assert(p1548_wdt_guard(&i,true,0,8,false)&P1548_SOURCE);i.host=true;
    i.bc=0x84;assert(p1548_wdt_guard(&i,true,0,8,false)&P1548_SOURCE);i.bc=0x85;
    i.c09=0x23;assert(p1548_wdt_guard(&i,true,0,8,false)&P1548_INHERITED_LIMIT);i.c09=0x13;
    i.c02=0x4a;assert(p1548_wdt_guard(&i,true,0,8,false)&P1548_INHERITED_LIMIT);i.c02=0x49;
    for(unsigned bit=2;bit<=7;bit++){
        if((0xdcu&(1u<<bit))==0)continue;
        i.ok=(uint8_t)(0xdfu&~(1u<<bit));
        assert(p1548_wdt_guard(&i,true,0,8,false)&P1548_SOURCE);
    }
    i.ok=0xdf;
    for(unsigned bit=0;bit<8;bit++){
        assert(p1548_wdt_guard(&i,true,0,(uint8_t)(8u^(1u<<bit)),false)&P1548_CC);
    }
    assert(p1548_wdt_guard(&i,true,0x10,8,false)&P1548_CC);
    assert(p1548_wdt_guard(&i,false,0,8,false)&P1548_READ);
    i.bc=0;i.st1=7;i.ok=0x9f;i.dtls00=0x80;i.dtls01=0x78;
    assert(p1548_wdt_guard(&i,true,0,8,false)&P1548_SOURCE);
    i.bc=0x85;i.st1=0x2f;i.ok=0xcf;i.dtls00=0xe0;i.dtls01=0x3b;
    unsigned guard=p1548_wdt_guard(&i,true,0,8,true);
    assert((guard&(P1548_WDT_EXPIRED|P1548_STATE|P1548_LATCH))==(P1548_WDT_EXPIRED|P1548_STATE|P1548_LATCH));
    assert(!p1548_hub_target(&i,guard,0,3));
    i.ok=0xdf;i.dtls01=0x31;
    assert(p1548_wdt_guard(&i,true,0,8,true)&P1548_LATCH);
    i.temp=4500;assert(p1548_wdt_guard(&i,true,0,8,false)&P1548_TEMP);i.temp=3400;
    i.uv=4350001;assert(p1548_wdt_guard(&i,true,0,8,false)&P1548_VOLT);i.uv=4200000;
    i.dtls02=1;assert(p1548_wdt_guard(&i,true,0,8,false)&P1548_STATE);i.dtls02=0;
    i.c06=0;assert(p1548_wdt_guard(&i,true,0,8,false)&P1548_PROTECT);i.c06=0x0c;
    puts("PASS P1548.1 live legacy witness, DCD timeout, independent preview and terminal safety guards");
    return 0;
}
