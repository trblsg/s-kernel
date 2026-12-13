/* Execute the actual input/rollback and raw-source headers against a
 * deterministic register bus. This is a portable transaction fixture,
 * not native kernel or electrical source-change qualification. */
#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include "../../drivers/power/max77705/hakios.p1549_policy.h"
#ifndef __unused
#define __unused __attribute__((unused))
#endif
#define MUIC 0x25
#define CHARGER 0x69
#define CHG_CNFG_00 0xb7
#define CHG_CNFG_06 0xbd
struct sysctl_oid {int unused;};
struct sysctl_req {void *newptr;};
static char mock_sysctl_out[512];
static int mock_out(struct sysctl_req *r,const void *data,size_t size){(void)r;assert(size<=sizeof(mock_sysctl_out));memcpy(mock_sysctl_out,data,size);return 0;}
#define SYSCTL_OUT(req,data,size) mock_out(req,data,size)
#define SYSCTL_PROC(parent,id,name,type,a,b,fn,fmt,desc) static int (*const name##_mock)(struct sysctl_oid *,void *,int,struct sysctl_req *) __unused=fn
static unsigned source69_rows;
static char source69_last[512];
static void say(const char *fmt,...) __attribute__((format(printf,1,2)));
static void say(const char *fmt,...){
    char line[1024];va_list ap;va_start(ap,fmt);
    int n=vsnprintf(line,sizeof(line),fmt,ap);va_end(ap);
    assert(n>=0 && (size_t)n<sizeof(line));
    if(!strncmp(line,"p1569-source:",13)){
        assert((size_t)n<sizeof(source69_last));
        memcpy(source69_last,line,(size_t)n+1);
        source69_rows++;
    }
    fputs(line,stdout);
}
struct hakios_battery_state {unsigned unused;};
struct p1549_snapshot {struct p142_charge_in i;uint8_t cc0,cc1,c12,pd0;bool cc_valid,c12_valid,pd_valid;uint64_t epoch;};
static struct p1549_snapshot hw,p1551_last_snapshot;
static struct p1549_state p1549_st;
static unsigned p1549_enabled=1,p1552_watch_cc,p1556_probe_allowed,raise_writes,down_writes;
static uint64_t p1552_cc_word,p1552_cc_at,p1549_last_kick,clock_ns,usb_identity;
static uint8_t cnfg12,pd1,pdmsg,sysmsg;
static uint64_t p1553_irq_word,p1553_irq_at,p1553_irq_events;
static unsigned p1553_irq_identity,p1553_irq_block;
static bool fail_raise,fail_down,bus_fail,profile68;
static uint64_t mach_absolute_time(void){return clock_ns;}
static void absolutetime_to_nanoseconds(uint64_t x,uint64_t *y){*y=x;}
static void nanoseconds_to_absolutetime(uint64_t x,uint64_t *y){*y=x;}
static int hottest=61000;
static int hakios_thermal_max_mc(void){return hottest;}
static unsigned hakios_p152_ready(void){return 1;}
static unsigned hakios_p152_state(void){return 0;}
static unsigned hakios_p1551_requested(void){return 1;}
static unsigned hakios_p1552_requested(void){return 1;}
static unsigned hakios_p1568_requested(void){return profile68;}
static uint64_t hakios_p1551_usb_identity(void){return usb_identity;}
static unsigned read8(uint8_t addr,uint8_t reg,uint8_t *out){
    if(bus_fail || addr!=CHARGER)return 1;
    switch(reg){
    case CHG_CNFG_00:*out=hw.i.c00;return 0;
    case CHG_CNFG_06:*out=hw.i.c06;return 0;
    case 0xc0:*out=hw.i.c09;return 0;
    case 0xc3:*out=cnfg12;return 0;
    default:return 1;
    }
}
static unsigned locked_read(uint8_t addr,uint8_t reg,uint8_t *out,uint32_t len){
    if(bus_fail || addr!=MUIC)return 1;
    if(reg==0x06 && len==3){out[0]=hw.i.st1;out[1]=sysmsg;out[2]=hw.i.bc;return 0;}
    if(reg==0x0a && (len==2 || len==4)){out[0]=hw.cc0;out[1]=hw.cc1;if(len==4){out[2]=pdmsg;out[3]=pd1;}return 0;}
    if(reg==0x00 && len==2){out[0]=3;out[1]=0x20;return 0;}
    if(reg==0x0e && len==4){out[0]=4;out[1]=0x20;out[2]=0x1c;out[3]=0xff;return 0;}
    return 1;
}
static unsigned charger_write(uint8_t reg,uint8_t value){
    assert(reg==0xc0);
    if(p142_input_ma(value)>p142_input_ma(hw.i.c09)){raise_writes++;hw.i.c09=value;return fail_raise?1u:0u;}
    down_writes++;if(fail_down)return 1;hw.i.c09=value;return 0;
}
static struct p1549_snapshot p1549_read(const struct hakios_battery_state *b,bool valid){
    (void)b;struct p1549_snapshot s=hw;s.i.seconds=clock_ns/1000000000ull;
    s.i.valid=valid && !bus_fail;s.cc_valid=!bus_fail;
    s.pd_valid=profile68 && !bus_fail;s.pd0=s.pd_valid?pdmsg:0;
    s.c12_valid=profile68 && !bus_fail;s.c12=s.c12_valid?cnfg12:0;
    return s;
}
static uint64_t p1549_epoch(uint8_t bc){return bc==hw.i.bc?hw.epoch:0;}
/* Mock the legacy manager's compare contract: no change in source or
 * relevant config, even when the post-read follows a successful write. */
