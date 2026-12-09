/* Read-only Rev14.2 charger policy. Values from Scion #421
 * 21a0c44ab69af06699ce0dfe3d57255094403286, Samsung starlte DTS.
 * Not a current entitlement or an active charging implementation. */
#ifndef HAKIOS_P127142_CHARGE_H
#define HAKIOS_P127142_CHARGE_H
#include <stdint.h>
#include <stdbool.h>
enum p142_source {P142_NONE,P142_SDP,P142_CDP,P142_DCP,P142_UNKNOWN};
enum {P142_INVALID=1u,P142_UNVERIFIED=2u,P142_HOT=4u,P142_COLD=8u,P142_FAULT=16u,P142_FULL=32u,P142_LOCKED=64u,P142_MODE=128u,P142_WDT=256u,P142_EXPIRED=512u};
struct p142_charge_in {
    bool valid,temp_valid,siop,host;
    uint8_t bc,st1,ok,dtls00,dtls01,dtls02,c00,c02,c04,c06,c09;
    int temp,soc,uv;
    uint64_t seconds;
};
struct p142_charge_state {bool hot,cold,full,reduced,fault,expired;unsigned absent;uint64_t last,charging_s;};
struct p142_charge_out {unsigned source,input_ma,charge_ma,actual_input_ma,actual_charge_ma,reason;bool allow_charge,wdt_expired;};
static inline unsigned p142_input_ma(uint8_t code){unsigned x=(code&127u)+1u;return (x<4?4:x)*25u;}
static inline unsigned p142_float_mv(uint8_t code){unsigned x=code&63u;return x<=4?4000+50*x:4200+10*(x-4);}
static inline unsigned p142_source_of(uint8_t bc){
    if(!(bc&128))return P142_NONE;
    unsigned type=bc&3,pr=(bc>>3)&7;
    if((type==1 && (bc&4)) || ((type==1 || type==2)&&pr>=1&&pr<=5))return P142_UNKNOWN;
    return type?type:P142_UNKNOWN;
}
static inline struct p142_charge_out p142_charge_step(struct p142_charge_state *s,const struct p142_charge_in *i){
    struct p142_charge_out o={0};
    if(!i->valid){s->absent=0;s->last=0;o.reason=P142_INVALID;return o;}
    o.actual_input_ma=p142_input_ma(i->c09);o.actual_charge_ma=(i->c02&63)*50u;
    o.source=p142_source_of(i->bc);
    unsigned chgin=(i->dtls00>>5)&3,bat=(i->dtls01>>4)&7,chg=i->dtls01&15,mode=i->c00&15;
    o.wdt_expired=chg==11;
    if(o.wdt_expired)o.reason|=P142_WDT;
    /* Both independent input witnesses must be absent twice; BC type
     * changes or an ambiguous sample cannot clear a fault. */
    if(o.source==P142_NONE && !(i->ok&64) && (i->st1>>4)==0 && chgin!=3){
        if(++s->absent>=2)*s=(struct p142_charge_state){.absent=2};
        s->last=0;o.reason|=P142_UNVERIFIED;return o;
    }
    s->absent=0;
    if(o.source==P142_NONE || !(i->ok&64) || chgin!=3 || (i->st1>>4)!=2)o.reason|=P142_UNVERIFIED;
    if(chgin==2 || bat==0 || bat==2 || bat==5 || chg==6 || chg==10 || p142_float_mv(i->c04)>4350 ||
       (i->temp_valid && i->temp>=4500))s->fault=true;
    if(s->fault)o.reason|=P142_FAULT;
    if(!i->temp_valid || i->temp< -3000 || i->temp>9000)o.reason|=P142_INVALID;
    if(i->temp_valid){
        if(i->temp>=4100)s->hot=true;else if(i->temp<=3900)s->hot=false;
        if(i->temp<=500)s->cold=true;else if(i->temp>=1000)s->cold=false;
        if(i->temp<=1500)s->reduced=true;else if(i->temp>=2000)s->reduced=false;
    }
    if(s->hot){o.reason|=P142_HOT;}
    if(s->cold){o.reason|=P142_COLD;}
    if(chg==4 || i->soc>=10000)s->full=true;
    else if(s->full && (i->uv<4280000 || i->soc<9800)){s->full=false;s->charging_s=0;}
    if(s->full)o.reason|=P142_FULL;
    if(s->last && i->seconds>=s->last && i->seconds-s->last<=40 && (i->c00&1) && chg<=3)s->charging_s+=i->seconds-s->last;
    s->last=i->seconds;
    if(s->charging_s>=(o.source==P142_SDP?36000u:18000u))s->expired=true;
    if(s->expired)o.reason|=P142_EXPIRED;
    if((i->c06&12)!=12)o.reason|=P142_LOCKED;
    if(mode!=4 && mode!=5)o.reason|=P142_MODE;
    /* Source policy maximum, not permission to raise actual input. Unknown
     * or USB host without verified CDP remains at a conservative 475mA.
     * Do not leave inherited limit unexamined just because battery is full. */
    static const unsigned input[]={0,475,1500,1800,500},charge[]={0,550,1500,2100,500};
    o.input_ma=input[o.source];o.charge_ma=charge[o.source];
    if(i->host && o.source!=P142_CDP && o.input_ma>475)o.input_ma=475;
    if(i->host && o.charge_ma>1500)o.charge_ma=1500;
    if(i->siop){if(o.input_ma>1200)o.input_ma=1200;if(o.charge_ma>1000)o.charge_ma=1000;}
    if(s->reduced && o.charge_ma>700)o.charge_ma=700;
    if(o.reason&(P142_INVALID|P142_UNVERIFIED|P142_FAULT))o.input_ma=0; /* no valid proposal */
    o.allow_charge=(o.reason&~P142_WDT)==0;
    if(!o.allow_charge)o.charge_ma=0;
    return o;
}
/* Transaction preview only. Actual source entitlement and reversible
 * register transaction are NOT established by BC classification. */
enum {P143_CHG_NO_ENTITLEMENT=1u,P143_CHG_NO_ROLLBACK=2u,P143_CHG_UNSAFE=4u,P143_CHG_WDT=8u};
struct p143_charge_plan {unsigned blockers,input_ma,charge_ma;uint8_t c00,c02,c09;bool change;};
static inline struct p143_charge_plan p143_charge_preview(const struct p142_charge_in *i,const struct p142_charge_out *o){
    struct p143_charge_plan p={.blockers=P143_CHG_NO_ENTITLEMENT|P143_CHG_NO_ROLLBACK,
        .c00=i->c00,.c02=i->c02,.c09=i->c09,.input_ma=o->actual_input_ma,.charge_ma=o->actual_charge_ma};
    if(o->wdt_expired)p.blockers|=P143_CHG_WDT;
    if(!i->valid || !i->temp_valid || !o->allow_charge || !o->input_ma || !o->charge_ma){
        p.blockers|=P143_CHG_UNSAFE;return p;
    }
    /* No raise, no enable, no watchdog kick; preserve unrelated bits. */
    if(o->input_ma>=100 && o->input_ma<o->actual_input_ma){
        p.c09=(i->c09&128u)|(uint8_t)(o->input_ma/25u-1u);p.input_ma=p142_input_ma(p.c09);
    }
    if(o->charge_ma<o->actual_charge_ma){
        p.c02=(i->c02&192u)|(uint8_t)(o->charge_ma/50u);p.charge_ma=(p.c02&63u)*50u;
    }
    p.change=p.c02!=i->c02 || p.c09!=i->c09;return p;
}
#endif
