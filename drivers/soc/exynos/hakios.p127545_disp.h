/* P127545 DISP lab, included by hakios.exynos_acpm.c after bus metadata.
 * Default OFF, exact FVMAP entries and stable selected DPU path required.
 * This is a candidate ACPM domain transition, not full virtual OPP proof.
 * No raw CMU writes; only domain8 FREQ_REQ under acpm_lock. The gate is
 * reopened ONLY after verified stock path and trigger restoration.
 */
extern int hakios_display_requested_on(void);
extern bool hakios_p545_disp_dpu_quiesce(void);
extern bool hakios_p545_disp_dpu_restore(void);
extern bool hakios_p545_disp_panel_quiet(void);
extern uint32_t hakios_p545_disp_frame_seq(void);
extern bool hakios_p545_disp_frame_review(uint32_t seq);

static vm_offset_t p545_disp_top,p545_disp_mif,p545_disp_pmu;
static uint32_t p545_disp_base[P545_NREG],p545_disp_live_raw[P545_NREG];
static uint32_t p545_disp_target,p545_disp_seen,p545_disp_restored,p545_disp_qual,p545_disp_pending,p545_disp_review_seq;
static uint32_t p545_disp_attempts,p545_disp_sets,p545_disp_restores,p545_disp_preempt,p545_disp_fault,p545_disp_reviews,p545_disp_last_review;
static uint32_t p545_disp_samples,p545_disp_min,p545_disp_max;
static uint64_t p545_disp_start,p545_disp_end,p545_disp_until;
static bool p545_disp_active,p545_disp_touched;

static bool p545_disp_optin(void){
    static unsigned cached;
    unsigned hit=__atomic_load_n(&cached,__ATOMIC_ACQUIRE);
    if(hit)return hit==2;
    uint32_t v=0,a=0,b=0;
    bool enabled=PE_parse_boot_argn("p127545_disp",&v,sizeof(v)) && v==1 &&
        PE_parse_boot_argn("p12753",&a,sizeof(a)) && a==1 &&
        PE_parse_boot_argn("p12754",&b,sizeof(b)) && b==1;
    __atomic_store_n(&cached,enabled?2u:1u,__ATOMIC_RELEASE);
    return enabled;
}
static bool p545_disp_domain_on(void){
    return p545_disp_pmu && (rd(p545_disp_pmu,EXYNOS_CAM_PMU_DPU_STATUS)&15u)==15u;
}
static bool p545_disp_snap(uint32_t r[P545_NREG],struct p545_cmu_rates *rates){
    uint32_t again[P545_NREG];
    if(!p545_disp_top)p545_disp_top=ml_io_map(EXYNOS_CMU_TOP_PA,0x4000);
    if(!p545_disp_mif)p545_disp_mif=ml_io_map(CMU_MIF_PA,0x2000);
    if(!p545_disp_pmu)p545_disp_pmu=ml_io_map(EXYNOS_PMU_PA,0x5000);
    if(!p545_disp_top || !p545_disp_mif || !p545_disp_domain_on())return false;
    for(unsigned i=0;i<P545_NREG;i++)r[i]=rd(i>=P545_MIF_PLL?p545_disp_mif:p545_disp_top,p545_offsets[i]);
    __builtin_arm_dsb(15);
    for(unsigned i=0;i<P545_NREG;i++)again[i]=rd(i>=P545_MIF_PLL?p545_disp_mif:p545_disp_top,p545_offsets[i]);
    if(memcmp(r,again,sizeof(again)))return false;
    *rates=p545_decode(r);
    return rates->disp!=0;
}
static bool p545_disp_rate_match(uint32_t rate,uint32_t want){
    uint32_t diff=rate>want?rate-want:want-rate;
    return rate && diff<=want/100u; /* 133333 is 134000's nominal OPP */
}
static bool p545_disp_same_path(const uint32_t *a,const uint32_t *b){
    if(a[P545_DPU_M]!=b[P545_DPU_M])return false;
    if(!(a[P545_DPU_M]&1u))
        return a[P545_PLL0]==b[P545_PLL0] && a[P545_D02]==b[P545_D02] && a[P545_DPU_D]==b[P545_DPU_D];
    if(a[P545_DPU_ALT_M]!=b[P545_DPU_ALT_M] || a[P545_DPU_ALT_D]!=b[P545_DPU_ALT_D])return false;
    switch(a[P545_DPU_ALT_M]&3u){
    case 0:return a[P545_PLL3]==b[P545_PLL3];
    case 1:return a[P545_PLL4]==b[P545_PLL4];
    case 2:return a[P545_PLL1]==b[P545_PLL1] && a[P545_D13]==b[P545_D13];
    default:return a[P545_PLL2]==b[P545_PLL2] && a[P545_D22]==b[P545_D22];
    }
}
static bool p545_disp_others_match(struct p545_cmu_rates r){
    struct p545_cmu_rates b=p545_decode(p545_disp_base);
    return b.busc && b.bus1 && b.mif_pll && b.ddrphy2x && b.fsys0 && r.busc==b.busc && r.bus1==b.bus1 && r.mif_pll==b.mif_pll && r.ddrphy2x==b.ddrphy2x && r.fsys0==b.fsys0;
}
/* Verify the actual firmware's known five DISP entries and boot index.
 * Boot metadata alone never admits a write: live path is checked too. */
