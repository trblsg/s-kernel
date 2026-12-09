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
    puts("PASS P1548 observed MAX77705 state, WDT safety guards and independent CC preview");
    return 0;
}
