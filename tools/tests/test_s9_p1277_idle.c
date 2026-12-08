/* Compile the actual automatic owner against deterministic fake clock,
 * UFS, PMIC, and lease consumers. No real device operations. */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <stdarg.h>
#define __unused __attribute__((unused))
#define LCK_GRP_DECLARE(n,s) int n
#define LCK_MTX_DECLARE(n,g) int n
#define SYSCTL_PROC(...)
#define P1277_ADMISSION(enter,legacy) do{if((enter)&&(legacy)&&(p1277_auto_blocks() || p1533_busy()))return EBUSY;}while(0)
#define SYSCTL_OUT(req,p,n) (0)
#define P127_MASK 1023u
#define P127_FLOOR(m) (((m)>>4)&7u)
#define P127545_COMPOSITE 69u
#define SCION_BIG_CORES 4
#define LEVELS_MOST 16
#define HAKIOS_ACPM_PMIC_PMIC 0
struct sysctl_oid{int unused;}; struct sysctl_req{void *newptr;};
static int sysctl_io_number(struct sysctl_req*r,int a,size_t n,int*b,void*c){(void)r;(void)a;(void)n;(void)b;(void)c;return 0;}
static void lck_spin_lock(int*p){(void)p;}
static void lck_spin_unlock(int*p){(void)p;}
static bool lck_mtx_try_lock(int*p){(void)p;return true;}
static void lck_mtx_unlock(int*p){(void)p;}
static uint64_t tick=100000, fault_seq;
/* Model the governor's real awake-pilot state, not an always-false stub. */
static uint32_t p1533_phase;
static bool p1533_busy(void){unsigned s=__atomic_load_n(&p1533_phase,__ATOMIC_ACQUIRE);return (s>=1 && s<=3)||s==6;}
static uint64_t p1277_auto_lease,hakios_p127_lease,hakios_p125_lease,hakios_p126_lease,hakios_p1274_deadline,p124_cpu_until,hakios_p1273_offline_duration;
static uint32_t p1277_auto_permission=1,p1277_auto_enabled=1,p1277_active_enabled,p1277_active_permission,p1277_g2_permission,p1277_psci_permission;
static uint32_t hakios_p12753_busy,p12_cpu_mode,p8_big_cap_khz,hakios_p1273_offline_fixed,hakios_p1273_trace_state,p1273_cap_state,hakios_p1273_gate_watch;
static uint32_t hakios_p127_reason,hakios_p1273_last_stop_reason,hakios_p1274_trace_late,hakios_p12710_last_stop_subreason;
static uint64_t hakios_p1273_trace_generation,hakios_p1273_trace_trigger;
#define P142_RING 1024u
struct p142_run {uint64_t seq,lease,end,ticks,tid,task;uint32_t pid,kind;};
static struct p142_run hakios_p127142_runs[8][P142_RING];
static uint64_t hakios_p127142_head[8],hakios_p127142_frozen,hakios_p127143_nested[8];
static uint32_t hakios_p127142_burst_enabled;
static bool hakios_p1273_trace_arm(uint64_t now,uint64_t until,uint64_t span){
    assert(until>now && span);if(hakios_p1273_trace_state)return false;
    hakios_p1273_trace_state=2;hakios_p1273_trace_generation++;hakios_p1273_trace_trigger=0;return true;
}
static void hakios_p1273_trace_stop(unsigned reason,uint64_t now){(void)reason;(void)now;hakios_p1273_trace_state=4;}
static unsigned p125_thermal_reason(void){return 0;}
static uint64_t hakios_p1273_last_stop_lease,hakios_p127_abox[4],touch_last=1,hakios_p1527_stop_seq;
static bool p124_enabled=true,gov_running=true,ocp_on,ufs_safe=true,ufs_busy=false,quiet=true,display_on=true,panel_owner=false,panel_compatible=false;
static unsigned gov_policy=2,big_cores=4,hakios_cpu_exit_mask,p1273_gate_phase;
static int p1273_gate_lock,p12752_lock,temperature=61000,pmic_error;
static unsigned p12752_idle_mode;
static bool bad_table,wrong_rate;
struct cluster{unsigned online,sum_now,cur,touch_khz,frame_khz,scion_touch,boost_floor;} clusters[2]={{4,0,1053000,1456000,0},{4,0,650000,1800000,1200000}};
#include "../../drivers/power/exynos/hakios.p12781_active.h"
static bool p12781_profile=true,p1279_profile=true,p1463_repair_boot;
static int p1277_admission_lock;
static uint64_t p12781_tail_hits,p12781_tail_bypass,p12_tail_reason[2][7],p12_tail_decisions[2],hakios_p127543_stop_at;
static uint32_t p12_big_touch,p12_big_frame,hakios_p12712_last_ufs_state,p13_big_off_cap;
static uint64_t p13_big_cap_hits;
static bool fake_floor_fenced,fake_floor_ack,fake_floor_expired;
static bool p13_ufs_block_floor(void){return fake_floor_fenced;}
static bool p13_ufs_can_bypass(uint64_t lease,uint64_t now){(void)now;return (lease&P127_MASK)==69 && fake_floor_ack;}
static bool p13_ufs_suspend_expired(uint64_t now){(void)now;return fake_floor_expired;}
#define NSEC_PER_MSEC 1000000ull
static void absolutetime_to_nanoseconds(uint64_t t,uint64_t *n){*n=t;}
static uint64_t p1277_boost_span(void){return 150*NSEC_PER_MSEC;}
static uint64_t p1277_burst_span(void){return 60*NSEC_PER_MSEC;}
static bool p1277_active_now(void){return false;}
static unsigned p1277_touch_floor(struct cluster *c,unsigned f){(void)c;return f;}
static uint64_t mach_absolute_time(void){return tick;}
static uint64_t p1274_ticks_ms(unsigned ms){return (uint64_t)ms*1024;}
static bool hakios_p123_input_quiet(uint64_t n){(void)n;return quiet;}
static int hakios_display_requested_on(void){return display_on;}
static bool hakios_p124_ufs_safe(void){return ufs_safe;}
static bool hakios_p124_ufs_busy(void){return ufs_busy;}
static bool hakios_p12713_ufs_untracked(void){return ufs_busy;}
static uint64_t fake_ufs_gen;
static uint64_t hakios_p150_ufs_generation(void){return fake_ufs_gen;}
static void hakios_p150_ufs_report(uint64_t lease,uint64_t at,void (*owner)(uint32_t,uint64_t)){
    (void)lease;(void)at;(void)owner;
}
static bool wifi_pending;
static bool hakios_p12713_wifi_pending(void){return wifi_pending;}
static int hakios_exynos_tmu_zone_mc(int z){(void)z;return temperature;}
static int hakios_battery_temperature(void){return 36;}
static unsigned hakios_exynos_tmu_age_ms(void){return 10;}
static unsigned fake_thermal_state,fake_thermal_stop;
unsigned hakios_p152_state(void){return fake_thermal_state;}
unsigned hakios_p1271463_thermal_stopped(void){return fake_thermal_stop;}
bool hakios_p148_guarded_off(void){return !display_on;}
static bool hakios_p9_panel_auto_on(void){return panel_owner;}
bool hakios_p1277_panel_auto_compatible(void){return panel_compatible;}
static unsigned driver_owner;
static bool driver_qualified=true,driver_fail_begin,driver_fail_end,driver_live=true;
static bool hakios_p545_mfc_restored(void){return driver_owner!=1;}
static bool hakios_p545_cam_restored(void){return driver_owner!=2;}
static bool hakios_p545_disp_restored(void){return driver_owner<3;}
static bool fake_begin(unsigned m,uint64_t until){assert(until>tick && !driver_owner);if(driver_fail_begin)return false;driver_owner=m;return true;}
static bool fake_end(unsigned m){if(driver_fail_end || driver_owner!=m)return false;driver_owner=0;return true;}
static bool hakios_p127545_mfc_qualified(void){return driver_qualified;}
static unsigned probe_result=1;
static unsigned hakios_p12713_mfc_probe(void){if(probe_result==1)driver_qualified=true;return probe_result;}
static bool hakios_p127545_mfc_probe(void){return hakios_p12713_mfc_probe()==1;}
static bool hakios_p127545_cam_qualified(void){return driver_qualified;}
static bool hakios_p545_disp_qualified(unsigned m){return driver_qualified && (m==200000 || m==134000);}
static bool hakios_p127545_mfc_begin(uint64_t u){return fake_begin(1,u);}
static bool hakios_p127545_cam_begin(uint64_t u){return fake_begin(2,u);}
static bool hakios_p545_disp_begin(unsigned m,uint64_t u){return fake_begin(m==200000?3:4,u);}
static bool hakios_p127545_mfc_end(void){return fake_end(1);}
static bool hakios_p127545_cam_end(void){return fake_end(2);}
static bool hakios_p545_disp_end(void){return driver_owner>=3 && fake_end(driver_owner);}
static bool hakios_p127545_mfc_live(void){return driver_owner==1 && driver_live;}
static bool hakios_p127545_cam_live(void){return driver_owner==2 && driver_live;}
static bool hakios_p545_disp_live(void){return driver_owner>=3 && driver_live;}
static bool p12754_optin(void){return true;}
static bool p1273_gate_enabled(void){return true;}
static bool p127542_g2_safe(void){return display_on;}
static bool p1273_gate_idle(void){return hakios_p127_lease==0 && !hakios_p12753_busy;}
static void p1273_gate_refresh_locked(uint64_t n){(void)n;}
static uint64_t p1273_gate_faults(void){return fault_seq;}
static bool p127_floor_safe(unsigned m){return P127_FLOOR(m)>0 && P127_FLOOR(m)<=4 && !ufs_busy && ufs_safe;}
static unsigned hakios_p127_mode(void){return hakios_p127_lease&P127_MASK;}
static bool p1277_auto_blocks(void){return p1277_auto_enabled || p1277_auto_lease;}
static bool hakios_p127_stop_owned(uint64_t v,unsigned reason){
    if(!v || hakios_p127_lease!=v)return false;
    hakios_p127_lease=0;hakios_p1273_last_stop_lease=v;hakios_p127_reason=hakios_p1273_last_stop_reason=reason;
    hakios_p12710_last_stop_subreason=0;hakios_p127543_stop_at=tick;hakios_p1527_stop_seq++;
    return true;
}
static bool hakios_p12710_stop_owned(uint64_t v,unsigned reason,unsigned subreason){
    if(!hakios_p127_stop_owned(v,reason))return false;
    hakios_p12710_last_stop_subreason=subreason;return true;
}
static unsigned p142_mock_owner_n,p142_mock_pid;static uint64_t p142_mock_ticks;
static int say(const char*f,...){
    if(!strncmp(f,"p127142-owner:",14)){
        va_list ap;va_start(ap,f);(void)va_arg(ap,unsigned long long);(void)va_arg(ap,unsigned);(void)va_arg(ap,unsigned);
        p142_mock_pid=va_arg(ap,unsigned);(void)va_arg(ap,unsigned long long);(void)va_arg(ap,unsigned long long);(void)va_arg(ap,unsigned);
        p142_mock_ticks=va_arg(ap,unsigned long long);p142_mock_owner_n++;va_end(ap);
    }return 0;
}
static unsigned hakios_acpm_dvfs_table(unsigned i,uint32_t*k,uint32_t*v,unsigned n,int(*log)(const char*,...)){
    (void)i;(void)n;(void)log;
    const uint32_t khz[]={949000,832000,715000,598000},uv[]={731250,700000,668750,637500};
    memcpy(k,khz,sizeof(khz));memcpy(v,uv,sizeof(uv));if(bad_table)v[3]++;return 4;
}
static int hakios_acpm_pmic_read(int i,int addr,uint8_t*v){
    (void)i;(void)addr;
    const uint8_t vals[]={69,64,59,54};
    unsigned f=P127_FLOOR(hakios_p127_mode());
    if(!f || f>4)return 1;
    *v=vals[f-1];return pmic_error;
}
static uint32_t measure_mhz(struct cluster*c){return wrong_rate?0:c->cur/1000;}
static bool p1273_rate_matches(unsigned m,unsigned c){return m*1000==c;}
/* Portable report adapter: no native BSD proc/task APIs in this fixture.
 * Fail closed rather than invent a process name for a recorded identity. */