static bool p545_disp_table(void){
    const uint32_t freq[]={640000,534000,400000,200000,134000};
    uint32_t map=fvmap_at(printf),h=map+8u*FV_HEADER;
    if(!map || !sram_ok(h,FV_HEADER) || srd8(h+FV_NUM_LV)!=5u || srd8(h+8)!=2u)return false;
    uint32_t at=map+srd16(h+FV_O_RATEVOLT);
    if(!sram_ok(at,5u*8u))return false;
    for(unsigned i=0;i<5;i++){
        uint32_t uv=srd(at+i*8u+4u);
        if(srd(at+i*8u)!=freq[i] || uv<300000 || uv>1500000)return false;
    }
    return true;
}
static bool p545_disp_set_locked(uint32_t want){
    if(!p545_disp_closed() || !acpm_ready || !channels[HAKIOS_ACPM_CH_DVFS].usable ||
       (want!=400000 && want!=200000 && want!=134000))return false;
    uint32_t cmd[4]={8,want,0,0};
    bool submitted=false;
    bool ok=p545_dvfs_once(cmd,&submitted);
    if(submitted){p545_disp_sets++;p545_disp_touched=true;}
    return ok;
}
static bool p545_disp_wait_rate(uint32_t want,bool stock){
    struct p545_cmu_rates r;
    for(unsigned i=0;i<50;i++){
        if(p545_disp_snap(p545_disp_live_raw,&r) && p545_disp_rate_match(r.disp,want) &&
           (stock?p545_disp_same_path(p545_disp_base,p545_disp_live_raw):p545_disp_others_match(r))){
            if(stock)p545_disp_restored=r.disp;else p545_disp_seen=r.disp;
            return true;
        }
        delay(1000);
    }
    return false;
}
static bool p545_disp_restore_locked(bool preempt){
    if(!p545_disp_active)return false;
    if(preempt){p545_disp_preempt++;p545_disp_qual=p545_disp_pending=p545_disp_last_review=0;}
    /* Even an unacknowledged lower SET can have reached the APM.
     * Restore via the same serialized channel, then exact live path.
     * Never let a DECON/DSIM access through on an uncertain rollback. */
    bool ok=(!p545_disp_touched || p545_disp_set_locked(400000)) &&
        p545_disp_wait_rate(400000,true) && p545_disp_domain_on() &&
        hakios_p545_disp_dpu_restore();
    p545_disp_end=mach_absolute_time();p545_disp_active=false;p545_disp_touched=false;
    if(ok){
        p545_disp_restores++;p545_disp_review_seq=hakios_p545_disp_frame_seq();
        printf("p127143-disp: restored=400000 preempt=%u review_seq=%u\n",preempt,(unsigned)p545_disp_review_seq);
        p545_disp_open();
    }else{
        p545_disp_fault++;p545_disp_qual=p545_disp_pending=p545_disp_last_review=0;
        printf("p127545-disp: rollback not verified; display MMIO stays blocked, recovery/reboot required\n");
    }
    return ok;
}
static void p545_disp_demand_worker(__unused thread_call_param_t a,__unused thread_call_param_t b){
    lck_mtx_lock(&acpm_lock);
    if(p545_disp_active && p545_disp_demand())(void)p545_disp_restore_locked(true);
    lck_mtx_unlock(&acpm_lock);
}
static void p545_disp_expiry_worker(__unused thread_call_param_t a,__unused thread_call_param_t b){
    lck_mtx_lock(&acpm_lock);
    if(p545_disp_active && mach_absolute_time()>=p545_disp_until)(void)p545_disp_restore_locked(true);
    lck_mtx_unlock(&acpm_lock);
}
static bool p545_disp_begin_locked(uint32_t want,uint64_t until,bool pilot){
    struct p545_cmu_rates r;
    if(mach_absolute_time()>=until)return false;
    if(!p545_disp_optin() || bus_max || !acpm_ready || p545_dvfs_uncertain ||
       !channels[HAKIOS_ACPM_CH_DVFS].usable || channels[HAKIOS_ACPM_CH_DVFS].buffer ||
       p545_disp_fault || p545_disp_pending ||
       p545_disp_active || p545_disp_closed() || hakios_display_requested_on()!=0 ||
       (want!=400000 && want!=200000 && want!=134000) || (pilot && want==400000) ||
       (want==134000 && !(p545_disp_qual&1u)) ||
       (!pilot && !(p545_disp_qual&(want==134000?2u:1u))))return false;
    if(!p545_disp_demand_call)p545_disp_demand_call=thread_call_allocate(p545_disp_demand_worker,NULL);
    if(!p545_disp_expiry_call)p545_disp_expiry_call=thread_call_allocate(p545_disp_expiry_worker,NULL);
    if(!p545_disp_demand_call || !p545_disp_expiry_call || !p545_disp_close())return false;
    if(!p545_disp_table() || !p545_disp_snap(p545_disp_base,&r) || !p545_disp_rate_match(r.disp,400000) || !p545_disp_others_match(r) ||
       hakios_display_requested_on()!=0 || p545_disp_demand() || !hakios_p545_disp_panel_quiet()){
        printf("p127143-disp: preflight refused stock path or panel/DMA demand\n");
        p545_disp_open();return false;
    }
    /* No MMIO reader remains. Quiesce at stock and verify DMA idle. */
    p545_disp_target=want;p545_disp_seen=0;p545_disp_restored=0;p545_disp_attempts++;
    p545_disp_samples=p545_disp_max=0;p545_disp_min=UINT32_MAX;
    p545_disp_active=true;p545_disp_touched=false;p545_disp_start=mach_absolute_time();p545_disp_until=until;
    bool ok=hakios_p545_disp_dpu_quiesce() && hakios_display_requested_on()==0 && !p545_disp_demand();
    if(ok && want!=400000){
        ok=p545_disp_set_locked(200000) && p545_disp_wait_rate(200000,false);
        if(ok && want==134000 && !p545_disp_demand() && hakios_display_requested_on()==0)
            ok=p545_disp_set_locked(134000) && p545_disp_wait_rate(134000,false);
        else if(want==134000)ok=false;
    }else if(ok)p545_disp_seen=r.disp;
    if(!ok || p545_disp_demand() || hakios_display_requested_on()!=0 || mach_absolute_time()>=until){
        (void)p545_disp_restore_locked(true);return false;
    }
    thread_call_enter_delayed(p545_disp_expiry_call,until);
    return true;
}
bool hakios_p545_disp_restored(void);
bool hakios_p545_disp_restored(void){return !p545_disp_closed();}
bool hakios_p545_disp_wake(void);
bool hakios_p545_disp_wake(void){
    if(!p545_disp_closed())return true;
    lck_mtx_lock(&acpm_lock);
    bool ok=!p545_disp_closed() || (p545_disp_active && p545_disp_restore_locked(true));
    lck_mtx_unlock(&acpm_lock);return ok;
}
bool hakios_p545_disp_probe(uint32_t want);
bool hakios_p545_disp_begin(uint32_t want,uint64_t until);
bool hakios_p545_disp_live(void);
bool hakios_p545_disp_end(void);
bool hakios_p545_disp_qualified(uint32_t want);
void hakios_p545_disp_invalidate(void);
bool hakios_p545_disp_probe(uint32_t want){
    if(!lck_mtx_try_lock(&acpm_lock))return false;
    uint64_t until=deadline_us(5000000);
    bool ok=p545_disp_begin_locked(want,until,true);
    if(ok){
        delay(20000);
        bool clean=!p545_disp_demand() && hakios_display_requested_on()==0;
        ok=p545_disp_restore_locked(!clean) && clean;
        if(ok)p545_disp_pending=want;
    }
    lck_mtx_unlock(&acpm_lock);return ok;
}
bool hakios_p545_disp_begin(uint32_t want,uint64_t until){
    if(!lck_mtx_try_lock(&acpm_lock))return false;
    bool ok=p545_disp_begin_locked(want,until,false);
    lck_mtx_unlock(&acpm_lock);return ok;
}
bool hakios_p545_disp_live(void){
    if(!lck_mtx_try_lock(&acpm_lock))return false;
    struct p545_cmu_rates r;
    bool ok=p545_disp_active && !p545_disp_demand() && hakios_display_requested_on()==0 &&
        p545_disp_snap(p545_disp_live_raw,&r) && p545_disp_rate_match(r.disp,p545_disp_target) &&
        p545_disp_others_match(r);
    if(ok){p545_disp_samples++;if(r.disp<p545_disp_min)p545_disp_min=r.disp;if(r.disp>p545_disp_max)p545_disp_max=r.disp;}
    else if(p545_disp_active)(void)p545_disp_restore_locked(true);
    lck_mtx_unlock(&acpm_lock);return ok;
}
bool hakios_p545_disp_end(void){
    lck_mtx_lock(&acpm_lock);
    bool clean=!p545_disp_demand() && hakios_display_requested_on()==0;
    bool ok=p545_disp_restore_locked(!clean) && clean;
    lck_mtx_unlock(&acpm_lock);return ok;
}
bool hakios_p545_disp_qualified(uint32_t want){
    if(!lck_mtx_try_lock(&acpm_lock))return false;
    bool ok=!p545_dvfs_uncertain && !p545_disp_fault && !p545_disp_pending && (p545_disp_qual&(want==134000?2u:1u));
    lck_mtx_unlock(&acpm_lock);return ok;
}
void hakios_p545_disp_invalidate(void){
    lck_mtx_lock(&acpm_lock);p545_disp_pending=p545_disp_qual=p545_disp_last_review=0;lck_mtx_unlock(&acpm_lock);
}
static int p545_disp_review_sysctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    lck_mtx_lock(&acpm_lock);int v=(int)p545_disp_last_review;lck_mtx_unlock(&acpm_lock);
    int e=sysctl_io_number(req,v,sizeof(v),&v,NULL);
    if(e || !req->newptr)return e;
    if(v!=0 && v!=200000 && v!=134000)return EINVAL;
    lck_mtx_lock(&acpm_lock);
    if(!v){p545_disp_pending=p545_disp_qual=p545_disp_last_review=0;lck_mtx_unlock(&acpm_lock);return 0;}
    uint64_t ttl,now=mach_absolute_time();nanoseconds_to_absolutetime(120ull*NSEC_PER_SEC,&ttl);
    bool ok=p545_disp_pending==(uint32_t)v && !p545_disp_closed() && !p545_disp_fault && !p545_dvfs_uncertain &&
        now>=p545_disp_end && now-p545_disp_end<ttl &&
        hakios_display_requested_on()==1 && hakios_p545_disp_frame_review(p545_disp_review_seq);
    if(ok){p545_disp_qual|=v==200000?1u:2u;p545_disp_pending=0;p545_disp_last_review=(uint32_t)v;p545_disp_reviews++;}
    lck_mtx_unlock(&acpm_lock);return ok?0:EBUSY;
}
static int p545_disp_stats_sysctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    char out[480];
    lck_mtx_lock(&acpm_lock);
    snprintf(out,sizeof(out),"version=1 enabled=%u transport_ok=%u closed=%u active=%u target=%u seen=%u restored=%u qual=%u pending=%u attempts=%u sets=%u restores=%u preempt=%u fault=%u reviews=%u live_n=%u live_min=%u live_max=%u start=%llu end=%llu",
        p545_disp_optin(),!p545_dvfs_uncertain && acpm_ready && channels[HAKIOS_ACPM_CH_DVFS].usable && !channels[HAKIOS_ACPM_CH_DVFS].buffer,p545_disp_closed(),p545_disp_active,p545_disp_target,p545_disp_seen,p545_disp_restored,p545_disp_qual,p545_disp_pending,
        p545_disp_attempts,p545_disp_sets,p545_disp_restores,p545_disp_preempt,p545_disp_fault,p545_disp_reviews,p545_disp_samples,p545_disp_samples?p545_disp_min:0,p545_disp_max,
        (unsigned long long)p545_disp_start,(unsigned long long)p545_disp_end);
    lck_mtx_unlock(&acpm_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
/* Rev15.2 independent park-only pulse. The legacy owner is unchanged.
 * No held panel/DPU lock across ACPM, no unmask, no persistent low rate.
 * Host requests once after guarded OFF and before Auto owner. */
extern bool hakios_p148_guarded_off(void);
extern uint32_t hakios_p152_park_epoch(void);
extern uint32_t hakios_p152_review_epoch(void);
extern bool hakios_p152_park_link(void);
extern bool hakios_p152_disp_idle(void);
extern bool hakios_p152_disp_claim(unsigned *reason);
extern void hakios_p152_disp_release(void);
extern unsigned hakios_p1271463_thermal_stopped(void);
extern unsigned hakios_p152_ready(void);
static unsigned p152_disp_fault,p152_disp_qual,p152_disp_pending,p152_disp_epoch;
static unsigned p152_disp_attempts,p152_disp_pulses,p152_disp_refused,p152_disp_last,p152_disp_seen,p152_disp_restored;
static bool p152_disp_busy;
/* Last attempt evidence. Mask bits describe checks actually executed;
 * stage 1 claim, 2 initial checks, 3 gate, 4 stock/park/link, 5 pulse,
 * 6 restore. Never read display MMIO merely to diagnose an early refusal. */
static unsigned p1521_disp_reason,p1521_disp_phase;
/* Separate reviewed hold ladder; pulse qualifications remain per boot.
 * The sysctl caller holds admission ownership, NOT acpm_lock while asleep. */
static unsigned p1522_hold_request,p1522_hold_pending,p1522_hold_qual;
#include "hakios.p1540_disp_trace.h"
static void p1540_hold_phase(unsigned phase,unsigned samples,unsigned elapsed,unsigned seen,unsigned restored){
    if(p1522_hold_request)p1540_trace_publish(0,phase,samples,elapsed,seen,restored,0,0);
}
/* Ordering bits may contain host-only qualification. Never call those optical. */
static unsigned p1538_disp_assumed,p1538_hold_assumed;
static unsigned p1522_hold_samples,p1522_hold_elapsed,p1522_hold_last;
static unsigned p1524_stock_qual; /* endpoint stock control, not optical proof */
static unsigned p1525_worker_qual; /* transport-only, never a clock prerequisite */
/* Admission lock serializes producers. Reader never waits on ACPM or the
 * worker. All words atomic; generation is odd while publication is in flight. */
static unsigned p1526_control_seq,p1526_control_cmd,p1526_control_ms,
    p1526_control_samples,p1526_control_ok;
extern unsigned hakios_p152_state(void);
static unsigned p1522_hold_bit(unsigned rate,unsigned ms){
    unsigned shift=ms==5000?0:ms==20000?1:ms==60000?2:6;
    if(shift==6 || (rate!=200000 && rate!=134000))return 0;
    return 1u<<(shift+(rate==134000?3:0));
}
static bool p1522_hold_order(unsigned rate,unsigned ms){
    unsigned bit=p1522_hold_bit(rate,ms);
    return bit && p152_disp_qual==3 && !(p1522_hold_qual&bit) &&
        (p1522_hold_qual&(bit-1))==bit-1;
}
enum { D21_OPT=1u, D21_TRANSPORT=2u, D21_OWNER=4u, D21_OFF=8u,
       D21_THERMAL=16u,D21_STOP=32u,D21_ORDER=64u,D21_GATE=128u,
       D21_DEMAND=256u,D21_TABLE=512u,D21_SNAPSHOT=1024u,D21_STOCK=2048u,
       D21_PARK=4096u,D21_LINK=8192u,D21_EPOCH=16384u,D21_LOW=32768u,
       D21_RESTORE=65536u };
static bool p1521_refuse(unsigned phase,unsigned reason){
    p1521_disp_phase=phase;p1521_disp_reason=reason;p152_disp_refused++;
    return true;
}
/* A thermal stop is already latched when this is called. No new pilot
 * can admit. Preserve emergency return even when rollback is uncertain. */
bool hakios_p152_disp_exit(void);
bool hakios_p152_disp_exit(void){
    uint64_t until=deadline_us(2200000);
    while(__atomic_load_n(&p152_disp_busy,__ATOMIC_ACQUIRE)){
        if(mach_absolute_time()>=until)return false;
        delay_for_interval(10,NSEC_PER_MSEC);
    }
    return !__atomic_load_n(&p152_disp_fault,__ATOMIC_ACQUIRE);
}
bool hakios_p152_disp_wake(void);
bool hakios_p152_disp_wake(void){
    /* Called after OFF witness is revoked and before panel_lock or
     * adoption. Serialization also covers the close-vs-wake race. */
    if(!hakios_p152_disp_exit())return false;
    lck_mtx_lock(&acpm_lock);
    bool ok=!p152_disp_fault && !p152_disp_busy;
    lck_mtx_unlock(&acpm_lock);return ok;
}
/* Host-only panel closure may never authorize a clock experiment. */
bool hakios_p1524_disp_no_attempt(void);
bool hakios_p1524_disp_no_attempt(void){
    if(!lck_mtx_try_lock(&acpm_lock))return false;
    bool ok=!p152_disp_attempts && !p152_disp_pending && !p1522_hold_pending &&
        !p152_disp_busy && !p152_disp_fault && !p545_disp_active && !p545_disp_pending && !p545_disp_fault && !p545_disp_closed() && !p545_dvfs_uncertain;
    lck_mtx_unlock(&acpm_lock);return ok;
}
bool hakios_p1539_disp_rearm_ready(void);
bool hakios_p1539_disp_rearm_ready(void){
    if(!lck_mtx_try_lock(&acpm_lock))return false;
    bool ok=!p152_disp_pending && !p1522_hold_pending && !p152_disp_fault && !p152_disp_busy && !p545_disp_active && !p545_disp_pending && !p545_disp_fault && !p545_disp_closed() && !p545_dvfs_uncertain &&
        (!p152_disp_attempts || p545_disp_rate_match(p152_disp_restored,400000));
    lck_mtx_unlock(&acpm_lock);return ok;
}
bool hakios_p1538_disp_host_ready(void);
bool hakios_p1538_disp_host_ready(void){
    if(!lck_mtx_try_lock(&acpm_lock))return false;
    bool ok=!p152_disp_fault && !p152_disp_busy && !p545_disp_active && !p545_disp_pending && !p545_disp_fault && !p545_disp_closed() && !p545_dvfs_uncertain &&
        (!p152_disp_pending || (p545_disp_rate_match(p152_disp_restored,400000) && hakios_p152_review_epoch()==p152_disp_epoch)) &&
        (!p1522_hold_pending || p152_disp_pending);
    lck_mtx_unlock(&acpm_lock);return ok;
}
/* Called after guarded panel host closure, not from panel_lock. No writes. */
bool hakios_p1538_disp_host_review(void);
bool hakios_p1538_disp_host_review(void){
    lck_mtx_lock(&acpm_lock);
    bool ok=!p152_disp_fault && !p152_disp_busy && !p545_disp_active && !p545_disp_pending && !p545_disp_fault && !p545_disp_closed() && !p545_dvfs_uncertain &&
        hakios_display_requested_on()==1 && (!p152_disp_pending || (p545_disp_rate_match(p152_disp_restored,400000) && hakios_p152_review_epoch()==p152_disp_epoch)) && (!p1522_hold_pending || p152_disp_pending);
    if(ok && p152_disp_pending){
        if(p1522_hold_pending){unsigned bit=p1522_hold_bit(p152_disp_pending,p1522_hold_pending);p1522_hold_qual|=bit;p1538_hold_assumed|=bit;p1522_hold_pending=0;}
        else{unsigned bit=p152_disp_pending==200000?1u:2u;p152_disp_qual|=bit;p1538_disp_assumed|=bit;}
        p152_disp_pending=0;
    }
    lck_mtx_unlock(&acpm_lock);return ok;
}
void hakios_p152_disp_review(void);
void hakios_p152_disp_review(void){
    lck_mtx_lock(&acpm_lock);
    if(p152_disp_pending && !p152_disp_fault && !p545_dvfs_uncertain &&
       !p545_disp_closed() && hakios_display_requested_on()==1 &&
       hakios_p152_review_epoch()==p152_disp_epoch){
        if(p1522_hold_pending){
            p1522_hold_qual|=p1522_hold_bit(p152_disp_pending,p1522_hold_pending);
            p1522_hold_pending=0;
        }else p152_disp_qual|=p152_disp_pending==200000?1u:2u;
        p152_disp_pending=0;
    }
    lck_mtx_unlock(&acpm_lock);
}
static bool p152_disp_pulse_locked(unsigned want){
    p1540_hold_phase(P1540_ENTRY,0,0,0,0);
    printf("p1524-disp: phase=entry target=%u hold_ms=%u\n",want,p1522_hold_request);
    struct p545_cmu_rates r;
    p152_disp_attempts++;
    unsigned reason=0;
    p1521_disp_reason=p1521_disp_phase=0;
    if(!p545_disp_optin() || bus_max)reason|=D21_OPT;
    if(!acpm_ready || p545_dvfs_uncertain || !channels[HAKIOS_ACPM_CH_DVFS].usable ||
       channels[HAKIOS_ACPM_CH_DVFS].buffer)reason|=D21_TRANSPORT;
    if(p545_disp_active || p545_disp_fault || p545_disp_pending || p152_disp_fault ||
       p152_disp_pending || p152_disp_busy || !hakios_p152_disp_idle())reason|=D21_OWNER;
    if(!hakios_p148_guarded_off())reason|=D21_OFF;
    if(!hakios_p152_ready())reason|=D21_THERMAL;
    if(hakios_p1271463_thermal_stopped())reason|=D21_STOP;
    if(p1522_hold_request){
        if(!p1540_trace_budget(p1522_hold_request*1000u+2000000u))reason|=D21_STOP;
        if(!p1522_hold_order(want,p1522_hold_request))reason|=D21_ORDER;
    }else if((want==134000 && !(p152_disp_qual&1u)) ||
       (want==200000 && (p152_disp_qual&1u)) ||
       (want==134000 && (p152_disp_qual&2u)))reason|=D21_ORDER;
    if(reason)return p1521_refuse(2,reason);
    __atomic_store_n(&p152_disp_busy,true,__ATOMIC_RELEASE);
    p1540_hold_phase(P1540_GATE_CLOSE,0,0,0,0);
    printf("p1524-disp: phase=gate_close\n");
    if(!p545_disp_close()){__atomic_store_n(&p152_disp_busy,false,__ATOMIC_RELEASE);return p1521_refuse(3,D21_GATE);}
    p1540_hold_phase(P1540_GATE_CLOSED,0,0,0,0);
    printf("p1524-disp: phase=gate_closed\n");
    uint32_t epoch=0;
    if(!hakios_p148_guarded_off())reason|=D21_OFF;
    if(!hakios_p152_disp_idle())reason|=D21_OWNER;
    if(p545_disp_demand())reason|=D21_DEMAND;
    if(!reason && !p545_disp_table())reason|=D21_TABLE;
    if(!reason && !p545_disp_snap(p545_disp_base,&r))reason|=D21_SNAPSHOT;
    if(!reason && (!p545_disp_rate_match(r.disp,400000) || !p545_disp_others_match(r)))reason|=D21_STOCK;
    if(!reason){epoch=hakios_p152_park_epoch();if(!epoch)reason|=D21_PARK;}
    if(!reason && !hakios_p152_park_link())reason|=D21_LINK;
    if(epoch && epoch==p152_disp_epoch)reason|=D21_EPOCH;
    if(!hakios_p148_guarded_off())reason|=D21_OFF;
    if(p545_disp_demand())reason|=D21_DEMAND;
    if(hakios_p1271463_thermal_stopped())reason|=D21_STOP;
    if(!hakios_p152_ready())reason|=D21_THERMAL;
    if(p1522_hold_request && !p1540_trace_budget(p1522_hold_request*1000u+2000000u))reason|=D21_STOP;
    if(reason){
        p545_disp_open();__atomic_store_n(&p152_disp_busy,false,__ATOMIC_RELEASE);return p1521_refuse(4,reason);
    }
    p152_disp_epoch=epoch;p152_disp_last=want;p152_disp_seen=p152_disp_restored=0;
    p545_disp_touched=false;
    p1540_hold_phase(P1540_SET200,0,0,0,0);
    printf("p1524-disp: phase=set200_begin epoch=%u\n",epoch);
    bool low=p545_disp_set_locked(200000) && p545_disp_wait_rate(200000,false);
    printf("p1524-disp: phase=set200_end ok=%u\n",(unsigned)low);
    if(low && want==134000){
        p1540_hold_phase(P1540_SET134,0,0,p545_disp_seen,0);
        low=hakios_p148_guarded_off() && !p545_disp_demand() && !hakios_p1271463_thermal_stopped() &&
            (!p1522_hold_request || p1540_trace_budget(p1522_hold_request*1000u+2000000u)) &&
            hakios_p152_ready() && p545_disp_set_locked(134000) && p545_disp_wait_rate(134000,false);
    }
    if(low){
        p152_disp_seen=p545_disp_seen;
        p1540_hold_phase(P1540_LOW_VERIFIED,0,0,p152_disp_seen,0);
        printf("p1524-disp: phase=low_verified seen=%u\n",p152_disp_seen);
        if(p1522_hold_request){
            uint64_t start=mach_absolute_time(),until=deadline_us(p1522_hold_request*1000u);
            p1522_hold_last=p1522_hold_request;p1522_hold_elapsed=p1522_hold_samples=0;
            /* No ACPM mutex held during the dwell. The admission mutex
             * and closed reader gate still exclude other display owners.
             * Wake revokes guarded OFF then waits for bounded rollback. */
            do{
                p1540_hold_phase(P1540_DWELL_SLEEP,p1522_hold_samples,p1522_hold_elapsed,p152_disp_seen,0);
                if(!p1522_hold_samples)printf("p1524-disp: phase=dwell_unlock\n");
                lck_mtx_unlock(&acpm_lock);
                delay_for_interval(50,NSEC_PER_MSEC);
                p1540_hold_phase(P1540_DWELL_RELOCK,p1522_hold_samples,p1522_hold_elapsed,p152_disp_seen,0);
                if(!p1522_hold_samples)printf("p1524-disp: phase=dwell_relock_begin\n");
                lck_mtx_lock(&acpm_lock);
                if(!p1522_hold_samples)printf("p1524-disp: phase=dwell_relock_end\n");
                uint64_t ns=0;absolutetime_to_nanoseconds(mach_absolute_time()-start,&ns);
                p1522_hold_elapsed=(unsigned)(ns/NSEC_PER_MSEC);
                p1540_hold_phase(P1540_DWELL_CHECK,p1522_hold_samples,p1522_hold_elapsed,p152_disp_seen,0);
                if(!hakios_p148_guarded_off() || p545_disp_demand() ||
                   !hakios_p152_ready() || hakios_p1271463_thermal_stopped() ||
                   !hakios_p152_disp_idle() || p545_dvfs_uncertain || !p1540_trace_budget(1000000u)){low=false;break;}
                low=p545_disp_snap(p545_disp_live_raw,&r) && p545_disp_rate_match(r.disp,want) && p545_disp_others_match(r);
                if(low)p1522_hold_samples++;
            }while(low && mach_absolute_time()<until);
        }else delay(20000);
        low=low && p545_disp_snap(p545_disp_live_raw,&r) && p545_disp_rate_match(r.disp,want) && p545_disp_others_match(r);
    }
    reason=(!low?D21_LOW:0u);
    if(!hakios_p148_guarded_off())reason|=D21_OFF;
    if(p545_disp_demand())reason|=D21_DEMAND;
    if(!hakios_p152_ready())reason|=D21_THERMAL;
    if(hakios_p1271463_thermal_stopped())reason|=D21_STOP;
    if(p1522_hold_request && (p1522_hold_elapsed<p1522_hold_request || !p1522_hold_samples || !p1540_trace_budget(1000000u)))reason|=D21_STOP;
    bool clean=!reason;
    /* Even an unacknowledged SET could have reached firmware. Never
     * reopen on uncertainty, even if a later snapshot looks stock. */
    p1540_hold_phase(P1540_RESTORE,p1522_hold_samples,p1522_hold_elapsed,p152_disp_seen,0);
    printf("p1524-disp: phase=restore_begin clean=%u\n",(unsigned)clean);
    bool restored=(!p545_disp_touched || p545_disp_set_locked(400000)) &&
        p545_disp_wait_rate(400000,true) && p545_disp_domain_on() &&
        p545_disp_snap(p545_disp_live_raw,&r) && p545_disp_others_match(r) &&
        hakios_p152_park_epoch()==epoch && hakios_p152_park_link() &&
        !p545_dvfs_uncertain;
    p545_disp_touched=false;
    if(!restored){
        __atomic_store_n(&p152_disp_fault,1,__ATOMIC_RELEASE);
        p152_disp_qual=p152_disp_pending=p1522_hold_pending=p1522_hold_qual=0;
        p1538_disp_assumed=p1538_hold_assumed=0;
        p1521_disp_phase=6;p1521_disp_reason=D21_RESTORE;
        if(p545_dvfs_uncertain)p1521_disp_reason|=D21_TRANSPORT;
        __atomic_store_n(&p152_disp_busy,false,__ATOMIC_RELEASE);return false;
    }
    p152_disp_restored=p545_disp_restored;
    p1540_hold_phase(P1540_REOPEN,p1522_hold_samples,p1522_hold_elapsed,p152_disp_seen,p152_disp_restored);
    p545_disp_open();
    printf("p1524-disp: phase=restore_end rate=%u\n",p152_disp_restored);
    if(clean){p152_disp_pending=want;if(p1522_hold_request)p1522_hold_pending=p1522_hold_request;else p152_disp_pulses++;}
    else p1521_refuse(5,reason);
    __atomic_store_n(&p152_disp_busy,false,__ATOMIC_RELEASE);
    return true;
}
static int p152_disp_probe_sysctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    int v=0,e=sysctl_io_number(req,v,sizeof(v),&v,NULL);
    if(e || !req->newptr)return e;
    if(v!=200000 && v!=134000)return EINVAL;
    /* Freeze the P152 low-pulse entry as well until stock isolation closes. */
    if(v==200000 || v==134000)return EPERM;
    unsigned reason=0;
    if(!hakios_p152_disp_claim(&reason)){
        lck_mtx_lock(&acpm_lock);p152_disp_attempts++;
        p1521_refuse(1,reason);lck_mtx_unlock(&acpm_lock);return 0;
    }
    lck_mtx_lock(&acpm_lock);
    bool ok=p152_disp_pulse_locked((unsigned)v);
    lck_mtx_unlock(&acpm_lock);hakios_p152_disp_release();return ok?0:EIO;
}
/* Worker/admission control only. No gate closure, no DVFS SET, no low
 * clock qualification. Stock CMU witness at endpoints only. */