static bool p1549_same(const struct p1549_snapshot *a,const struct p1549_snapshot *b){
    const struct p142_charge_in *x=&a->i,*y=&b->i;
    return x->valid && y->valid && a->cc_valid && b->cc_valid && a->epoch==b->epoch &&
        a->cc0==b->cc0 && a->cc1==b->cc1 && x->host==y->host && x->bc==y->bc && x->st1==y->st1 &&
        x->ok==y->ok && x->dtls00==y->dtls00 && x->dtls01==y->dtls01 && x->dtls02==y->dtls02 &&
        x->c00==y->c00 && x->c02==y->c02 && x->c04==y->c04 && (x->c06&~3u)==(y->c06&~3u) && x->c09==y->c09;
}
#include "../../drivers/power/max77705/hakios.p1552_source.h"
#include "../../drivers/power/max77705/hakios.p1551_input.h"
static struct hakios_battery_state battery;
static void observer(uint64_t gen){
    p1552_cc_word=p1552_watch_cc?((gen<<33)|(1ull<<32)|hw.i.bc|((uint64_t)hw.cc0<<8)|
        ((uint64_t)hw.cc1<<16)|((uint64_t)(pd1&0x90u)<<24)):0;
    p1552_cc_at=p1552_watch_cc?clock_ns:0;
    p1553_irq_word=(gen<<25)|(1ull<<24);p1553_irq_at=clock_ns;
}
static void reset(uint8_t bc,uint8_t cc0,uint8_t cc1,uint8_t limit){
    hw=(struct p1549_snapshot){.i={.valid=true,.temp_valid=true,.host=true,.bc=bc,.st1=0x2f,.ok=0xdf,
        .dtls00=0xe0,.dtls01=0x33,.dtls02=0,.c00=0x15,.c02=0x49,.c04=0x13,.c06=0x0c,.c09=limit,
        .temp=3496,.soc=9896,.uv=4228750},.cc0=cc0,.cc1=cc1,.cc_valid=true,.epoch=1};
    p1549_st=(struct p1549_state){0};p1552_input_profile=true;p1553_input_profile=false;p1556_input_profile=p1558_input_profile=p1559_input_profile=p1562_input_profile=false;hottest=61000;p1556_renewals=p1556_detail=p1556_sessions=p1556_probe_allowed=0;
    p1553_lifecycle=(struct p1553_lifecycle){0};p1553_irq_identity=1;p1553_irq_block=0;pdmsg=0;sysmsg=5;
    clock_ns=100000000000ull;usb_identity=3;cnfg12=0x60;pd1=0;fail_raise=fail_down=bus_fail=false;
    profile68=false;source69_rows=0;source69_last[0]=0;
    raise_writes=down_writes=0;p1552_watch_cc=0;p1552_cc_word=p1552_cc_at=0;
    p1551_used=p1551_active=p1551_raised=p1551_rollback_attempted=p1551_rollback_verified=p1551_fault=false;
    p1551_stable=p1551_guard=p1551_ma=0;
    p1551_candidate_epoch=p1551_candidate_usb=p1551_lease_usb=0;p1552_candidate_cc_epoch=p1552_lease_cc_epoch=0;
    p1551_deadline_at=p1551_last_monitor=0;
}
static void admit(void){
    for(unsigned k=0;k<4;k++){
        clock_ns+=5000000000ull;p1551_battery_at=clock_ns;p1549_last_kick=clock_ns/1000000000ull;
        observer(1);p1551_last_snapshot=p1549_read(&battery,true);p1551_try(&battery,true);
    }
}
int main(void){
    reset(0x82,0,8,0x13);admit();
    assert(!raise_writes && !p1551_used && p1551_guard==260u && !p1552_watch_cc);
    reset(0x82,0x51,0,0x13);admit();
    assert(raise_writes==1 && p1551_active && hw.i.c09==0x23 && p1549_st.input_path==1);
    clock_ns+=250000000ull;observer(2);p1551_monitor(&battery,true);
    assert(!p1551_active && p1551_rollback_verified && hw.i.c09==0x12 && down_writes==1);
    admit();assert(raise_writes==1);
    reset(0x81,0x61,0,0x12);admit();
    assert(p1551_active && raise_writes==1 && p1549_st.input_path==2);
    clock_ns+=250000000ull;observer(1);p1551_monitor(&battery,true);assert(p1551_active);
    usb_identity=5;clock_ns+=250000000ull;observer(1);p1551_monitor(&battery,true);
    assert(p1551_rollback_verified && !p1551_active && hw.i.c09==0x12);
    reset(0x81,0x51,0,0x12);admit();assert(!raise_writes && !p1551_used);
    reset(0x82,0x51,0,0x13);pd1=0x80;admit();assert(!raise_writes && !p1551_used);
    reset(0x82,0x51,0,0x13);cnfg12=0x40;admit();assert(!raise_writes && (p1551_guard&32));
    reset(0x82,0x51,0,0x13);fail_raise=true;admit();
    assert(p1551_fault && p1551_rollback_verified && !p1551_active && hw.i.c09==0x12);
    reset(0x82,0x51,0,0x13);admit();fail_down=true;
    clock_ns+=1000000000ull;observer(1);p1551_monitor(&battery,true);
    assert(p1551_fault && p1549_st.io_fault && p1551_rollback_attempted && !p1551_rollback_verified && p1551_ma==0);
    assert(hw.i.c09==0x23); /* unknown/unsafe limit, not claimed restored */
    admit();assert(raise_writes==1 && down_writes==1);
    puts("PASS P1552 actual input headers: blocked real tuple, CDP/Rp write, generation rollback, ambiguous raise and rollback failure");
    reset(0x82,0,8,0x13);p1553_input_profile=true;admit();
    assert(!raise_writes && !p1551_used && p1551_guard==260u);
    hw.cc0=0x71;pdmsg=0x19;admit();
    assert(!raise_writes && p1553_lifecycle.blocked && p1553_lifecycle.hardreset_edges==1);
    reset(0x82,0x51,0,0x13);p1553_input_profile=true;admit();
    assert(p1551_active && raise_writes==1);
    clock_ns+=250000000ull;observer(1);p1553_irq_word=(2ull<<25)|(1ull<<24);
    p1551_monitor(&battery,true);
    assert(!p1551_active && p1551_rollback_verified && hw.i.c09==0x12);
    admit();assert(raise_writes==1);
    reset(0x82,0x51,0,0x13);p1553_input_profile=true;p1553_irq_identity=0;admit();
    assert(!raise_writes && !p1551_used);
    reset(0x82,0x51,0,0x13);p1553_input_profile=true;admit();
    pdmsg=0x19;clock_ns+=250000000ull;observer(1);p1551_monitor(&battery,true);
    assert(!p1551_active && p1551_rollback_verified && p1553_lifecycle.blocked);
    puts("PASS P1553 observed lifecycle, fresh IRQ generation and no rearm");
    reset(0x82,0,8,0x13);p1553_input_profile=p1556_input_profile=p1558_input_profile=true;p1553_irq_block=1;admit();
    assert(!raise_writes && !p1551_used && p1553_irq_block && p1556_detail==5u && p1556_probe_allowed==2u);
    pdmsg=0x19;admit();assert(!raise_writes && !p1556_probe_allowed && p1553_irq_block);
    puts("PASS P1558 diagnostic permission separate from raise quarantine");
    reset(0x82,0,8,0x13);p1553_input_profile=p1556_input_profile=p1558_input_profile=p1559_input_profile=true;hottest=68000;admit();
    assert(!raise_writes && !p1551_used && p1556_probe_allowed==3u && (p1551_guard&64u));
    hottest=70000;admit();assert(!raise_writes && !p1556_probe_allowed && (p1559_audit_battery_reason&64u));
    hottest=68000;p1553_irq_block=1;admit();assert(!raise_writes && !p1556_probe_allowed && (p1559_audit_battery_reason&512u));
    struct sysctl_req read_req={0},write_req={.newptr=&battery};
    assert(p1559_cc_battery(NULL,NULL,0,&read_req)==0);
    assert(strstr(mock_sysctl_out,"reason=512 request=0 scope=read_only_battery_gate"));
    assert(p1559_cc_battery(NULL,NULL,0,&write_req)==EPERM);
    assert(!raise_writes && !p1556_probe_allowed);
    puts("PASS P1559 actual battery sysctl declaration, readback and write denial");
    p1562_input_profile=true;admit();
    assert(p1556_probe_allowed==2 && !p1559_audit_battery_reason && !raise_writes && p1553_irq_block);
    hottest=70000;admit();assert(!p1556_probe_allowed && !raise_writes);
    hottest=68000;hw.cc1=0xa;admit();assert(!p1556_probe_allowed && !raise_writes);
    puts("PASS P1562 isolated quarantine diagnostic gate without raise");
    puts("PASS P1559 independent early read request never grants current");
    reset(0x82,0,8,0x13);p1553_input_profile=p1556_input_profile=true;admit();
    assert(!raise_writes && !p1551_used && p1552_watch_cc && (p1556_detail&1u) && p1556_probe_allowed);
    assert(!(p1556_detail&2u) && !(p1556_detail&4u));
    hw.cc0=0x71;pdmsg=0x19;admit();
    assert(!raise_writes && p1553_lifecycle.blocked && (p1556_detail&32u) && !p1556_probe_allowed);
    reset(0x82,0x51,0,0x13);p1553_input_profile=p1556_input_profile=true;
    p1549_st.attached=true;p1549_st.session_start=100;admit();assert(p1551_active && raise_writes==1);
    clock_ns=p1551_deadline_at;p1551_last_monitor=clock_ns-250000000ull;
    p1551_battery_at=clock_ns;p1549_last_kick=clock_ns/1000000000ull;observer(1);
    p1551_monitor(&battery,true);
    assert(p1551_active && p1556_renewals==1 && raise_writes==1 && down_writes==0 && p1551_deadline_at>clock_ns);
    clock_ns=(p1549_st.session_start+18000ull)*1000000000ull;
    p1551_last_monitor=clock_ns-250000000ull;p1551_battery_at=clock_ns;p1549_last_kick=clock_ns/1000000000ull;observer(1);
    p1551_monitor(&battery,true);
    assert(!p1551_active && p1551_rollback_verified && hw.i.c09==0x12 && p1556_renewals==1);
    reset(0x82,0x51,0,0x13);p1553_input_profile=p1556_input_profile=true;
    p1549_st.attached=true;p1549_st.session_start=100;admit();assert(p1551_active);
    clock_ns=p1551_deadline_at;p1551_last_monitor=clock_ns-250000000ull;
    p1551_battery_at=clock_ns;p1549_last_kick=clock_ns/1000000000ull;observer(2);
    p1551_monitor(&battery,true);
    assert(!p1551_active && p1551_rollback_verified && !p1556_renewals);
    /* A closed healthy lease is not re-admitted on the same cable.
     * Two confirmed absence samples and a dry detached CC can release
     * the budget for a new session. A boot fault cannot. */
    admit();assert(raise_writes==1 && p1551_used);
    hw.i.bc=0;hw.i.st1=0;hw.i.ok=0;hw.i.dtls00=0;hw.cc0=0;hw.cc1=8;
    usb_identity=4;p1549_st.attached=false;p1549_st.absent=2;
    p1551_last_snapshot=p1549_read(&battery,true);p1553_irq_block=1;
    p1551_try(&battery,true);assert(p1551_used && p1556_sessions==0);
    p1553_irq_block=0;p1551_try(&battery,true);assert(!p1551_used && p1556_sessions==1 && raise_writes==1);
    hw.i.bc=0x82;hw.i.st1=0x2f;hw.i.ok=0xdf;hw.i.dtls00=0xe0;
    hw.cc0=0x51;hw.cc1=0;usb_identity=5;hw.epoch=2;p1549_st.attached=true;p1549_st.absent=0;
    p1549_st.session_start=clock_ns/1000000000ull;admit();
    assert(p1551_active && raise_writes==2);
    puts("PASS P1556 independent observation, verified renewal, session cap, detach and fault containment");
    /* Legacy profile: no P1569 source rows; same refusal. */
    reset(0x82,0,8,0x13);admit();
    assert(!source69_rows && !raise_writes && p1551_guard==260u);
    /* c68 healthy no-attach tuple: telemetry is not a new grant.
     * Exercise the real header's 30s rate limit and PD validity. */
    reset(0x82,0,8,0x13);profile68=true;admit();
    assert(source69_rows==1 && !raise_writes && !p1551_used && p1551_guard==260u);
    assert(strstr(source69_last,"guard=260") && strstr(source69_last,"pd=00 pd_valid=1 wired=1 path=0"));
    admit();assert(source69_rows==2 && !raise_writes);
    pdmsg=0x19;hw.cc0=0x71;admit();admit();
    assert(source69_rows>=3 && strstr(source69_last,"pd=19 pd_valid=1") && !raise_writes);
    bus_fail=true;admit();
    assert(source69_rows>=4 && strstr(source69_last,"pd_valid=0") && !raise_writes);
    /* Valid coherent source still follows original admission/rollback. */
    reset(0x82,0x51,0,0x13);profile68=true;p1553_input_profile=true;admit();
    assert(source69_rows && p1551_active && raise_writes==1);
    clock_ns+=250000000ull;observer(2);p1551_monitor(&battery,true);
    assert(!p1551_active && p1551_rollback_verified && down_writes==1 && hw.i.c09==0x12);
    puts("PASS P1569 source witness profile gating, PD validity, rate limit, no-attach denial and unchanged coherent rollback");
    return 0;
}
