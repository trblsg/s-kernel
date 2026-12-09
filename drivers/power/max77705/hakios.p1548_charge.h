#ifndef HAKIOS_P1548_CHARGE_H
#define HAKIOS_P1548_CHARGE_H
#include "hakios.p127142_charge.h"
/* CC register decode from LineageOS/android_kernel_samsung_exynos9810
 * 6a9461f9460ca51d1217e5069a5d5556fcc79e63 include/linux/ccic/max77705.h,
 * drivers/ccic/max77705_cc.c. No PD negotiation, no opcode, no limit write.
 * 0x0a: CCPinStat[7:6], CCIStat[5:4], CCStat[2:0].
 * 0x0b: VCONNOCP[5], VCONNSC[4], VSAFE0V[3], AttachSrcErr[2],
 * ConnStat[1] (0 dry). */
enum {P1548_READ=1u,P1548_SOURCE=2u,P1548_CC=4u,P1548_TEMP=8u,
      P1548_VOLT=16u,P1548_STATE=32u,P1548_WDT_OFF=64u,P1548_WDT_EXPIRED=128u,
      P1548_PROTECT=256u,P1548_LATCH=512u};
static inline unsigned p1548_rp_ma(uint8_t cc0,uint8_t cc1){
    unsigned pin=cc0>>6, rp=(cc0>>4)&3;
    if((cc0&7)!=1 || (pin!=1 && pin!=2) || (cc1&0x3e))return 0;
    return rp==1?500u:rp==2?1500u:rp==3?3000u:0u;
}
static inline unsigned p1548_wdt_guard(const struct p142_charge_in *i,bool cc_valid,uint8_t cc0,uint8_t cc1,bool latched){
    unsigned why=latched?P1548_LATCH:0;
    if(!i->valid || !cc_valid || !i->temp_valid)return why|P1548_READ;
    unsigned source=p142_source_of(i->bc),chg=i->dtls01&15;
    if(source==P142_NONE || source==P142_UNKNOWN || !(i->ok&64) || (i->st1>>4)!=2 || ((i->dtls00>>5)&3)!=3)why|=P1548_SOURCE;
    if(!p1548_rp_ma(cc0,cc1))why|=P1548_CC;
    if(i->temp<1000 || i->temp>3900)why|=P1548_TEMP;
    if(i->uv<3000000 || i->uv>4350000 || p142_float_mv(i->c04)>4350)why|=P1548_VOLT;
    /* BAT_DTLS=3 normal; only established buck/charge mode, normal phases.
     * Full/top-off is allowed to keep the inherited watchdog alive, not to
     * restart charge or change the inherited mode. */
    if(((i->dtls01>>4)&7)!=3 || chg>4 || (i->dtls02&15) || ((i->c00&15)!=4 && (i->c00&15)!=5))why|=P1548_STATE;
    if(!(i->c00&16))why|=P1548_WDT_OFF;
    if(chg==11)why|=P1548_WDT_EXPIRED;
    if((i->c06&12)!=12)why|=P1548_PROTECT;
    return why;
}
static inline unsigned p1548_hub_target(const struct p142_charge_in *i,unsigned why,unsigned rp,unsigned stable){
    /* This is an eligibility witness, never permission to write CNFG09.
     * USB gadget's 100mA descriptor is not a 900mA grant. Require independent
     * Type-C Rp plus CDP + configured host and healthy input/AICL. */
    return !why && i->host && p142_source_of(i->bc)==P142_CDP &&
        rp>=1500 && (i->ok&128) && stable>=3 && p142_input_ma(i->c09)==500?900u:0u;
}
#endif