static void p1526_control_publish(unsigned cmd,unsigned ms,unsigned samples,bool ok){
    __atomic_add_fetch(&p1526_control_seq,1,__ATOMIC_SEQ_CST);
    __atomic_store_n(&p1526_control_cmd,cmd,__ATOMIC_SEQ_CST);
    __atomic_store_n(&p1526_control_ms,ms,__ATOMIC_SEQ_CST);
    __atomic_store_n(&p1526_control_samples,samples,__ATOMIC_SEQ_CST);
    __atomic_store_n(&p1526_control_ok,(unsigned)ok,__ATOMIC_SEQ_CST);
    __atomic_add_fetch(&p1526_control_seq,1,__ATOMIC_SEQ_CST);
}
static int p1524_stock_control(unsigned ms){
    unsigned reason=0;
    if(!hakios_p152_disp_claim(&reason))return EBUSY;
    lck_mtx_lock(&acpm_lock);
    struct p545_cmu_rates r;
    uint32_t base[P545_NREG],last[P545_NREG];
    bool ok=(ms==20000 || (ms==60000 && (p1524_stock_qual&1u))) &&
        hakios_p148_guarded_off() && hakios_p152_disp_idle() && hakios_p152_ready() &&
        !hakios_p1271463_thermal_stopped() && !p545_disp_closed() && !p545_dvfs_uncertain &&
        !p152_disp_busy && !p152_disp_fault && !p152_disp_pending && !p545_disp_active &&
        p545_disp_snap(base,&r) && p545_disp_rate_match(r.disp,400000);
    unsigned samples=0;
    uint64_t start=mach_absolute_time(),until=deadline_us(ms*1000u);
    printf("p1524-stock: begin ms=%u stock=%u no_set=1 no_gate=1\n",ms,(unsigned)ok);
    lck_mtx_unlock(&acpm_lock);
    while(ok && mach_absolute_time()<until){
        delay_for_interval(50,NSEC_PER_MSEC);
        if(!hakios_p148_guarded_off() || !hakios_p152_ready() ||
           hakios_p1271463_thermal_stopped()){ok=false;break;}
        samples++;
    }
    lck_mtx_lock(&acpm_lock);
    ok=ok && hakios_p148_guarded_off() && hakios_p152_disp_idle() && hakios_p152_ready() &&
        !hakios_p1271463_thermal_stopped() && !p545_disp_closed() && !p545_dvfs_uncertain &&
        p545_disp_snap(last,&r) && p545_disp_rate_match(r.disp,400000) &&
        !memcmp(base,last,sizeof(base));
    uint64_t ns=0;absolutetime_to_nanoseconds(mach_absolute_time()-start,&ns);
    printf("p1524-stock: end requested_ms=%u elapsed_ms=%llu samples=%u ok=%u no_set=1 no_gate=1\n",
        ms,(unsigned long long)(ns/NSEC_PER_MSEC),samples,(unsigned)ok);
    ok=ok && ns/NSEC_PER_MSEC>=ms && samples>0;
    if(ok)p1524_stock_qual|=ms==20000?1u:2u;
    p1526_control_publish(400000+ms/1000,(unsigned)(ns/NSEC_PER_MSEC),samples,ok);
    lck_mtx_unlock(&acpm_lock);hakios_p152_disp_release();
    return ok?0:EBUSY;
}
/* Transport-only control: no ACPM mutex, no clock snapshot, no gate,
 * no DVFS writes. Admission mutex prevents another owner during the wait.
 * WARM is allowed for this non-mutating control only. */