static bool hakios_p149_owner_name(uint32_t pid,uint64_t identity,char *out,unsigned size){
    (void)pid;(void)identity;
    if(out && size)out[0]=0;
    return false;
}
#include "../../drivers/power/exynos/hakios.p1277_idle.h"
static void advance(unsigned ms){
    tick+=p1274_ticks_ms(ms);
    unsigned mode=hakios_p127_mode(),f=P127_FLOOR(mode);
    static const unsigned rates[]={1053000,949000,832000,715000,598000};
    clusters[0].cur=rates[f];
    p1277_auto_tick(tick);
}
static void reset(void){
    p1277_auto_state=P77_WAIT;p1277_auto_stage=p1277_auto_fault=p1277_auto_samples=p1277_auto_retries=p1277_auto_abox_ok=0;
    p1277_auto_quiet=p1277_auto_started=p1277_auto_sample_at=p1277_auto_restore_until=0;
    p1277_auto_table_ok=p1277_auto_stage_pass=p1277_auto_was_active=false;
    p1525_cooldown=p1525_budget=p1525_starts=p1525_restores=p1525_samples=p1525_last_mode=p1525_last_reason=0;
    p1526_cool_retry_used=p1526_cool_retries=p1526_cool_sub=p1526_cool_warm=0;
    p1526_cool_deadline=p1526_cool_guard_lease=p1526_cool_guard_at=p1526_cool_guard_sums=0;
    p1527_cool_last_token=p1527_cool_stop_before=p1527_cool_stop_at=p1527_cool_io_gen=0;
    p1527_cool_native=p1527_cool_native_retries=p1527_cool_gen_resets=p1527_cool_fresh_stops=0;
    hakios_p127543_stop_at=hakios_p1527_stop_seq=p1527_cool_seq=p1527_cool_seq_before=0;
    p1529_var_opt=p1529_var_budget=p1529_var_hints=p1529_var_stops=p1529_var_restores=0;
    p1529_var_token=p1529_var_seq=p1529_var_at=0;
    p1530_var_last_hint=p1530_work_until=0;
    p1530_var_attempt_budget=p1530_var_refused=p1530_var_rate=p1530_var_exhausted=0;
    p1530_var_entries=p1530_var_lock_busy=p1530_work_gen=p1530_work_cmd=p1530_work_state=0;
    p1533_phase=0;
    fake_thermal_state=fake_thermal_stop=0;temperature=61000;
    p12710_backoff_reset();p12710_transient_aborts=p12710_last_subreason=p12710_active_samples=0;
    p150_fast_opt=p150_fast_budget=p150_fast_count=0;p150_fast_quiet=p150_fast_last=p150_fast_io_gen=fake_ufs_gen=0;p1523_ufs_quiet_ms=1500;
    p152_cpu_opt=p152_cpu_budget=p152_cpu_count=0;p152_cpu_quiet=0;
    hakios_p12712_last_ufs_state=0;
    p1279_auto_pending=false;p1277_auto_enabled=1;p1277_auto_lease=hakios_p127_lease=0;
    p1277_l2_request=p1277_l2_module=p1277_l2_state=p1277_l2_result=p1277_l2_samples=0;
    p12_mfc_request=p12_mfc_owned=p12_mfc_fault=p12_mfc_windows=p12_mfc_probe_ok=0;p12_mfc_quiet=p12_mfc_deadline=0;
    fake_floor_fenced=fake_floor_ack=fake_floor_expired=false;p13_floor_ticks=p13_suspend_ticks=0;
    p12_idle_last=p12_off_ticks=p12_active_ticks=p12_eligible_ticks=p12_eligible_active_ticks=0;p12_abort_cpu=p12_abort_ufs=p12_abort_input=p12_abort_thermal=0;
    driver_owner=0;driver_qualified=driver_live=true;driver_fail_begin=driver_fail_end=false;probe_result=1;p13_mfc_busy=p13_mfc_last=0;
    panel_owner=panel_compatible=false;
    p1277_burst_request=p1277_burst_owned=0;
    p1277_burst_since=p1277_burst_trigger=p1277_burst_until=0;
    hakios_p1273_trace_state=hakios_p1274_trace_late=0;clusters[0].sum_now=clusters[1].sum_now=0;
    memset(hakios_p127_abox,0,sizeof(hakios_p127_abox));
    wifi_pending=false;display_on=false;ufs_safe=true;ufs_busy=false;quiet=true;bad_table=false;wrong_rate=false;pmic_error=0;fault_seq=0;
}
static void start_trial(void){advance(1);advance(3000);assert(p1277_auto_state==P77_TRIAL);}
int main(void){
    /* Every busy/fault phase blocks OFF qualification; completed/aborted
     * terminal phases do not block the normal admission path. */
    for(unsigned phase=0;phase<=6;phase++){
        reset();p1533_phase=phase;
        bool blocked=(phase>=1 && phase<=3)||phase==6;
        assert(p1533_busy()==blocked);
        advance(1);advance(3000);
        assert(blocked?!hakios_p127_lease:(p1277_auto_state==P77_TRIAL && hakios_p127_lease));
    }
    reset();start_trial();p1533_phase=2;advance(1);assert(!hakios_p127_lease);
    puts("P1533 awake phase interlock: admission and active OFF lease revocation PASS (mock)");
    reset();p1277_auto_enabled=0;p1279_auto_pending=true;hakios_p12753_busy=1;p1279_auto_admit();assert(p1279_auto_pending&&!p1277_auto_enabled);hakios_p12753_busy=0;p1279_auto_admit();assert(!p1279_auto_pending&&p1277_auto_enabled);p1277_auto_enabled=0;p1279_auto_admit();assert(!p1277_auto_enabled);puts("Rev9 admission: busy refusal, one-shot enable, no rearm PASS");
    reset();display_on=true;advance(6000);assert(!hakios_p127_lease);
    display_on=false;ufs_safe=false;advance(6000);assert(!hakios_p127_lease);
    ufs_safe=true;ufs_busy=true;advance(6000);assert(!hakios_p127_lease);
    ufs_busy=false;
    for(unsigned stage=0;stage<4;stage++){
        start_trial();assert(p1277_auto_stage==stage);
        advance(3000);assert(p1277_auto_samples==1);
        advance(3000);assert(!hakios_p127_lease);
        advance(1);assert(p1277_auto_state==P77_RESTORE);
        advance(2000);assert(p1277_auto_stage==stage+1 && !p1277_auto_lease);
    }
    start_trial();hakios_p127_abox[0]++;hakios_p127_abox[2]++;
    advance(3000);assert(!hakios_p127_lease);hakios_p127_abox[1]++;
    advance(1);advance(2000);assert(p1277_auto_state==P77_READY && p1277_auto_abox_ok);
    advance(1);advance(3000);assert(p1277_auto_state==P77_ACTIVE && hakios_p127_mode()==69);
    uint64_t old=hakios_p127_lease;
    advance(95000);assert(hakios_p127_lease!=old && hakios_p127_mode()==69);
    display_on=true;advance(1);assert(!hakios_p127_lease);advance(1);advance(2000);assert(!p1277_auto_lease);
    reset();p12752_idle_mode=1;advance(1);advance(3000);assert(!hakios_p127_lease);p12752_idle_mode=0;
    reset();start_trial();ufs_busy=true;advance(1);assert(!hakios_p127_lease);ufs_busy=false;advance(1);advance(2000);assert(!p1277_auto_lease && p1277_auto_stage==0);
    assert(p12710_last_subreason==1 && p12710_backoff_s==15 && p1277_auto_retries==0);
    advance(14000);assert(!hakios_p127_lease);advance(1000);advance(3000);assert(p1277_auto_state==P77_TRIAL);
    clusters[0].sum_now=200;advance(1);assert(!hakios_p127_lease);clusters[0].sum_now=0;advance(1);advance(2000);
    assert(p12710_last_subreason==2 && p12710_backoff_s==30 && p1277_auto_retries==0);
    advance(30000);advance(3000);assert(p1277_auto_state==P77_TRIAL);
    ufs_busy=true;clusters[0].sum_now=200;advance(1);ufs_busy=false;clusters[0].sum_now=0;advance(1);advance(2000);
    assert(p12710_last_subreason==3 && p12710_backoff_s==60 && p1277_auto_retries==0 && p12710_transient_aborts==3);
    advance(60000);advance(3000);assert(p1277_auto_state==P77_TRIAL);
    advance(3000);advance(3000);advance(1);advance(2000);assert(p1277_auto_stage==1 && p12710_backoff_s==0);
    puts("Rev10 transient backoff 15/30/60, lease subreason, successful stage reset PASS (mock)");
    /* Model an actual completed rollback, not simply an enabled flag. */
    reset();p1277_auto_stage=5;p1277_auto_state=P77_READY;
    p1277_auto_last_reason=8;p12710_last_subreason=1;
    hakios_p12712_last_ufs_state=10;p150_fast_opt=1;p150_fast_budget=4;
    p12710_backoff(tick);
    advance(1);advance(1000);assert(!p150_fast_count && !hakios_p127_lease);
    fake_ufs_gen++;advance(500);advance(1499);assert(!p150_fast_count && !hakios_p127_lease);
    advance(1);assert(p150_fast_count==1 && p150_fast_budget==3 && !hakios_p127_lease);
    advance(2999);assert(!hakios_p127_lease);
    advance(1);assert(p1277_auto_state==P77_ACTIVE && hakios_p127_mode()==65);
    reset();p1277_auto_stage=5;p1277_auto_state=P77_READY;
    p1277_auto_last_reason=8;p12710_last_subreason=3;
    hakios_p12712_last_ufs_state=10;p150_fast_opt=1;p150_fast_budget=4;p12710_backoff(tick);
    advance(1);advance(2000);assert(!p150_fast_count && !hakios_p127_lease);
    p12710_last_subreason=1;hakios_p12712_last_ufs_state=9;
    advance(2000);assert(!p150_fast_count && !hakios_p127_lease);
    hakios_p12712_last_ufs_state=10;temperature=68000;
    advance(2000);assert(!p150_fast_count && !hakios_p127_lease);temperature=61000;
    puts("Rev15 UFS short retry: generation reset, full admission, mixed/read/hot refusal PASS (mock)");
    reset();p1277_auto_stage=5;p1277_auto_state=P77_READY;
    p1277_auto_last_reason=8;p12710_last_subreason=1;
    hakios_p12712_last_ufs_state=10;p150_fast_opt=1;p150_fast_budget=4;
    p1523_ufs_quiet_ms=750;p12710_backoff(tick);
    advance(1);advance(749);assert(!p150_fast_count && !hakios_p127_lease);
    fake_ufs_gen++;advance(1);advance(749);assert(!p150_fast_count && !hakios_p127_lease);
    advance(1);assert(p150_fast_count==1 && p150_fast_budget==3 && !hakios_p127_lease);
    advance(2999);assert(!hakios_p127_lease);
    advance(1);assert(p1277_auto_state==P77_ACTIVE && hakios_p127_mode()==65);
    puts("Rev15.2.3 UFS 750ms candidate retains generation reset and full admission PASS (mock)");
    reset();p1277_auto_stage=5;p1277_auto_state=P77_READY;
    p1525_cooldown=1;p1525_budget=1;fake_thermal_state=2;temperature=68000;
    assert(p1525_warm_limits(2,71000,69000,68000,40));
    assert(!p1525_warm_limits(2,76000,69000,68000,40));
    assert(!p1525_warm_limits(2,71000,70000,68000,40));
    assert(!p1525_warm_limits(2,71000,69000,72000,40));
    assert(!p1525_warm_limits(2,71000,69000,68000,45));
    assert(!p1525_warm_limits(1,71000,69000,68000,40));
    assert(!p1525_warm_limits(4,71000,69000,68000,40));
    advance(1);advance(3000);
    assert(hakios_p127_mode()==65 && p1525_starts==1 && !p1525_budget);
    uint64_t cool_lease=hakios_p127_lease;
    advance(3000);advance(3000);assert(p1525_samples==2);
    assert(hakios_p127_lease==cool_lease);
    fake_thermal_state=1;advance(1);assert(!hakios_p127_lease);
    advance(1);advance(2000);assert(!p1277_auto_lease && p1525_restores==1);
    advance(3000);assert(!hakios_p127_lease && p1525_starts==1);
    reset();p1277_auto_stage=5;p1277_auto_state=P77_READY;
    p1525_cooldown=2;p1525_budget=1;p1277_auto_abox_ok=1;
    fake_thermal_state=2;temperature=68000;
    advance(1);advance(3000);assert(hakios_p127_mode()==5 && p1525_starts==1);
    hakios_p127_abox[0]++;hakios_p127_abox[2]++;
    advance(3000);assert(p1525_samples==1);
    hakios_p127_abox[1]++;display_on=true;advance(1);assert(!hakios_p127_lease);
    advance(1);advance(2000);assert(!p1277_auto_lease && p1525_restores==1);
    reset();p1277_auto_stage=5;p1277_auto_state=P77_READY;
    p1525_cooldown=2;p1525_budget=1;fake_thermal_state=2;temperature=68000;
    advance(1);advance(3000);assert(!hakios_p127_lease && !p1525_starts);
    reset();p1277_auto_stage=5;p1277_auto_state=P77_READY;
    p1277_auto_abox_ok=1;fake_thermal_state=2;temperature=68000;
    advance(1);advance(3000);assert(!hakios_p127_lease); /* composite strict */
    puts("Rev15.2.5 bounded warm modes and exact restore PASS (mock)");
    reset();p1277_auto_stage=5;p1277_auto_state=P77_READY;
    p1525_cooldown=1;p1525_budget=1;fake_thermal_state=2;temperature=68000;
    advance(1);advance(3000);assert(hakios_p127_mode()==65 && p1525_starts==1);
    uint64_t original_deadline=p1526_cool_deadline,first_token=hakios_p127_lease;
    advance(3000);clusters[1].sum_now=200;advance(1);assert(!hakios_p127_lease);
    clusters[1].sum_now=0;advance(1);advance(2000);
    assert(p1525_restores==1 && p1526_cool_retry_used==1 && p1525_budget==1 && p1526_cool_sub==2);
    advance(1);advance(7999);assert(!hakios_p127_lease);
    advance(1);assert(hakios_p127_mode()==65 && p1526_cool_retries==1 && p1525_starts==2);
    assert(hakios_p127_lease!=first_token && (hakios_p127_lease&~(uint64_t)P127_MASK)==p1527_retry_expiry(original_deadline));
    assert(!hakios_p12710_stop_owned(first_token,8,2));
    assert(!p1527_fresh_stop(100,100,90) && !p1527_fresh_stop(101,100,102) && p1527_fresh_stop(103,100,102));
    uint64_t retry_token=hakios_p127_lease;
    clusters[1].sum_now=200;advance(1);assert(!hakios_p127_lease);
    uint64_t stop_seq=hakios_p1527_stop_seq;
    hakios_p1527_stop_seq--;
    clusters[1].sum_now=0;advance(1);advance(2000);
    assert(p1277_auto_lease==retry_token && p1525_restores==1);
    hakios_p1527_stop_seq=stop_seq;advance(1000);
    assert(p1525_restores==2 && !p1525_budget);
    advance(1);advance(8000);assert(!hakios_p127_lease && p1525_starts==2);
    assert(p1527_cool_fresh_stops==2);
    puts("Rev15.2.7 CPU retry fresh token/stop/outer deadline PASS (mock)");
    reset();p1277_auto_stage=5;p1277_auto_state=P77_READY;
    p1525_cooldown=1;p1525_budget=1;fake_thermal_state=2;temperature=68000;
    advance(1);advance(3000);assert(hakios_p127_mode()==65);
    first_token=hakios_p127_lease;
    advance(3000);ufs_busy=true;advance(1);assert(!hakios_p127_lease);
    hakios_p12712_last_ufs_state=10;ufs_busy=false;advance(1);advance(2000);
    assert(p1527_cool_native && p1525_budget==1 && p1527_cool_fresh_stops==1);
    advance(1);advance(2000);fake_ufs_gen++;advance(1);
    assert(!hakios_p127_lease && p1527_cool_gen_resets==1);
    advance(2999);assert(!hakios_p127_lease);
    advance(1);assert(hakios_p127_mode()==65 && hakios_p127_lease!=first_token && p1527_cool_native_retries==1);
    ufs_busy=true;advance(1);hakios_p12712_last_ufs_state=10;ufs_busy=false;advance(1);advance(2000);
    assert(p1527_cool_fresh_stops==2 && !p1525_budget);
    puts("Rev15.2.7 native retry resets on generation change and no third lease PASS (mock)");
    reset();p1277_auto_stage=5;p1277_auto_state=P77_READY;
    p1277_auto_last_reason=8;p12710_last_subreason=2;
    p152_cpu_opt=1;p152_cpu_budget=2;p12710_backoff(tick);
    advance(1);advance(4999);assert(!p152_cpu_count && !hakios_p127_lease);
    advance(1);assert(p152_cpu_count==1 && p152_cpu_budget==1 && !hakios_p127_lease);
    advance(2999);assert(!hakios_p127_lease);
    advance(1);assert(p1277_auto_state==P77_ACTIVE && hakios_p127_mode()==65);
    reset();p1277_auto_stage=4;p1277_auto_state=P77_READY;
    p1277_auto_last_reason=8;p12710_last_subreason=2;
    p152_cpu_opt=1;p152_cpu_budget=2;p12710_backoff(tick);
    advance(1);advance(6000);assert(!p152_cpu_count && !hakios_p127_lease);
    p1277_auto_stage=5;hakios_p12712_last_ufs_state=10;
    advance(1);advance(6000);assert(!p152_cpu_count && !hakios_p127_lease);
    puts("Rev15.2 CPU retry: stage5 only, clean I/O state, full admission PASS (mock)");
    reset();p1277_auto_stage=5;p1277_auto_state=P77_READY;
    p1277_auto_last_reason=8;p12710_last_subreason=2;
    p152_cpu_opt=2;p152_cpu_budget=3;p12710_backoff(tick);
    advance(1);advance(4999);assert(!p152_cpu_count&&!hakios_p127_lease);
    advance(1);assert(p152_cpu_count==1&&p152_cpu_budget==2&&!hakios_p127_lease);
    advance(2999);assert(!hakios_p127_lease);
    advance(1);assert(p1277_auto_state==P77_ACTIVE&&hakios_p127_mode()==65);
    puts("P1541 explicit three-ticket CPU budget retains quiet and full admission PASS (mock)");
    reset();p1277_auto_stage=5;p1277_auto_state=P77_READY;p1277_auto_abox_ok=1;
    advance(1);advance(3000);assert(hakios_p127_mode()==69);
    p1529_var_token=hakios_p127_lease;p1529_var_seq=hakios_p1527_stop_seq;p1529_var_at=hakios_p127543_stop_at;
    advance(1);assert(hakios_p12710_stop_owned(p1529_var_token,13,0));
    uint64_t planned_seq=hakios_p1527_stop_seq;
    hakios_p1527_stop_seq--;
    advance(1);advance(2000);assert(p1277_auto_lease==p1529_var_token && !p1529_var_restores);
    hakios_p1527_stop_seq=planned_seq;advance(1000);
    assert(!p1277_auto_lease && !p1529_var_token && p1529_var_restores==1 && !p12710_backoff_s);
    advance(1);advance(2999);assert(!hakios_p127_lease);
    advance(1);assert(hakios_p127_mode()==69);
    puts("Rev15.2.9 planned stop: fresh exact restore, no ordinary transient backoff, full quiet admission PASS (mock)");
    reset();start_trial();uint64_t stale=p1277_auto_lease;hakios_p127_lease=0;hakios_p1273_last_stop_lease=stale-1024;advance(1);advance(2000);assert(p1277_auto_lease==stale);advance(16000);assert(p1277_auto_fault==4 && p1277_auto_lease==stale && !p1277_auto_enabled);
    reset();bad_table=true;advance(1);advance(3000);assert(p1277_auto_fault && !hakios_p127_lease);
    reset();start_trial();pmic_error=1;advance(3000);assert(p1277_auto_fault && !hakios_p127_lease);
    reset();start_trial();advance(3000);display_on=true;advance(1);advance(1);advance(2000);assert(p1277_auto_stage==0 && !p1277_auto_lease);
    reset();p1277_auto_stage=5;advance(1);advance(3000);assert(p1277_auto_state==P77_ACTIVE);
    p1277_l2_request=1;advance(1);assert(driver_owner==1 && p1277_l2_state==P77_L2_HELD);
    for(unsigned i=0;i<20;i++)advance(1000);
    assert(!driver_owner && p1277_l2_result==1 && !p1277_l2_state);
    driver_qualified=false;p1277_l2_request=2;advance(1);assert(!driver_owner && p1277_l2_result==3);
    driver_qualified=true;panel_owner=panel_compatible=true;p1277_l2_request=3;advance(1);assert(!driver_owner && p1277_l2_result==3);
    panel_owner=false;p1277_l2_request=4;advance(1);assert(driver_owner==4);
    display_on=true;advance(1);assert(!driver_owner && p1277_l2_result==2 && !hakios_p127_lease);
    reset();p1277_auto_stage=5;advance(1);advance(3000);
    p1277_l2_request=2;advance(1);assert(driver_owner==2);
    driver_fail_end=true;display_on=true;advance(1);assert(!hakios_p127_lease && p1277_auto_lease);
    advance(6000);assert(p1277_l2_result==4 && p1277_auto_fault==6 && p1277_auto_state==P77_FAULT && p1277_auto_lease);
    reset();p1277_auto_stage=5;advance(1);advance(3000);assert(hakios_p127_lease);
    p1277_burst_request=1;p1277_burst_until=tick+p1274_ticks_ms(120000);
    clusters[0].sum_now=150;advance(1);advance(250);
    assert(!hakios_p127_lease && p1277_auto_lease && !hakios_p1273_trace_state);
    advance(2000);assert(!p1277_auto_lease);
    advance(1);assert(p1277_burst_owned && !p1277_burst_request && hakios_p1273_trace_state==2 && !hakios_p127_lease);
    p1277_burst_cancel(tick);assert(hakios_p1273_trace_state==4);
    reset();p1277_burst_request=1;p1277_burst_until=tick+p1274_ticks_ms(10);
    advance(20);assert(!p1277_burst_request && !hakios_p1273_trace_state);
    reset();p1277_auto_stage=5;p1277_auto_state=P77_READY;driver_qualified=false;
    p12_mfc_request=1;p12_mfc_deadline=tick+p1274_ticks_ms(120000);
    advance(1);advance(3000);assert(driver_qualified && p12_mfc_probe_ok==1);
    advance(1);advance(3000);assert(p1277_auto_state==P77_ACTIVE);
    advance(3000);advance(3000);advance(1);assert(p12_mfc_owned && driver_owner==1);
    for(unsigned i=0;i<20;i++)advance(1000);
    advance(1);assert(!driver_owner && !p12_mfc_request && p12_mfc_windows==1);
    assert(p12_off_ticks>0 && p12_active_ticks>0);
    puts("Rev12 MFC bounded request, qualification, restore and sampled residency PASS (mock)");
    reset();p1277_auto_stage=5;p1277_auto_state=P77_READY;driver_qualified=false;probe_result=0;
    p12_mfc_request=1;p12_mfc_deadline=tick+p1274_ticks_ms(120000);
    advance(1);advance(3000);assert(p13_mfc_busy==1 && !p12_mfc_fault && p12_mfc_request);
    probe_result=2;advance(1);advance(3000);assert(p12_mfc_fault && !p12_mfc_request);
    p1277_auto_enabled=0;p1277_auto_state=P77_FAULT;uint64_t off=p12_off_ticks;advance(100);assert(p12_off_ticks>off);
    puts("Rev13 MFC untouched retry / hard retire, OFF accounting after retirement PASS (mock)");
    reset();p1277_auto_stage=5;p1277_auto_abox_ok=1;advance(1);advance(3000);assert(p1277_auto_state==P77_ACTIVE);
    wifi_pending=true;advance(1);assert(!hakios_p127_lease && !p1277_auto_fault);
    advance(1);advance(2000);assert(!p1277_auto_lease && p1277_auto_enabled);
    wifi_pending=false;advance(1);advance(3000);assert(p1277_auto_state==P77_ACTIVE);
    fault_seq++;advance(1);assert(p1277_auto_fault==2 && !p1277_auto_enabled);
    puts("Rev13 local Wi-Fi handoff fence and global hard fault preservation PASS (mock)");
    reset();p1277_auto_stage=5;p1277_auto_abox_ok=1;advance(1);advance(3000);assert(p1277_auto_state==P77_ACTIVE);
    old=hakios_p127_lease;fake_floor_fenced=fake_floor_ack=ufs_busy=true;advance(100);assert(hakios_p127_lease==old && p13_suspend_ticks>0);
    ufs_busy=false;advance(200);assert(hakios_p127_lease==old);fake_floor_fenced=fake_floor_ack=false;advance(100);assert(p13_floor_ticks>0);
    fake_floor_fenced=fake_floor_ack=ufs_busy=true;clusters[0].sum_now=200;advance(1);assert(!hakios_p127_lease);
    puts("Rev13 scoped floor suspend retains lease, CPU abort remains hard guard PASS (mock)");
    puts("P1277 burst: sustained trigger, exact restore before trace, cancellation and timeout PASS (mock)");
    puts("P1277 layer2: clean, unqualified, panel conflict, display preemption and uncertain rollback PASS (mock)");
    puts("P1277 actual idle header: delayed admission, staged VSEL, ABOX, renewal, wake, refusal PASS (mock)");
    uint64_t at=1000000,lease=0x100045;
    memset(hakios_p127142_runs,0,sizeof(hakios_p127142_runs));
    memset(hakios_p127142_head,0,sizeof(hakios_p127142_head));
    hakios_p127142_head[0]=4;
    hakios_p127142_runs[0][0]=(struct p142_run){.seq=(1ull<<16)|2,.lease=lease,.end=at-50000,.ticks=80000,.tid=77,.task=12,.pid=54,.kind=2};
    hakios_p127142_runs[0][1]=(struct p142_run){.seq=(2ull<<16)|4,.lease=lease,.end=at-10000,.ticks=10000,.tid=77,.task=12,.pid=54,.kind=2};
    hakios_p127142_runs[0][2]=(struct p142_run){.seq=(3ull<<16)|1,.lease=lease,.end=at,.ticks=100000,.tid=88,.task=13,.pid=99,.kind=2};
    hakios_p127142_runs[0][3]=(struct p142_run){.seq=(4ull<<16)|2,.lease=lease+1024,.end=at,.ticks=100000,.tid=89,.task=14,.pid=98,.kind=2};
    p142_burst_report(lease,at);
    assert(p142_mock_owner_n==1 && p142_mock_pid==54 && p142_mock_ticks==62400);
    puts("Rev14.3 burst aggregation clips window and rejects torn/stale rows PASS (mock)");
    reset();p1277_auto_stage=5;p1277_auto_abox_ok=1;p143_cpu_only=1;
    advance(1);advance(3000);assert(hakios_p127_mode()==65);
    uint64_t hotlease=hakios_p127_lease;temperature=67000;advance(1);
    assert(!hakios_p127_lease && hakios_p1273_last_stop_reason==2);
    assert(p143_heat_ready==hotlease && p143_heat_mask==3 && (uint32_t)(p143_heat_bl>>32)==67000);
    assert(p143_thermal_mask(66999,65999,67999,44)==0 && p143_thermal_mask(67000,65999,68000,45)==13);
    puts("Rev14.3 CPU-only lease and unchanged thermal thresholds PASS (mock)");
}
