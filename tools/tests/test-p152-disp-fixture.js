// Compile the actual park pulse and review functions against fake ACPM/MMIO.
const fs=require('fs'),path=require('path'),assert=require('assert');
const s=fs.readFileSync(path.join(__dirname,'../../drivers/soc/exynos/hakios.p127545_disp.h'),'utf8').replace(/\r\n/g,'\n');
function cut(a,b){const i=s.indexOf(a),j=s.indexOf(b,i+1);assert(i>=0&&j>i,a);return s.slice(i,j)}
const pre=String.raw`
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#define P545_NREG 2
#define HAKIOS_ACPM_CH_DVFS 0
struct channel{bool usable,buffer;} channels[1]={{true,false}};
struct p545_cmu_rates{unsigned disp;};
static unsigned bus_max,display,epoch,review_epoch,rate,sets;
static unsigned p545_disp_fault,p545_disp_pending,p545_disp_seen,p545_disp_restored;
static uint32_t p545_disp_base[2],p545_disp_live_raw[2];
static bool acpm_ready,p545_dvfs_uncertain,p545_disp_active,p545_disp_touched;
static bool closed,demand,guarded,idle,thermal,ready,link_ok,fail_lower,fail_restore,late_demand,uncertain_lower,stock_testing,stock_claimed;
static unsigned p152_disp_fault,p152_disp_qual,p152_disp_pending,p152_disp_epoch;
static unsigned p152_disp_attempts,p152_disp_pulses,p152_disp_refused,p152_disp_last,p152_disp_seen,p152_disp_restored;
static bool p152_disp_busy;
static int acpm_lock;
static void lck_mtx_lock(int *m){assert(*m==0);*m=1;}
static void lck_mtx_unlock(int *m){assert(*m==1);*m=0;}
static bool p545_disp_optin(void){return true;}
static bool p545_disp_closed(void){return closed;}
static bool p545_disp_close(void){if(closed)return false;closed=true;return true;}
static void p545_disp_open(void){closed=false;}
static bool p545_disp_demand(void){return demand;}
static bool p545_disp_table(void){return true;}
static bool p545_disp_snap(uint32_t *a,struct p545_cmu_rates *r){assert(closed || stock_testing);a[0]=rate;a[1]=0;r->disp=rate;return true;}
static bool hakios_p152_disp_claim(unsigned *reason){assert(!stock_claimed);*reason=0;stock_claimed=true;return true;}
static void hakios_p152_disp_release(void){assert(stock_claimed);stock_claimed=false;}
static bool p545_disp_rate_match(unsigned a,unsigned b){return a==b;}
static bool p545_disp_others_match(struct p545_cmu_rates r){return r.disp!=0;}
static bool p545_disp_domain_on(void){return true;}
static bool hakios_p148_guarded_off(void){return guarded && display==0;}
static bool hakios_p152_disp_idle(void){return idle;}
static unsigned hakios_p152_ready(void){return ready;}
static unsigned fake_state;
unsigned hakios_p152_state(void){return fake_state;}
static unsigned hakios_p1271463_thermal_stopped(void){return thermal;}
static unsigned hakios_display_requested_on(void){return display;}
static unsigned hakios_p152_park_epoch(void){assert(closed && rate==400000);return epoch;}
static unsigned hakios_p152_review_epoch(void){return review_epoch;}
static bool hakios_p152_park_link(void){assert(closed && rate==400000);return link_ok;}
static bool p545_disp_set_locked(unsigned want){
    assert(closed);sets++;p545_disp_touched=true;
    if(want==400000 && fail_restore)return false;
    rate=want;
    if(want!=400000 && fail_lower){if(uncertain_lower)p545_dvfs_uncertain=true;return false;}
    return true;
}
static bool p545_disp_wait_rate(unsigned want,bool stock){
    assert(closed);if(rate!=want)return false;
    if(stock)p545_disp_restored=rate;else p545_disp_seen=rate;
    return true;
}
#define NSEC_PER_MSEC 1000000ull
static uint64_t fake_ticks;
static uint64_t mach_absolute_time(void){return fake_ticks;}
static uint64_t deadline_us(unsigned us){return fake_ticks+(uint64_t)us*1000u;}
static void absolutetime_to_nanoseconds(uint64_t ticks,uint64_t *ns){*ns=ticks;}
static void delay_for_interval(unsigned n,uint64_t units){assert(acpm_lock==0);fake_ticks+=n*units;if(late_demand){demand=true;display=1;}}
static void delay(unsigned us){assert(us==20000);if(late_demand){demand=true;display=1;}}
`;
// Reset must follow the extracted production declarations, not precede them.
const reset=String.raw`
static void reset(void){
    bus_max=display=review_epoch=sets=0;epoch=1;rate=400000;
    p545_disp_fault=p545_disp_pending=p545_disp_seen=p545_disp_restored=0;
    acpm_ready=guarded=idle=ready=link_ok=true;
    p545_dvfs_uncertain=p545_disp_active=p545_disp_touched=closed=demand=thermal=fail_lower=fail_restore=late_demand=uncertain_lower=false;
    p152_disp_fault=p152_disp_qual=p152_disp_pending=p152_disp_epoch=p152_disp_attempts=p152_disp_pulses=p152_disp_refused=p152_disp_last=p152_disp_seen=p152_disp_restored=0;
    p152_disp_busy=false;
    p1522_hold_request=p1522_hold_pending=p1522_hold_qual=p1522_hold_samples=p1522_hold_elapsed=p1522_hold_last=0;
    fake_ticks=0;p1524_stock_qual=p1525_worker_qual=p1541_disp_diag_qual=fake_state=0;
    p1526_control_seq=p1526_control_cmd=p1526_control_ms=p1526_control_samples=p1526_control_ok=0;stock_testing=stock_claimed=false;
}
`;
const main=String.raw`
int main(void){
    reset();assert(p152_disp_pulse_locked(134000)&&sets==0&&!closed);
    assert(p152_disp_pulse_locked(200000)&&sets==2&&rate==400000&&!closed);
    assert(p152_disp_pending==200000 && p152_disp_qual==0 && p152_disp_seen==200000);
    display=1;review_epoch=2;hakios_p152_disp_review();assert(p152_disp_pending==200000);
    review_epoch=1;hakios_p152_disp_review();assert(p152_disp_pending==0 && p152_disp_qual==1);
    display=0;epoch=2;assert(p152_disp_pulse_locked(134000)&&sets==5&&rate==400000);
    assert(p152_disp_pending==134000&&p152_disp_seen==134000&&!closed);
    display=1;review_epoch=2;hakios_p152_disp_review();assert(p152_disp_qual==3);
    reset();ready=false;assert(p152_disp_pulse_locked(200000)&&sets==0&&!closed&&p1521_disp_phase==2&&p1521_disp_reason==D21_THERMAL);
    ready=true;assert(p152_disp_pulse_locked(200000)&&sets==2&&!closed&&!p1521_disp_reason);
    reset();idle=false;assert(p152_disp_pulse_locked(200000)&&sets==0&&!closed&&p1521_disp_reason==D21_OWNER);
    reset();link_ok=false;assert(p152_disp_pulse_locked(200000)&&sets==0&&!closed&&p1521_disp_phase==4&&p1521_disp_reason==D21_LINK);
    reset();thermal=true;assert(p152_disp_pulse_locked(200000)&&sets==0&&!closed);
    reset();fail_lower=true;assert(p152_disp_pulse_locked(200000)&&sets==2&&rate==400000&&!closed&&!p152_disp_pending);
    reset();late_demand=true;assert(p152_disp_pulse_locked(200000)&&sets==2&&rate==400000&&!closed&&!p152_disp_pending);
    reset();fail_lower=uncertain_lower=true;assert(!p152_disp_pulse_locked(200000)&&p152_disp_fault&&closed&&!p152_disp_busy);
    reset();fail_restore=true;assert(!p152_disp_pulse_locked(200000)&&p152_disp_fault&&closed&&!p152_disp_busy);
    reset();p152_disp_qual=3;p1522_hold_request=20000;p1540_trace_publish(200020,P1540_WAIT_ACPM,0,0,0,0,0,0);
    assert(p152_disp_pulse_locked(200000)&&sets==0&&!closed&&p1521_disp_reason==D21_ORDER);
    p1522_hold_request=5000;p1540_trace_publish(200005,P1540_WAIT_ACPM,0,0,0,0,0,0);lck_mtx_lock(&acpm_lock);
    assert(p152_disp_pulse_locked(200000)&&sets==2&&!closed&&p1522_hold_pending==5000&&p1522_hold_samples==100&&p1522_hold_elapsed==5000);
    lck_mtx_unlock(&acpm_lock);display=1;review_epoch=1;hakios_p152_disp_review();assert(p1522_hold_qual==1&&!p1522_hold_pending);
    display=0;epoch=2;p1522_hold_request=20000;p1540_trace_publish(200020,P1540_WAIT_ACPM,0,0,0,0,0,0);lck_mtx_lock(&acpm_lock);
    assert(p152_disp_pulse_locked(200000)&&sets==4&&!closed&&p1522_hold_pending==20000);
    lck_mtx_unlock(&acpm_lock);display=1;review_epoch=2;hakios_p152_disp_review();assert(p1522_hold_qual==3);
    display=0;epoch=3;p1522_hold_request=60000;p1540_trace_publish(200060,P1540_WAIT_ACPM,0,0,0,0,0,0);late_demand=true;lck_mtx_lock(&acpm_lock);
    assert(p152_disp_pulse_locked(200000)&&sets==6&&!closed&&!p1522_hold_pending&&p1522_hold_qual==3&&p1522_hold_elapsed==50);
    lck_mtx_unlock(&acpm_lock);
    puts("Rev15.2.2 actual park pulse/hold ladder, early wake, ordered visual qualification and rollback fence PASS");
    reset();stock_testing=true;
    assert(p1524_stock_control(60000)==EBUSY && !stock_claimed && !sets && !closed);
    assert(p1524_stock_control(20000)==0 && p1524_stock_qual==1 && !sets && !closed && !stock_claimed);
    assert(p1524_stock_control(60000)==0 && p1524_stock_qual==3 && !sets && !closed && !stock_claimed);
    reset();stock_testing=true;late_demand=true;
    assert(p1524_stock_control(20000)==EBUSY && !p1524_stock_qual && !sets && !closed && !stock_claimed);
    puts("Rev15.2.4 actual stock control ordering/no clock writes/early wake PASS (mock)");
    reset();ready=false;fake_state=2;
    assert(p1525_worker_control(60000)==EBUSY && !stock_claimed && !sets);
    assert(p1525_worker_control(20000)==0 && p1525_worker_qual==1 && !p1524_stock_qual && !sets && !closed);
    assert(p1526_control_seq==4 && p1526_control_cmd==410020 && p1526_control_ms>=20000 && p1526_control_samples>0 && p1526_control_ok==1);
    assert(p1525_worker_control(60000)==0 && p1525_worker_qual==3 && !p1524_stock_qual && !sets && !closed);
    assert(p1526_control_seq==6 && p1526_control_cmd==410060 && p1526_control_ms>=60000 && p1526_control_ok==1);
    reset();fake_state=2;late_demand=true;
    assert(p1525_worker_control(20000)==EBUSY && !p1525_worker_qual && !sets && !stock_claimed);
    reset();fake_state=3;
    assert(p1525_worker_control(20000)==EBUSY && !p1525_worker_qual && !sets);
    puts("Rev15.2.5 worker-only WARM control never qualifies clocks PASS (mock)");
    reset();stock_testing=true;
    assert(p1541_disp_control(430005)==EIO && !sets && !closed);
    p1524_stock_qual=p1525_worker_qual=1;
    assert(p1541_disp_control(420020)==0 && p1541_disp_diag_qual==1 && !sets && !closed);
    assert(p1526_control_samples==400 && p1526_control_cmd==420020);
    assert(p1541_disp_control(430005)==0 && p1541_disp_diag_qual==3 && !sets && !closed && !p152_disp_busy);
    assert(p1526_control_samples==100 && !p1522_hold_qual && !p152_disp_qual);
    assert(p1541_disp_control(440005)==0 && p1541_disp_diag_qual==7 && !sets && !closed && !p152_disp_busy);
    assert(p1526_control_samples==100 && p1526_control_cmd==440005);
    reset();stock_testing=true;p1524_stock_qual=p1525_worker_qual=p1541_disp_diag_qual=1;
    assert(p1541_disp_control(440005)==EIO && !sets && !closed && p1541_disp_diag_qual==1);
    reset();stock_testing=true;p1524_stock_qual=p1525_worker_qual=p1541_disp_diag_qual=1;late_demand=true;
    assert(p1541_disp_control(430005)==EIO && !sets && !closed && !p152_disp_busy && p1541_disp_diag_qual==1);
    puts("P1541 periodic stock samples and short gate control, demand abort, no clock writes PASS (mock)");
}
`;
assert(process.argv.length===3);
const trace=fs.readFileSync(path.join(__dirname,'../../drivers/soc/exynos/hakios.p1540_disp_trace.h'),'utf8');
const generated=pre+cut('static unsigned p1521_disp_reason,p1521_disp_phase;','/* A thermal stop is already latched').replace('#include "hakios.p1540_disp_trace.h"',trace)+cut('void hakios_p152_disp_review(void){','static bool p152_disp_pulse_locked')+cut('static bool p152_disp_pulse_locked','static int p152_disp_probe_sysctl')+cut('static void p1526_control_publish','static int p1522_disp_hold_sysctl')+reset+main;
const resetAt=generated.indexOf('static void reset(void){');
const holdAt=generated.indexOf('static unsigned p1522_hold_request,');
const samplesAt=generated.indexOf('static unsigned p1522_hold_samples,');
assert(holdAt>=0 && samplesAt>=0 && holdAt<resetAt && samplesAt<resetAt,'hold state declarations must precede reset');
fs.writeFileSync(process.argv[2],generated);
console.log('Rev15.2 DISP fixture generated; compile/run required');