static int p1525_worker_control(unsigned ms){
    unsigned reason=0;
    if(!hakios_p152_disp_claim(&reason))return EBUSY;
    bool ok=(ms==20000 || (ms==60000 && (__atomic_load_n(&p1525_worker_qual,__ATOMIC_ACQUIRE)&1u))) &&
        hakios_p148_guarded_off() && hakios_p152_disp_idle() && !hakios_p1271463_thermal_stopped();
    unsigned state=hakios_p152_state(),samples=0;
    ok=ok && (state==0 || state==2);
    uint64_t start=mach_absolute_time(),until=deadline_us(ms*1000u);
    printf("p1525-worker: begin requested_ms=%u state=%u ok=%u no_mmio=1 no_gate=1 no_set=1\n",ms,state,(unsigned)ok);
    while(ok && mach_absolute_time()<until){
        delay_for_interval(50,NSEC_PER_MSEC);
        state=hakios_p152_state();
        if(!hakios_p148_guarded_off() || !hakios_p152_disp_idle() ||
           hakios_p1271463_thermal_stopped() || (state!=0 && state!=2)){ok=false;break;}
        samples++;
    }
    state=hakios_p152_state();
    ok=ok && hakios_p148_guarded_off() && hakios_p152_disp_idle() && !hakios_p1271463_thermal_stopped() && (state==0 || state==2);
    uint64_t ns=0;absolutetime_to_nanoseconds(mach_absolute_time()-start,&ns);
    ok=ok && ns/NSEC_PER_MSEC>=ms && samples>0;
    if(ok)__atomic_fetch_or(&p1525_worker_qual,ms==20000?1u:2u,__ATOMIC_RELEASE);
    printf("p1525-worker: end requested_ms=%u elapsed_ms=%llu samples=%u ok=%u no_mmio=1 no_gate=1 no_set=1\n",
        ms,(unsigned long long)(ns/NSEC_PER_MSEC),samples,(unsigned)ok);
    p1526_control_publish(410000+ms/1000,(unsigned)(ns/NSEC_PER_MSEC),samples,ok);
    hakios_p152_disp_release();
    return ok?0:EBUSY;
}
/* P1541: split periodic CMU sampling from gate ownership, at STOCK.
 * No clock SET, no hold qualification, no new domain authority. */
static unsigned p1541_disp_diag_qual;
static int p1541_disp_control(unsigned cmd){
    bool combined=cmd==440005;
    bool gate=cmd==430005 || combined;
    if(!gate && cmd!=420020)return EINVAL;
    unsigned reason=0,ms=gate?5000u:20000u,samples=0;
    if(!hakios_p152_disp_claim(&reason))return EBUSY;
    p1540_trace_publish(cmd,P1540_WAIT_ACPM,0,0,0,0,0,0);
    lck_mtx_lock(&acpm_lock);
    p1540_trace_publish(0,P1540_ENTRY,0,0,0,0,0,0);
    struct p545_cmu_rates r;
    uint32_t base[P545_NREG],last[P545_NREG];
    unsigned bit=combined?4u:gate?2u:1u;
    bool closed=false;
    bool ok=!(p1541_disp_diag_qual&bit) && (!gate || (p1541_disp_diag_qual&1u)) &&
        (!combined || (p1541_disp_diag_qual&3u)==3u) &&
        (p1524_stock_qual&1u) && (__atomic_load_n(&p1525_worker_qual,__ATOMIC_ACQUIRE)&1u) &&
        hakios_p148_guarded_off() && hakios_p152_disp_idle() && hakios_p152_ready() &&
        !hakios_p1271463_thermal_stopped() && !p545_disp_closed() && !p545_dvfs_uncertain &&
        !p152_disp_busy && !p152_disp_fault && !p152_disp_pending && !p1522_hold_pending && !p545_disp_active &&
        p545_disp_snap(base,&r) && p545_disp_rate_match(r.disp,400000);
    if(ok && gate){
        __atomic_store_n(&p152_disp_busy,true,__ATOMIC_RELEASE);
        p1540_trace_publish(0,P1540_GATE_CLOSE,0,0,400000,0,0,0);
        closed=p545_disp_close();ok=closed;
        if(closed)p1540_trace_publish(0,P1540_GATE_CLOSED,0,0,400000,0,0,0);
        if(!closed)__atomic_store_n(&p152_disp_busy,false,__ATOMIC_RELEASE);
    }
    uint64_t start=mach_absolute_time(),until=deadline_us(ms*1000u),ns=0;
    while(ok && mach_absolute_time()<until){
        p1540_trace_publish(0,P1540_DWELL_SLEEP,samples,(unsigned)(ns/NSEC_PER_MSEC),400000,0,0,0);
        lck_mtx_unlock(&acpm_lock);
        delay_for_interval(50,NSEC_PER_MSEC);
        p1540_trace_publish(0,P1540_DWELL_RELOCK,samples,(unsigned)(ns/NSEC_PER_MSEC),400000,0,0,0);
        lck_mtx_lock(&acpm_lock);
        absolutetime_to_nanoseconds(mach_absolute_time()-start,&ns);
        p1540_trace_publish(0,P1540_DWELL_CHECK,samples,(unsigned)(ns/NSEC_PER_MSEC),400000,0,0,0);
        ok=p1540_trace_budget(1000000u) && hakios_p148_guarded_off() && hakios_p152_ready() && hakios_p152_disp_idle() &&
            !hakios_p1271463_thermal_stopped() && !p545_dvfs_uncertain &&
            (gate?!p545_disp_demand():!p545_disp_closed());
        if(ok && (!gate || combined)){
            p1540_trace_publish(0,P1542_CMU_READ,samples,(unsigned)(ns/NSEC_PER_MSEC),400000,0,0,0);
            ok=p545_disp_snap(last,&r) && p545_disp_rate_match(r.disp,400000) && !memcmp(base,last,sizeof(base));
            p1540_trace_publish(0,P1542_CMU_DONE,samples,(unsigned)(ns/NSEC_PER_MSEC),400000,0,ok?0:D21_SNAPSHOT,0);
        }
        if(ok)samples++;
    }
    /* The gate-only control never mutates clocks. Nonetheless require
     * exact stock path before reopening; no forced DVFS on failure. */
    if(closed){
        p1540_trace_publish(0,P1540_RESTORE,samples,(unsigned)(ns/NSEC_PER_MSEC),400000,0,0,0);
        bool stock=!p545_dvfs_uncertain && p545_disp_snap(last,&r) &&
            p545_disp_rate_match(r.disp,400000) && !memcmp(base,last,sizeof(base));
        if(stock){
            p1540_trace_publish(0,P1540_REOPEN,samples,(unsigned)(ns/NSEC_PER_MSEC),400000,400000,0,0);
            p545_disp_open();
        }else{__atomic_store_n(&p152_disp_fault,1,__ATOMIC_RELEASE);ok=false;}
        __atomic_store_n(&p152_disp_busy,false,__ATOMIC_RELEASE);
    }
    absolutetime_to_nanoseconds(mach_absolute_time()-start,&ns);
    ok=ok && ns/NSEC_PER_MSEC>=ms && samples>0;
    if(ok)p1541_disp_diag_qual|=bit;
    p1540_trace_publish(0,P1540_TERMINAL,samples,(unsigned)(ns/NSEC_PER_MSEC),ok?400000:0,ok?400000:0,ok?0:D21_STOP,ok?1u:3u);
    p1526_control_publish(cmd,(unsigned)(ns/NSEC_PER_MSEC),samples,ok);
    lck_mtx_unlock(&acpm_lock);hakios_p152_disp_release();
    return ok?0:EIO;
}
static int p1522_disp_hold_sysctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    int v=0,e=sysctl_io_number(req,v,sizeof(v),&v,NULL);
    if(e || !req->newptr)return e;
    if(v==410020 || v==410060)return p1525_worker_control((unsigned)(v-410000)*1000u);
    if(v==400020 || v==400060)return p1524_stock_control((unsigned)(v-400000)*1000u);
    if(v==420020 || v==430005 || v==440005)return p1541_disp_control((unsigned)v);
    /* P1541 lost rollback evidence even at 200/5. No low hold is authorized. */
    if(v==200005 || v==200020 || v==200060 || v==134005 || v==134020 || v==134060)return EPERM;
    unsigned rate=v>=200000?200000:134000,ms=(unsigned)(v-(int)rate)*1000u;
    if(v!=200005 && v!=200020 && v!=200060 && v!=134005 && v!=134020 && v!=134060)return EINVAL;
    unsigned reason=0;
    if(!hakios_p152_disp_claim(&reason)){
        lck_mtx_lock(&acpm_lock);p152_disp_attempts++;p1521_refuse(1,reason);
        lck_mtx_unlock(&acpm_lock);return 0;
    }
    p1540_trace_publish((unsigned)v,P1540_WAIT_ACPM,0,0,0,0,0,0);
    lck_mtx_lock(&acpm_lock);
    unsigned worker=__atomic_load_n(&p1525_worker_qual,__ATOMIC_ACQUIRE);
    if((ms==20000 && !(p1524_stock_qual&1u)) || (ms==60000 && !(p1524_stock_qual&2u)) ||
       (ms==20000 && !(worker&1u)) || (ms==60000 && !(worker&2u))){
        p1540_trace_publish(0,P1540_TERMINAL,0,0,0,0,D21_ORDER,2);
        lck_mtx_unlock(&acpm_lock);hakios_p152_disp_release();return EPERM;
    }
    unsigned prior_epoch=p152_disp_epoch;
    p1522_hold_request=ms;
    p1522_hold_samples=p1522_hold_elapsed=0;
    bool ok=p152_disp_pulse_locked(rate);
    p1522_hold_request=0;
    /* Old retained readbacks remain authoritative. No old epoch may
     * masquerade as the restore of this attempt. */
    bool fresh=p152_disp_epoch!=prior_epoch;
    unsigned restore=fresh?p152_disp_restored:0;
    unsigned seen=fresh?p152_disp_seen:0;
    unsigned result=(!ok || p152_disp_fault || p545_dvfs_uncertain || p545_disp_closed())?3u:
        (fresh && p152_disp_pending==rate && p1522_hold_pending==ms &&
         p545_disp_rate_match(restore,400000))?1u:2u;
    p1540_trace_publish(0,P1540_TERMINAL,p1522_hold_samples,p1522_hold_elapsed,
        seen,restore,p1521_disp_reason,result);
    lck_mtx_unlock(&acpm_lock);hakios_p152_disp_release();return ok?0:EIO;
}
static int p1522_disp_hold_stats(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    char out[300];lck_mtx_lock(&acpm_lock);
    snprintf(out,sizeof(out),"version=1 qual=%u pending_ms=%u requested_ms=%u elapsed_ms=%u samples=%u active=%u fault=%u composite=0 stock_control=%u worker_control=%u assumed=%u",
        p1522_hold_qual,p1522_hold_pending,p1522_hold_last,p1522_hold_elapsed,p1522_hold_samples,p152_disp_busy,p152_disp_fault,p1524_stock_qual,__atomic_load_n(&p1525_worker_qual,__ATOMIC_ACQUIRE),p1538_hold_assumed);
    lck_mtx_unlock(&acpm_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_DECL(_kern_hakios);
static int p1526_control_stats(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    unsigned seq=__atomic_load_n(&p1526_control_seq,__ATOMIC_SEQ_CST);
    if(seq&1u)return EBUSY; /* unstable snapshot, no implicit syscall retry */
    unsigned cmd=__atomic_load_n(&p1526_control_cmd,__ATOMIC_SEQ_CST);
    unsigned ms=__atomic_load_n(&p1526_control_ms,__ATOMIC_SEQ_CST);
    unsigned samples=__atomic_load_n(&p1526_control_samples,__ATOMIC_SEQ_CST);
    unsigned ok=__atomic_load_n(&p1526_control_ok,__ATOMIC_SEQ_CST);
    if(seq!=__atomic_load_n(&p1526_control_seq,__ATOMIC_SEQ_CST))return EBUSY; /* unstable snapshot, no implicit syscall retry */
    char out[220];snprintf(out,sizeof(out),"version=1 seq=%u cmd=%u elapsed_ms=%u samples=%u ok=%u no_set=1 no_gate=%u no_mmio=%u",
        seq,cmd,ms,samples,ok,(unsigned)(cmd!=430005 && cmd!=440005),(unsigned)(cmd==410020 || cmd==410060));
    return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1526_control_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1526_control_stats,"A","Completed stock/worker endpoint, independent of serial printf");
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1522_disp_hold,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1522_disp_hold_sysctl,"I","Ordered reviewed isolated DISP hold, encoded kHz plus seconds");
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1522_disp_hold_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1522_disp_hold_stats,"A","Bounded isolated park hold evidence");
static int p1540_disp_trace(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    char out[300];
    if(!hakios_p1540_disp_trace(out,sizeof(out)))return EBUSY;
    return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1540_disp_trace,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1540_disp_trace,"A","Lock-free observed hold phase; not an ACK or write permit");
static int p1541_disp_diag(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(req->newptr)return EPERM;
    if(!lck_mtx_try_lock(&acpm_lock))return EBUSY;
    char out[128];snprintf(out,sizeof(out),"version=1 qual=%u gate_closed=%u fault=%u scope=stock_only",p1541_disp_diag_qual,(unsigned)p545_disp_closed(),p152_disp_fault);
    lck_mtx_unlock(&acpm_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1541_disp_diag,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1541_disp_diag,"A","Stock periodic CMU and short reader gate controls; no low authority");
static int p1541_disp_journal(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(req->newptr)return EPERM;
    unsigned seq=__atomic_load_n(&p1540_trace_seq,__ATOMIC_SEQ_CST);
    if(seq&1u)return EBUSY;
    unsigned ticket=__atomic_load_n(&p1540_trace_ticket,__ATOMIC_SEQ_CST);
    char out[512];int n=snprintf(out,sizeof(out),"version=1 ticket=%u scope=same_boot_phase_ticks",ticket);
    if(n<0 || (size_t)n>=sizeof(out))return EOVERFLOW;
    for(unsigned i=1;i<16;i++){
        int m=snprintf(out+n,sizeof(out)-(size_t)n," p%u=%llu",i,(unsigned long long)__atomic_load_n(&p1541_phase_ticks[i],__ATOMIC_SEQ_CST));
        if(m<0 || (size_t)m>=sizeof(out)-(size_t)n)return EOVERFLOW;
        n+=m;
    }
    if(seq!=__atomic_load_n(&p1540_trace_seq,__ATOMIC_SEQ_CST))return EBUSY;
    return SYSCTL_OUT(req,out,(size_t)n+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1541_disp_journal,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1541_disp_journal,"A","Same-boot last timestamp of each hold phase, no USB dependency for recording");
static int p152_disp_stats(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    char out[400];lck_mtx_lock(&acpm_lock);
    snprintf(out,sizeof(out),"version=2 attempts=%u pulses=%u refused=%u epoch=%u target=%u seen=%u restored=%u pending=%u qual=%u fault=%u active=%u transport_uncertain=%u persistent=0 refusal_phase=%u refusal_mask=%u assumed=%u",
        p152_disp_attempts,p152_disp_pulses,p152_disp_refused,p152_disp_epoch,p152_disp_last,p152_disp_seen,p152_disp_restored,
        p152_disp_pending,p152_disp_qual,p152_disp_fault,p152_disp_busy,p545_dvfs_uncertain,p1521_disp_phase,p1521_disp_reason,p1538_disp_assumed);
    lck_mtx_unlock(&acpm_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p152_disp_probe,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p152_disp_probe_sysctl,"I","Explicit guarded parked 20ms DISP pulse; stock restored before visual review");
SYSCTL_PROC(_kern_hakios,OID_AUTO,p152_disp_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p152_disp_stats,"A","Park epoch and isolated pulse qualification");
SYSCTL_PROC(_kern_hakios,OID_AUTO,p127545_disp_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p545_disp_stats_sysctl,"A","Isolated DISP candidate, selected clock and rollback witness");
SYSCTL_PROC(_kern_hakios,OID_AUTO,p127545_disp_review,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p545_disp_review_sysctl,"I","Approve same-boot DISP pilot after actual new scanout and visual review; 0 revoke");
