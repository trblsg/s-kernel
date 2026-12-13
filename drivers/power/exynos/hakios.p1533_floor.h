/* Awake lower-only pilot. Governor owns rate writes and measured witnesses.
 * Native I/O is NEVER delayed/failed; a crossing disqualifies the pilot.
 * State 1 queued, 2 active, 3 restore, 4 qualified pulse, 5 clean abort,
 * 6 unresolved restore (interlock remains until reboot).
 */
#ifndef HAKIOS_P1533_FLOOR_H
#define HAKIOS_P1533_FLOOR_H
static uint32_t p1533_mode,p1533_seq,p1533_reason,p1533_pass949,p1533_used;
static unsigned p1543_floor_extended,p1544_floor_quiet,p1545_floor_profile;
static unsigned p1545_witnesses,p1545_noentries,p1545_admit_mask,p1545_admit_last,p1545_checks,p1545_expired;
static uint64_t p1545_last_check,p1545_max_gap,p1545_max_flush_age,p1545_last_io_age,p1545_last_witness;
static unsigned p1545_noentry_mhz,p1545_pre_seq,p1545_pre_checks,p1545_pre_mask,p1545_witness_rejects;
static uint64_t p1545_pre_at;

static unsigned p1554_demand_retries;
static unsigned p1542_floor_delay_ms; /* governor-owned; only autonomous tickets */
static uint32_t p1533_samples,p1533_stock_mhz,p1533_low_mhz,p1533_restore_mhz,p1533_restore_khz;
static uint64_t p1533_queue_until,p1533_begin,p1533_until,p1533_restore_until,p1533_sample_at,p1533_low_ticks;
static int p1533_initial[3];
#define P1534_ATTEMPT_LIMIT 3u
static unsigned p1534_attempts[3];
/* One host-paced adaptive window per boot; never a sustained low floor. */
static unsigned p1537_used,p1537_active,p1538_adaptive_long,p1538_adaptive_quiet;
static uint64_t p1537_until,p1537_ack_ticks;
#define P1537_LIMIT 6u
static bool p1537_is_active(void){return __atomic_load_n(&p1537_active,__ATOMIC_ACQUIRE)!=0;}
static unsigned p1537_attempt_limit(unsigned mode){return p1537_is_active() && mode==1?(p1538_adaptive_long?(p1543_floor_extended?10u:8u):P1537_LIMIT):P1534_ATTEMPT_LIMIT;}
static uint64_t p1534_flush_at,p1534_restore_at,p1534_low_begin,p1534_low_total;
/* Separate governor response, actual acknowledged stock request, and
 * subsequent physical measurement. Observational; no faster write path. */
static uint64_t p1540_restore_enter,p1540_restore_ack;
static void p1540_rate_ack_observe(uint64_t now,uint32_t khz){
    unsigned state=__atomic_load_n(&p1533_phase,__ATOMIC_ACQUIRE);
    if((state==2 || state==3) && khz>=1053000u && !p1540_restore_ack &&
       (p1534_low_begin || __atomic_load_n(&p1533_io_abort,__ATOMIC_ACQUIRE)))p1540_restore_ack=now;
}
static bool p1534_flush_fresh(uint64_t now){
    uint64_t at=__atomic_load_n(&p1534_flush_at,__ATOMIC_ACQUIRE);
    return at && now>=at && now-at<=p1274_ticks_ms(750);
}
/* No entry is not a restore. Never reuse a ticket that entered a low
 * phase or has an uncertain transport, cancellation or I/O crossing. */
static bool p1545_no_entry(unsigned mode,unsigned state){
    return p1545_floor_profile && mode==1 && state==5 && p1533_mode==1 &&
        (p1533_reason&256u) && !(p1533_reason&~319u) &&
        !p1533_begin && !p1533_stock_mhz && !p1533_low_mhz && !p1533_restore_mhz &&
        !p1533_restore_khz && !p1533_samples && !p1534_low_begin && !p1534_low_total && !p1534_restore_at &&
        !__atomic_load_n(&p1533_cancel,__ATOMIC_ACQUIRE) &&
        !__atomic_load_n(&p1533_io_abort,__ATOMIC_ACQUIRE) &&
        !__atomic_load_n(&p1533_transition,__ATOMIC_ACQUIRE) &&
        !__atomic_load_n(&p1533_dvfs_error,__ATOMIC_ACQUIRE) &&
        !__atomic_load_n(&p1534_io_errors,__ATOMIC_ACQUIRE) && !p1534_io_error;
}
static bool p1545_retry_noentry(unsigned mode,unsigned state){
    if(!p1537_is_active() || !p1545_no_entry(mode,state) || p1534_attempts[mode]>=p1537_attempt_limit(mode) ||
       clusters[0].cur!=1053000u || __atomic_load_n(&p1533_ufs_refs,__ATOMIC_ACQUIRE) || !hakios_p124_ufs_safe())return false;
    return true;
}
static bool p1534_retry_ok(unsigned mode,unsigned state){
    return mode>=1 && mode<=2 && state==5 && p1533_mode==mode &&
        p1534_attempts[mode]<p1537_attempt_limit(mode) && p1533_stock_mhz && p1533_restore_mhz &&
        p1533_restore_khz>=1053000u && p1273_rate_matches(p1533_restore_mhz,p1533_restore_khz) &&
        (p1533_reason==128u || p1533_reason==144u ||
         (mode==1 && p1537_is_active() && p1533_reason==160u)) &&
        __atomic_load_n(&p1533_io_abort,__ATOMIC_ACQUIRE) &&
        !__atomic_load_n(&p1533_cancel,__ATOMIC_ACQUIRE) &&
        !__atomic_load_n(&p1533_dvfs_error,__ATOMIC_ACQUIRE) &&
        !__atomic_load_n(&p1533_transition,__ATOMIC_ACQUIRE) &&
        !__atomic_load_n(&p1533_ufs_refs,__ATOMIC_ACQUIRE) &&
        __atomic_load_n(&p1534_io_ready,__ATOMIC_ACQUIRE)==2 &&
        !__atomic_load_n(&p1534_io_errors,__ATOMIC_ACQUIRE) && !p1534_io_error &&
        p1534_restore_at && hakios_p124_ufs_safe();
}
/* Demand-only abort, separate from crossing I/O witness. Stock must
 * already be restored and all fault/overlap/transport guards clear.
 * At most two re-admissions in original window, no new pulse budget. */
static bool p1554_retry_demand_restored(unsigned mode,unsigned state){
    return hakios_p1554_requested() && p1545_floor_profile && p1537_is_active() &&
        mode==1 && state==5 && p1533_mode==1 && (p1533_reason==32u || (hakios_p1563_requested() && p1533_reason==4u)) &&
        p1554_demand_retries<2u && p1534_attempts[1]<p1537_attempt_limit(1) &&
        p1533_begin && p1533_stock_mhz && p1533_restore_mhz &&
        p1533_restore_khz==1053000u && p1273_rate_matches(p1533_restore_mhz,1053000u) &&
        p1534_restore_at &&
        !__atomic_load_n(&p1533_cancel,__ATOMIC_ACQUIRE) &&
        !__atomic_load_n(&p1533_io_abort,__ATOMIC_ACQUIRE) &&
        !__atomic_load_n(&p1533_overlap,__ATOMIC_ACQUIRE) &&
        !__atomic_load_n(&p1533_transition,__ATOMIC_ACQUIRE) &&
        !__atomic_load_n(&p1533_dvfs_error,__ATOMIC_ACQUIRE) &&
        !__atomic_load_n(&p1534_io_errors,__ATOMIC_ACQUIRE) && !p1534_io_error;
}
static bool p1554_retry_demand(unsigned mode,unsigned state){
    return p1554_retry_demand_restored(mode,state) && clusters[0].cur==1053000u &&
        !__atomic_load_n(&p1533_ufs_refs,__ATOMIC_ACQUIRE) && hakios_p124_ufs_safe();
}
static void p1534_rate_observe(uint64_t now,uint32_t khz){
    unsigned s=__atomic_load_n(&p1533_phase,__ATOMIC_ACQUIRE);
    if(s!=2 && s!=3)return;
    if(khz==s9_p124_floor_request(p1533_mode)){
        if(!p1534_low_begin)p1534_low_begin=now;
    }else if(p1534_low_begin){
        if(now>=p1534_low_begin)p1534_low_total+=now-p1534_low_begin;
        p1534_low_begin=0;
    }
}
static bool p1536_worker_window(unsigned mode){return mode==1 && p1530_work_state==2 && p1530_work_cmd==5 && (__atomic_load_n(&p1536_stage,__ATOMIC_ACQUIRE)==1 || __atomic_load_n(&p1536_stage,__ATOMIC_ACQUIRE)==2);}
static bool p1536_worker(void){
    proc_t p=proc_find(proc_selfpid());if(!p)return false;
    const char *name=proc_best_name(p);bool ok=name && !strcmp(name,"p1536_ufs_write");proc_rele(p);return ok;
}
static bool p1536_worker_identity(void){
    uint64_t tid=0,task=0;uint32_t pid=0;hakios_p1273_identity(&tid,&task,&pid);
    return p1536_worker() && p1530_work_state==2 && p1530_work_cmd==5 && p1536_ticket==(unsigned)p1530_work_ticket() &&
        tid==p1536_tid && task==p1536_task && pid==p1536_pid;
}
static unsigned p1533_guard(unsigned mode,uint64_t now,bool start){
    unsigned why=0;
    int b=hakios_exynos_tmu_zone_mc(0),l=hakios_exynos_tmu_zone_mc(1),g=hakios_exynos_tmu_zone_mc(2),bat=hakios_battery_temperature();
    if(!p1530_work_awake() || !p124_enabled || !gov_running || gov_policy!=2 ||
       ocp_on || clusters[0].online!=4 || clusters[1].online!=4 || hakios_cpu_exit_mask ||
       big_cores!=SCION_BIG_CORES || !__atomic_load_n(&p152_start_done,__ATOMIC_ACQUIRE) ||
       __atomic_load_n(&p124_cpu_until,__ATOMIC_ACQUIRE) || __atomic_load_n(&p12_cpu_mode,__ATOMIC_ACQUIRE) ||
       __atomic_load_n(&hakios_p1274_deadline,__ATOMIC_ACQUIRE) || hakios_p127_mode() ||
       p1530_work_state==1 || (p1530_work_state==2 && !p1536_worker_window(mode)))why|=1;
    if(b<0 || l<0 || g<0 || bat<=0 || hakios_exynos_tmu_age_ms()>2000 ||
       p143_thermal_mask(b,l,g,bat) || hakios_p152_state()>=3 ||
       (!start && !s9_p1241_rise_ok(b,l,g,p1533_initial[0],p1533_initial[1],p1533_initial[2])))why|=2;
    if(!hakios_p123_input_quiet(now) || frames_moving(now) || touch_held(now))why|=4;
    if(clusters[0].floor!=1053000u || !p124_rate_present(&clusters[0],s9_p124_floor_request(mode)) ||
       s9_p124_floor_request(mode)<clusters[0].dt_min || ceiling_now(&clusters[0])<1053000u ||
       !hakios_p124_ufs_safe() || p13_ufs_block_floor())why|=8;
    if(__atomic_load_n(&p1533_ufs_refs,__ATOMIC_ACQUIRE) || hakios_p124_ufs_busy())why|=16;
    if(clusters[0].sum_now>=80u || clusters[1].sum_now>=160u)why|=32;
    if(!start && (__atomic_load_n(&p1533_cancel,__ATOMIC_ACQUIRE) || (p1537_is_active() && now>=p1537_until)))why|=64;
    if(!start && __atomic_load_n(&p1533_io_abort,__ATOMIC_ACQUIRE))why|=128;
    return why;
}
static uint32_t p1533_floor(uint64_t now){
    if(__atomic_load_n(&p1533_phase,__ATOMIC_ACQUIRE)!=2 || now>=p1533_until ||
       p1533_guard(p1533_mode,now,false))return 0;
    return s9_p124_floor_request(p1533_mode);
}
static void p1533_restore(uint64_t now,unsigned reason){
    p1540_restore_enter=mach_absolute_time();
    p1533_reason=reason;p1533_restore_until=now+p1274_ticks_ms(3000);
    __atomic_store_n(&p1533_phase,3,__ATOMIC_RELEASE);
}
static void p1533_tick(uint64_t now){
    unsigned state=__atomic_load_n(&p1533_phase,__ATOMIC_ACQUIRE);
    if(p1537_is_active() && now>=p1537_until && (state==1 || state==2))__atomic_store_n(&p1533_cancel,1,__ATOMIC_RELEASE);
    if(state==1){
        unsigned why=p1533_guard(p1533_mode,now,true);
        if(__atomic_load_n(&p1533_cancel,__ATOMIC_ACQUIRE) || now>=p1533_queue_until){
            p1533_reason=__atomic_load_n(&p1533_cancel,__ATOMIC_ACQUIRE)?64u:(why|256u);
            if(__atomic_load_n(&p1533_dvfs_error,__ATOMIC_ACQUIRE)){p1533_reason|=2048;__atomic_store_n(&p1533_phase,6,__ATOMIC_RELEASE);return;}
            if(p1545_floor_profile && p1537_is_active()){
                p1545_noentry_mhz=0;
                if(!__atomic_load_n(&p1533_transition,__ATOMIC_ACQUIRE) && clusters[0].cur==1053000u){
                    uint32_t stock=measure_mhz(&clusters[0]);if(p1273_rate_matches(stock,1053000u))p1545_noentry_mhz=stock;
                }
            }
            /* Never entered ACTIVE: no changed floor to restore. */
            __atomic_store_n(&p1533_phase,5,__ATOMIC_RELEASE);return;
        }
        uint64_t last=__atomic_load_n(&p1533_ufs_last,__ATOMIC_ACQUIRE);
        if(p1545_floor_profile && p1537_is_active()){
            uint64_t flush=__atomic_load_n(&p1534_flush_at,__ATOMIC_ACQUIRE);
            unsigned mask=why;
            if(!flush || now<flush)mask|=512u;
            else if(now-flush>p1274_ticks_ms(750)){mask|=1024u;p1545_expired=1;}
            else if(now-flush<p1274_ticks_ms(p1542_floor_delay_ms))mask|=4096u;
            if(last && (now<last || now-last<p1274_ticks_ms(300)))mask|=8192u;
            if(clusters[0].cur!=1053000u)mask|=16384u;
            if(p1545_last_check && now>=p1545_last_check && now-p1545_last_check>p1545_max_gap)p1545_max_gap=now-p1545_last_check;
            p1545_last_check=now;p1545_checks++;p1545_admit_mask|=mask;p1545_admit_last=mask;
            if(flush && now>=flush && now-flush>p1545_max_flush_age)p1545_max_flush_age=now-flush;
            p1545_last_io_age=last && now>=last?now-last:0;
        }
        if(why || !p1534_flush_fresh(now) || (last && (now<last || now-last<p1274_ticks_ms(((p1545_floor_profile && p1537_is_active()) || (p1544_floor_quiet && p1542_floor_delay_ms==500u))?300:100))) || clusters[0].cur!=1053000u)return;
        uint64_t flush=__atomic_load_n(&p1534_flush_at,__ATOMIC_ACQUIRE);
        if(p1542_floor_delay_ms && (now<flush || now-flush<p1274_ticks_ms(p1542_floor_delay_ms)))return;
        uint32_t m=measure_mhz(&clusters[0]);
        if(!p1273_rate_matches(m,1053000u) || !p1534_flush_fresh(mach_absolute_time()) || p1533_guard(p1533_mode,mach_absolute_time(),true)){
            if(p1545_floor_profile && p1537_is_active()){p1545_admit_mask|=32768u;p1545_admit_last|=32768u;}
            return;
        }
        if(p1545_floor_profile && p1537_is_active()){
            uint64_t check=mach_absolute_time(),io=__atomic_load_n(&p1533_ufs_last,__ATOMIC_ACQUIRE);
            if(io && (check<io || check-io<p1274_ticks_ms(300))){p1545_admit_mask|=8192u;p1545_admit_last|=8192u;return;}
        }
        p1533_stock_mhz=m;
        p1533_initial[0]=hakios_exynos_tmu_zone_mc(0);p1533_initial[1]=hakios_exynos_tmu_zone_mc(1);p1533_initial[2]=hakios_exynos_tmu_zone_mc(2);
        p1533_begin=mach_absolute_time();
        unsigned pulse_ms=p1536_long?3500:2500;
        if(p1537_is_active() && p1538_adaptive_long && p1538_adaptive_quiet>=2) pulse_ms=4000;
        p1533_until=p1533_begin+p1274_ticks_ms(pulse_ms);
        p1533_sample_at=p1533_begin;p1533_low_ticks=0;
        __atomic_store_n(&p1533_phase,2,__ATOMIC_RELEASE);
        /* No added serial log during the quiet pulse. Host reads terminal evidence. */
        return;
    }
    if(state==2){
        unsigned why=p1533_guard(p1533_mode,now,false);
        if(why || now>=p1533_until){p1533_restore(now,why);return;}
        if(now-p1533_sample_at>=p1274_ticks_ms(400)){
            uint32_t target=s9_p124_floor_request(p1533_mode);
            uint32_t cur=clusters[0].cur,m=cur==target?measure_mhz(&clusters[0]):0;
            if(cur==target && p1273_rate_matches(m,target) && !p1533_guard(p1533_mode,mach_absolute_time(),false)){
                p1533_samples++;p1533_low_mhz=m;p1533_low_ticks+=now-p1533_sample_at;
                if(p1533_mode==1){
                    __atomic_store_n(&p1535_sample_epoch,__atomic_load_n(&p1535_rate_epoch,__ATOMIC_SEQ_CST),__ATOMIC_RELAXED);
                    __atomic_store_n(&p1535_sample_at,mach_absolute_time(),__ATOMIC_RELAXED);
                    __atomic_store_n(&p1535_sample_seq,p1533_seq,__ATOMIC_RELEASE);
                }
            }
            p1533_sample_at=now;
        }
        return;
    }
    if(state!=3)return;
    /* Thermal/demand ceiling wins. Do not force a stock rate past it. */
    if(clusters[0].cur>=1053000u && !__atomic_load_n(&p1533_transition,__ATOMIC_ACQUIRE)){
        uint32_t cur=clusters[0].cur,m=measure_mhz(&clusters[0]);
        if(cur==clusters[0].cur && p1273_rate_matches(m,cur)){
            p1533_restore_mhz=m;p1533_restore_khz=cur;p1534_restore_at=mach_absolute_time();
            p1534_rate_observe(p1534_restore_at,cur);
            if(p1537_is_active())__atomic_add_fetch(&p1537_ack_ticks,p1534_low_total,__ATOMIC_RELEASE);
            if(__atomic_load_n(&p1533_dvfs_error,__ATOMIC_ACQUIRE)){p1533_reason|=2048;__atomic_store_n(&p1533_phase,6,__ATOMIC_RELEASE);return;}
            bool pass=!p1533_reason && p1533_samples>=(p1536_long?5u:3u) && p1533_low_ticks>=p1274_ticks_ms(p1536_long?2000:1200) &&
                !__atomic_load_n(&p1533_io_abort,__ATOMIC_ACQUIRE) && !__atomic_load_n(&p1533_overlap,__ATOMIC_ACQUIRE) &&
                !__atomic_load_n(&p1533_ufs_refs,__ATOMIC_SEQ_CST) && !__atomic_load_n(&p1534_io_errors,__ATOMIC_ACQUIRE) && hakios_p124_ufs_safe();
            if(pass && p1533_mode==1)p1533_pass949=1;
            if(p1537_is_active())p1538_adaptive_quiet=pass?p1538_adaptive_quiet+1:0;
            if(!pass && !p1533_reason)p1533_reason=512;
            say("p1533-floor: terminal seq=%u mode=%u pass=%u reason=%u samples=%u restore_mhz=%u\n",p1533_seq,p1533_mode,(unsigned)pass,p1533_reason,p1533_samples,m);
            if(hakios_p1556_requested() && __atomic_load_n(&p1534_io_ready,__ATOMIC_ACQUIRE)==2 && !__atomic_load_n(&p1533_ufs_refs,__ATOMIC_ACQUIRE)){
                say("p1556-floor-io: seq=%u reason=%u pid=%u op=%u part=%u bytes=%llu at=%llu end=%llu restore=%llu error=%d scope=native_reservation_not_application_origin\n",
                    p1533_seq,p1533_reason,p1534_io_pid,p1534_io_op,p1534_io_part,(unsigned long long)p1534_io_bytes,
                    (unsigned long long)p1534_io_at,(unsigned long long)p1534_io_end,(unsigned long long)p1534_restore_at,p1534_io_error);
            }
            __atomic_store_n(&p1533_phase,pass?4u:5u,__ATOMIC_RELEASE);
            return;
        }
    }
    if(now>=p1533_restore_until){p1533_reason|=1024;__atomic_store_n(&p1533_phase,6,__ATOMIC_RELEASE);}
}
/* Governor-owned automatic requests use exactly the same admission and
 * flush-ticket initialization as the host path. No extra rate writer. */
static unsigned p1541_auto,p1541_auto_stop,p1541_auto_quiet,p1541_auto_seen;
static uint64_t p1541_auto_next;
/* Preserve the last completed native abort even if a subsequent ticket
 * succeeds. Native identity still is not original application identity. */
static struct {
    uint32_t seq,reason,pid,part,op;
    uint64_t task,tid,bytes,at,end,enter,ack,physical;
} p1541_abort;
static unsigned p1541_abort_count,p1542_auto_close,p1542_auto_waits,p1542_auto_wait_mask;
static uint64_t p1542_auto_last_wait;
static void p1542_auto_note(unsigned mask,uint64_t now){
    if(!p1542_auto_last_wait || now-p1542_auto_last_wait>=p1274_ticks_ms(1000)){
        p1542_auto_last_wait=now;p1542_auto_waits++;
        p1542_auto_wait_mask=mask;
    }
}
static int p1533_request(int v,bool automatic){
    if(v<0 || v>2)return EINVAL;
    P1277_ADMISSION(true,false);
    if(!lck_mtx_try_lock(&p1277_auto_lock))return EBUSY;
    unsigned state=__atomic_load_n(&p1533_phase,__ATOMIC_ACQUIRE);
    bool auto_live=__atomic_load_n(&p1541_auto,__ATOMIC_ACQUIRE)!=0;
    if((v && auto_live!=automatic) || (automatic && (!p1537_is_active() || v!=1 || __atomic_load_n(&p1541_auto_stop,__ATOMIC_ACQUIRE)))){
        lck_mtx_unlock(&p1277_auto_lock);return EBUSY;
    }
    if(!v){
        if(auto_live){__atomic_store_n(&p1541_auto_stop,1,__ATOMIC_RELEASE);}
        if(state==1 || state==2)__atomic_store_n(&p1533_cancel,1,__ATOMIC_RELEASE);
        lck_mtx_unlock(&p1277_auto_lock);return state==6?EIO:0;
    }
    bool adaptive=p1537_is_active() && v==1;
    bool prior_ok=adaptive && state==4 && p1533_mode==1 && p1533_pass949 && !p1533_reason && !p1533_dvfs_error && !p1533_transition;
    if((p1537_is_active() && (v!=1 || mach_absolute_time()>=p1537_until || __atomic_load_n(&p1537_ack_ticks,__ATOMIC_ACQUIRE)>=(p1538_adaptive_long?p1274_ticks_ms(p1543_floor_extended?28000:22000):p1274_ticks_ms(12500)))) ||
       p1533_busy() || __atomic_load_n(&p1535_probe_inflight,__ATOMIC_ACQUIRE) || p1534_attempts[v]>=p1537_attempt_limit((unsigned)v) || ((p1533_used&(1u<<v)) && !prior_ok && !p1534_retry_ok((unsigned)v,state) && !(automatic && (p1545_retry_noentry((unsigned)v,state) || p1554_retry_demand((unsigned)v,state)))) || (v==2 && !p1533_pass949)){
        lck_mtx_unlock(&p1277_auto_lock);return EPERM;
    }
    bool worker=v==1 && p1530_work_state==2 && p1530_work_cmd==5 && p1536_stage==0 && p1536_worker() && !p1533_used;
    if(!p1530_work_awake() || p1530_work_state==1 || (p1530_work_state==2 && !worker) || !p1277_auto_table() || __atomic_load_n(&p1533_ufs_refs,__ATOMIC_ACQUIRE)){
        lck_mtx_unlock(&p1277_auto_lock);return EBUSY;
    }
    if(automatic && p1545_no_entry((unsigned)v,state)){
        uint32_t mhz=measure_mhz(&clusters[0]);
        if(!p1273_rate_matches(mhz,1053000u) || p1533_guard(1,mach_absolute_time(),true)){
            lck_mtx_unlock(&p1277_auto_lock);return EBUSY;
        }
        p1545_noentry_mhz=mhz;
        say("p1545-noentry-retry: seq=%u stock_mhz=%u scope=never_entered\n",p1533_seq,mhz);
    }
    if(automatic && p1554_retry_demand((unsigned)v,state)){
        uint32_t mhz=measure_mhz(&clusters[0]);
        if(!p1273_rate_matches(mhz,1053000u) || p1533_guard(1,mach_absolute_time(),true)){
            lck_mtx_unlock(&p1277_auto_lock);return EBUSY;
        }
        p1554_demand_retries++;
        say("p1554-floor: previous_seq=%u demand_retry=%u stock_mhz=%u scope=bounded_clean_restore\n",p1533_seq,p1554_demand_retries,mhz);
        if(p1533_reason==4u)say("p1563-floor-retry: seq=%u reason=4 stock_mhz=%u scope=existing_budget_clean_restore\n",p1533_seq,mhz);
    }
    p1536_long=!worker && v==1 && p1536_qualified && !adaptive;
    p1533_mode=(unsigned)v;p1533_seq++;p1533_used|=1u<<v;p1534_attempts[v]++;
    /* Bounded phase diversity within the original <=750ms flush witness.
     * Never defer or suppress storage work. */
    p1542_floor_delay_ms=automatic?(p1545_floor_profile?100u:(p1544_floor_quiet?500u:100u+200u*((p1534_attempts[v]-1u)%3u))):0u;
    p1545_witnesses=p1545_admit_mask=p1545_admit_last=p1545_checks=p1545_expired=0;
    p1545_last_check=p1545_max_gap=p1545_max_flush_age=p1545_last_io_age=p1545_last_witness=p1545_pre_at=0;p1545_pre_seq=p1545_pre_checks=p1545_pre_mask=p1545_witness_rejects=0;
    if(worker){
        hakios_p1273_identity(&p1536_tid,&p1536_task,&p1536_pid);
        p1536_ticket=(unsigned)p1530_work_ticket();p1536_seq=p1533_seq;
        p1536_payload_hash=0;p1536_payload_seen=0;__atomic_store_n(&p1536_stage,1,__ATOMIC_RELEASE);
    }
    __atomic_store_n(&p1535_probe_claimed,0,__ATOMIC_RELEASE);
    __atomic_store_n(&p1535_sample_seq,0,__ATOMIC_RELEASE);
    p1535_io_epoch_a=p1535_io_epoch_z=0;p1535_io_khz_a=p1535_io_khz_z=0;
    __atomic_store_n(&p1534_flush_at,0,__ATOMIC_RELEASE);
    p1534_restore_at=p1534_low_begin=p1534_low_total=0;
    p1540_restore_enter=p1540_restore_ack=0;
    p1534_io_at=p1534_io_end=p1534_io_tid=p1534_io_task=p1534_io_bytes=0;
    p1534_io_pid=p1534_io_op=p1534_io_part=0;p1534_io_error=0;
    __atomic_store_n(&p1534_io_claim,0,__ATOMIC_RELEASE);
    __atomic_store_n(&p1534_io_ready,0,__ATOMIC_RELEASE);
    __atomic_store_n(&p1534_io_errors,0,__ATOMIC_RELEASE);
    p1533_reason=p1533_samples=p1533_stock_mhz=p1533_low_mhz=p1533_restore_mhz=p1533_restore_khz=0;
    p1533_begin=p1533_until=p1533_low_ticks=0;
    __atomic_store_n(&p1533_cancel,0,__ATOMIC_RELEASE);
    __atomic_store_n(&p1533_dvfs_error,0,__ATOMIC_RELEASE);
    __atomic_store_n(&p1533_io_abort,0,__ATOMIC_RELEASE);
    __atomic_store_n(&p1533_overlap,0,__ATOMIC_RELEASE);
    /* P1552 only: allow a second naturally due 5s flush to qualify
     * before spending a ticket on no-entry. This extends QUEUED stock
     * time only, never the low pulse, ACK budget or 180s window. */
    unsigned queue_ms=automatic && p1545_floor_profile && hakios_p1552_requested()?12000u:8000u;
    p1533_queue_until=mach_absolute_time()+p1274_ticks_ms(queue_ms);
    if(automatic && p1545_floor_profile && queue_ms==12000u)say("p1552-floor: seq=%u queue_ms=%u scope=stock_wait_no_extra_flush\n",p1533_seq,queue_ms);
    __atomic_store_n(&p1533_phase,1,__ATOMIC_RELEASE);
    lck_mtx_unlock(&p1277_auto_lock);
    (void)thread_wakeup_prim((event_t)&boost_event,FALSE,THREAD_AWAKENED);
    return 0;
}
static int p1533_floor_ctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    int v=0,e=sysctl_io_number(req,v,sizeof(v),&v,NULL);
    if(e || !req->newptr)return e;
    return p1533_request(v,false);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1533_floor_ctl,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1533_floor_ctl,"I","Bounded same-mode clean I/O abort retry; 832 requires qualified 949");
static int p1533_floor_stats(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    unsigned state=__atomic_load_n(&p1533_phase,__ATOMIC_ACQUIRE);
    uint64_t ns=0;absolutetime_to_nanoseconds(p1533_low_ticks,&ns);
    char out[512];int n=snprintf(out,sizeof(out),"version=1 state=%u seq=%u mode=%u used=%u pass949=%u reason=%u samples=%u stock_mhz=%u low_mhz=%u restore_mhz=%u restore_khz=%u sample_span_ms=%llu cur=%u refs=%u io_abort=%u overlap=%u transition=%u dvfs_error=%u gate=%u",
        state,p1533_seq,p1533_mode,p1533_used,p1533_pass949,p1533_reason,p1533_samples,p1533_stock_mhz,p1533_low_mhz,p1533_restore_mhz,p1533_restore_khz,(unsigned long long)(ns/NSEC_PER_MSEC),clusters[0].cur,__atomic_load_n(&p1533_ufs_refs,__ATOMIC_ACQUIRE),__atomic_load_n(&p1533_io_abort,__ATOMIC_ACQUIRE),__atomic_load_n(&p1533_overlap,__ATOMIC_ACQUIRE),__atomic_load_n(&p1533_transition,__ATOMIC_ACQUIRE),__atomic_load_n(&p1533_dvfs_error,__ATOMIC_ACQUIRE),p1533_busy()?0:p1533_guard(1,mach_absolute_time(),true));
    if(n<0 || (size_t)n>=sizeof(out))return EOVERFLOW;
    if(state!=__atomic_load_n(&p1533_phase,__ATOMIC_ACQUIRE))return EBUSY;
    return SYSCTL_OUT(req,out,(size_t)n+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1533_floor_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1533_floor_stats,"A","Measured quiet pulse and verified restore; no I/O hold");
/* Only the existing var_sync worker may report a successful normal flush.
 * This is a timing hint, not permission for I/O or a durability proof. */
static int p1534_flush_pending(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(req->newptr)return EPERM;
    if(!lck_mtx_try_lock(&p1277_auto_lock))return EBUSY;
    int v=!(p1545_floor_profile && p1537_is_active()) && __atomic_load_n(&p1533_phase,__ATOMIC_ACQUIRE)==1 && !__atomic_load_n(&p1534_flush_at,__ATOMIC_ACQUIRE)?(int)p1533_seq:0;
    lck_mtx_unlock(&p1277_auto_lock);return SYSCTL_OUT(req,&v,sizeof(v));
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1534_flush_pending,CTLTYPE_INT|CTLFLAG_RD|CTLFLAG_LOCKED,NULL,0,p1534_flush_pending,"I","Queued awake floor ticket awaiting normal flush");
static int p1534_flush_done(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    int v=0,e=sysctl_io_number(req,v,sizeof(v),&v,NULL);
    if(e || !req->newptr)return e==EAGAIN?EBUSY:e;
    if(v<=0 || !p1530_work_saver())return EPERM;
    if(!lck_mtx_try_lock(&p1277_auto_lock))return EBUSY;
    uint64_t now=mach_absolute_time();
    bool ok=!(p1545_floor_profile && p1537_is_active()) && __atomic_load_n(&p1533_phase,__ATOMIC_ACQUIRE)==1 && (unsigned)v==p1533_seq &&
        now<p1533_queue_until && !__atomic_load_n(&p1534_flush_at,__ATOMIC_ACQUIRE) && p1530_work_awake();
    if(ok)__atomic_store_n(&p1534_flush_at,now,__ATOMIC_RELEASE);
    lck_mtx_unlock(&p1277_auto_lock);
    if(ok)(void)thread_wakeup_prim((event_t)&boost_event,FALSE,THREAD_AWAKENED);
    return ok?0:ECANCELED;
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1534_flush_done,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED,NULL,0,p1534_flush_done,"I","var_sync post-flush exact ticket hint only");
/* Before an already-due normal flush: quiet is a qualification, not
 * permission to defer it. A second distinct genuine completion may replace
 * an expired witness, within the same 8s ticket and original freshness. */
static int p1545_flush_ticket(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(req->newptr || !p1530_work_saver())return EPERM;
    if(!lck_mtx_try_lock(&p1277_auto_lock))return EBUSY;
    uint64_t now=mach_absolute_time(),last=__atomic_load_n(&p1533_ufs_last,__ATOMIC_ACQUIRE);
    int v=0;
    if(p1545_floor_profile && p1537_is_active() && __atomic_load_n(&p1533_phase,__ATOMIC_ACQUIRE)==1 && now<p1533_queue_until){
        unsigned mask=p1533_guard(1,now,true);
        /* P1557: a recent *completed* I/O need not reject a ticket for
         * an already-due normal flush. ACTIVE admission still requires
         * 300ms of quiet AFTER the real flush and the full live guards. */
        if(last && (now<last || (!hakios_p1557_requested() && now-last<p1274_ticks_ms(300))))mask|=8192u;
        if(__atomic_load_n(&p1533_ufs_refs,__ATOMIC_ACQUIRE))mask|=16u;
        if(p1545_witnesses>=2 || p1534_flush_fresh(now))mask|=65536u;
        p1545_pre_checks++;p1545_pre_mask|=mask;
        if(!mask){v=(int)p1533_seq;p1545_pre_seq=(unsigned)v;p1545_pre_at=now;}
    }
    lck_mtx_unlock(&p1277_auto_lock);return SYSCTL_OUT(req,&v,sizeof(v));
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1545_flush_ticket,CTLTYPE_INT|CTLFLAG_RD|CTLFLAG_LOCKED,NULL,0,p1545_flush_ticket,"I","Quiet-qualified preflush ticket");
struct p1545_flush_msg {uint64_t ticket,begin,end;};
static int p1545_flush_witness(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(!req->newptr || req->newlen!=sizeof(struct p1545_flush_msg) || !p1530_work_saver())return EPERM;
    struct p1545_flush_msg msg;int e=SYSCTL_IN(req,&msg,sizeof(msg));if(e)return e;
    if(!lck_mtx_try_lock(&p1277_auto_lock))return EBUSY;
    uint64_t now=mach_absolute_time();
    bool ok=p1545_floor_profile && p1537_is_active() && __atomic_load_n(&p1533_phase,__ATOMIC_ACQUIRE)==1 &&
        msg.ticket==p1533_seq && msg.ticket==p1545_pre_seq && p1545_pre_at && msg.begin>=p1545_pre_at &&
        msg.begin-p1545_pre_at<=p1274_ticks_ms(750) && now<p1533_queue_until && p1545_witnesses<2 &&
        msg.begin && msg.begin<=msg.end && msg.end<=now && now-msg.end<=p1274_ticks_ms(750) &&
        msg.end>p1545_last_witness && !p1534_flush_fresh(now) && p1530_work_awake() &&
        !__atomic_load_n(&p1533_cancel,__ATOMIC_ACQUIRE);
    if(ok){p1545_pre_seq=0;p1545_pre_at=0;p1545_witnesses++;p1545_last_witness=msg.end;__atomic_store_n(&p1534_flush_at,msg.end,__ATOMIC_RELEASE);}
    else if(p1545_floor_profile && msg.ticket==p1533_seq && __atomic_load_n(&p1533_phase,__ATOMIC_ACQUIRE)==1)p1545_witness_rejects++;
    lck_mtx_unlock(&p1277_auto_lock);
    if(ok)(void)thread_wakeup_prim((event_t)&boost_event,FALSE,THREAD_AWAKENED);
    return ok?0:ECANCELED;
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1545_flush_witness,CTLTYPE_OPAQUE|CTLFLAG_WR|CTLFLAG_LOCKED,NULL,0,p1545_flush_witness,"S,p1545_flush_msg","Distinct actual successful normal flush timestamps");
static int p1534_floor_detail(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(req->newptr)return EPERM;
    if(!lck_mtx_try_lock(&p1277_auto_lock))return EBUSY;
    unsigned state=__atomic_load_n(&p1533_phase,__ATOMIC_ACQUIRE);
    if(state>=1 && state<=3){lck_mtx_unlock(&p1277_auto_lock);return EBUSY;}
    unsigned seq=p1533_seq,ready=__atomic_load_n(&p1534_io_ready,__ATOMIC_ACQUIRE);
    uint64_t restore_ns=0,low_ns=0;
    if(ready>=1 && p1534_restore_at>=p1534_io_at && p1534_io_at)absolutetime_to_nanoseconds(p1534_restore_at-p1534_io_at,&restore_ns);
    absolutetime_to_nanoseconds(p1534_low_total,&low_ns);
    char out[512];int n=snprintf(out,sizeof(out),"version=1 seq=%u attempts949=%u attempts832=%u retry=%u flush=%llu begin=%llu restore=%llu ack_low_us=%llu abort_restore_us=%llu io_ready=%u io_errors=%u scope=ack_residency_not_physical",
        seq,p1534_attempts[1],p1534_attempts[2],(unsigned)p1534_retry_ok(p1533_mode,state),
        (unsigned long long)__atomic_load_n(&p1534_flush_at,__ATOMIC_ACQUIRE),(unsigned long long)p1533_begin,(unsigned long long)p1534_restore_at,
        (unsigned long long)(low_ns/1000u),(unsigned long long)(restore_ns/1000u),ready,__atomic_load_n(&p1534_io_errors,__ATOMIC_ACQUIRE));
    lck_mtx_unlock(&p1277_auto_lock);
    if(n<0 || (size_t)n>=sizeof(out))return EOVERFLOW;return SYSCTL_OUT(req,out,(size_t)n+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1534_floor_detail,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1534_floor_detail,"A","Terminal attempt budget, flush and restore timing");
static int p1534_floor_io(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(req->newptr)return EPERM;
    if(!lck_mtx_try_lock(&p1277_auto_lock))return EBUSY;
    unsigned state=__atomic_load_n(&p1533_phase,__ATOMIC_ACQUIRE),ready=__atomic_load_n(&p1534_io_ready,__ATOMIC_ACQUIRE);
    if((state>=1 && state<=3) || ready==1 || __atomic_load_n(&p1533_ufs_refs,__ATOMIC_ACQUIRE)){lck_mtx_unlock(&p1277_auto_lock);return EBUSY;}
    char out[384];int n=snprintf(out,sizeof(out),"version=1 seq=%u ready=%u pid=%u tid=%llu task=%llu op=%u part=%u bytes=%llu at=%llu end=%llu error=%d scope=native_reservation_not_application_origin",
        p1533_seq,ready,p1534_io_pid,(unsigned long long)p1534_io_tid,(unsigned long long)p1534_io_task,p1534_io_op,p1534_io_part,(unsigned long long)p1534_io_bytes,
        (unsigned long long)p1534_io_at,(unsigned long long)p1534_io_end,p1534_io_error);
    lck_mtx_unlock(&p1277_auto_lock);if(n<0 || (size_t)n>=sizeof(out))return EOVERFLOW;return SYSCTL_OUT(req,out,(size_t)n+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1534_floor_io,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1534_floor_io,"A","First native reservation and completion, exact terminal ticket");
static int p1540_floor_timing(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(req->newptr)return EPERM;
    if(!lck_mtx_try_lock(&p1277_auto_lock))return EBUSY;
    unsigned state=__atomic_load_n(&p1533_phase,__ATOMIC_ACQUIRE);
    unsigned ready=__atomic_load_n(&p1534_io_ready,__ATOMIC_ACQUIRE);
    if((state>=1 && state<=3) || ready==1 || __atomic_load_n(&p1533_ufs_refs,__ATOMIC_ACQUIRE)){
        lck_mtx_unlock(&p1277_auto_lock);return EBUSY;
    }
    char out[384];
    int n=snprintf(out,sizeof(out),"version=1 seq=%u state=%u io_ready=%u io_at=%llu io_end=%llu restore_enter=%llu stock_ack=%llu physical=%llu scope=ordered_ticks_not_forced_restore",
        p1533_seq,state,ready,(unsigned long long)p1534_io_at,(unsigned long long)p1534_io_end,
        (unsigned long long)p1540_restore_enter,(unsigned long long)p1540_restore_ack,(unsigned long long)p1534_restore_at);
    lck_mtx_unlock(&p1277_auto_lock);
    if(n<0 || (size_t)n>=sizeof(out))return EOVERFLOW;
    return SYSCTL_OUT(req,out,(size_t)n+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1540_floor_timing,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1540_floor_timing,"A","Terminal governor timing split; no I/O delay or write authority");
/* Explicit fixed SYSTEM sentinel. No exception to the ordinary I/O abort.
 * One read per candidate ticket. A concurrent transition invalidates evidence,
 * never holds up the normal governor or I/O. */
unsigned hakios_p1535_probe_begin(void);
static unsigned p1535_probe_begin_locked(bool scratch){
    uint64_t now=mach_absolute_time();
    uint64_t epoch=__atomic_load_n(&p1535_rate_epoch,__ATOMIC_SEQ_CST);
    unsigned sample_seq=__atomic_load_n(&p1535_sample_seq,__ATOMIC_ACQUIRE);
    uint64_t at=__atomic_load_n(&p1535_sample_at,__ATOMIC_RELAXED);
    bool ok=__atomic_load_n(&p1533_phase,__ATOMIC_ACQUIRE)==2 && p1533_mode==1 &&
        (scratch?(p1536_stage==1 && p1536_worker_identity()):!p1536_worker_window(1)) &&
        sample_seq==p1533_seq && sample_seq && at && now>=at && now-at<=p1274_ticks_ms(600) &&
        __atomic_load_n(&p1535_sample_epoch,__ATOMIC_RELAXED)==epoch &&
        now<p1533_until && !p1533_guard(1,now,false) &&
        __atomic_load_n(&clusters[0].cur,__ATOMIC_ACQUIRE)==949000u &&
        !(epoch&1u) && epoch==__atomic_load_n(&p1535_rate_epoch,__ATOMIC_SEQ_CST) &&
        !__atomic_load_n(&p1533_transition,__ATOMIC_SEQ_CST) &&
        !__atomic_load_n(&p1535_probe_claimed,__ATOMIC_ACQUIRE) &&
        !__atomic_load_n(&p1534_io_claim,__ATOMIC_ACQUIRE);
    unsigned seq=0;
    if(ok){
        __atomic_store_n(&p1535_probe_claimed,1,__ATOMIC_RELEASE);
        __atomic_store_n(&p1535_probe_inflight,1,__ATOMIC_RELEASE);
        p1535_probe_epoch=epoch;p1535_probe_sample_at=at;seq=p1533_seq;
    }
    return seq;
}
unsigned hakios_p1535_probe_begin(void){
    if(!lck_mtx_try_lock(&p1277_auto_lock))return 0;
    unsigned seq=p1535_probe_begin_locked(false);lck_mtx_unlock(&p1277_auto_lock);return seq;
}
static bool p1535_same_rate_window(uint32_t a,uint32_t z,uint64_t ea,uint64_t ez,uint64_t expected){
    return a==949000u && z==949000u && ea==ez && ea==expected && !(ea&1u);
}
bool hakios_p1535_probe_end(unsigned seq,unsigned part,int error);
bool hakios_p1535_probe_end(unsigned seq,unsigned part,int error){
    uint64_t tid=0,task=0;uint32_t pid=0;hakios_p1273_identity(&tid,&task,&pid);
    bool ok=seq && seq==p1533_seq && !error &&
        __atomic_load_n(&p1534_io_ready,__ATOMIC_ACQUIRE)==2 &&
        p1534_io_tid==tid && p1534_io_task==task && p1534_io_pid==pid &&
        p1534_io_op==0 && p1534_io_part==part && p1534_io_bytes==16384 &&
        !p1534_io_error && p1534_io_end>=p1534_io_at &&
        p1534_io_at>=p1535_probe_sample_at && p1534_io_at-p1535_probe_sample_at<=p1274_ticks_ms(600) &&
        p1535_same_rate_window(p1535_io_khz_a,p1535_io_khz_z,p1535_io_epoch_a,p1535_io_epoch_z,p1535_probe_epoch);
    __atomic_store_n(&p1535_probe_inflight,0,__ATOMIC_RELEASE);
    return ok;
}
/* The worker writes ONLY a fresh private scratch file. Match the entire
 * deterministic payload at the existing native write boundary; metadata,
 * async attribution, split writes and any transition cannot qualify. */
static uint64_t p1536_expected_hash(unsigned ticket){
    uint32_t seed=0x15360000u^(ticket*3u+2u);
    uint64_t h=0xcbf29ce484222325ULL;
    for(unsigned i=0;i<16384u;i++){seed=seed*1664525u+1013904223u;h=(h^(seed>>24))*0x100000001b3ULL;}
    return h;
}
void hakios_p1536_write_payload(unsigned tag,const uint8_t *src,uint64_t len);
void hakios_p1536_write_payload(unsigned tag,const uint8_t *src,uint64_t len){
    if(tag!=2 || len!=16384 || !src || __atomic_load_n(&p1536_stage,__ATOMIC_ACQUIRE)!=2 ||
       __atomic_load_n(&p1534_io_ready,__ATOMIC_ACQUIRE)!=1 || p1534_io_tid!=p1536_tid ||
       p1534_io_task!=p1536_task || p1534_io_pid!=p1536_pid || p1534_io_op!=1)return;
    /* Never hash/export unrelated payloads: compare the fixed test bytes. */
    uint32_t seed=0x15360000u^(p1536_ticket*3u+2u);
    uint64_t h=0xcbf29ce484222325ULL;
    for(unsigned i=0;i<16384u;i++){
        seed=seed*1664525u+1013904223u;
        if(src[i]!=(uint8_t)(seed>>24))return;
        h=(h^(seed>>24))*0x100000001b3ULL;
    }
    p1536_payload_hash=h;__atomic_store_n(&p1536_payload_seen,1,__ATOMIC_RELEASE);
}
static int p1536_write_claim(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    int v=0,e=sysctl_io_number(req,v,sizeof(v),&v,NULL);
    if(e || !req->newptr)return e==EAGAIN?EBUSY:e;
    if(!lck_mtx_try_lock(&p1277_auto_lock))return EBUSY;
    unsigned seq=v>0 && (unsigned)v==p1536_ticket?p1535_probe_begin_locked(true):0;
    if(seq)__atomic_store_n(&p1536_stage,2,__ATOMIC_RELEASE);
    lck_mtx_unlock(&p1277_auto_lock);return seq?0:ECANCELED;
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1536_write_claim,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED,NULL,0,p1536_write_claim,"I","Exact fixed scratch worker may claim one measured 949 write");
static int p1536_write_finish(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    int v=0,e=sysctl_io_number(req,v,sizeof(v),&v,NULL);
    if(e || !req->newptr)return e==EAGAIN?EBUSY:e;
    if(!lck_mtx_try_lock(&p1277_auto_lock))return EBUSY;
    unsigned state=__atomic_load_n(&p1533_phase,__ATOMIC_ACQUIRE);
    bool ok=v>0 && (unsigned)v==p1536_ticket && p1536_worker_identity() &&
        (p1536_stage==1 || p1536_stage==2) && p1536_seq==p1533_seq &&
        (state==4 || state==5) && !__atomic_load_n(&p1533_transition,__ATOMIC_ACQUIRE) &&
        !__atomic_load_n(&p1533_dvfs_error,__ATOMIC_ACQUIRE) && clusters[0].cur==1053000u &&
        !__atomic_load_n(&p1533_ufs_refs,__ATOMIC_ACQUIRE) && hakios_p124_ufs_safe();
    if(!ok && v>0 && (unsigned)v==(unsigned)p1530_work_ticket() && p1530_work_state==2 && p1530_work_cmd==5 && p1536_worker() && !p1536_stage && state==0 && !p1533_used){
        p1536_ticket=(unsigned)v;p1536_stage=5;ok=true;
        lck_mtx_unlock(&p1277_auto_lock);return 0;
    }
    if(ok){
        bool exposed=p1536_stage==2 && state==5 && p1534_retry_ok(1,state) &&
            p1533_samples && p1273_rate_matches(p1533_low_mhz,949000u) &&
            __atomic_load_n(&p1533_overlap,__ATOMIC_ACQUIRE)==1 &&
            p1534_io_tid==p1536_tid && p1534_io_task==p1536_task && p1534_io_pid==p1536_pid &&
            p1534_io_op==1 && p1534_io_bytes==16384 &&
            __atomic_load_n(&p1536_payload_seen,__ATOMIC_ACQUIRE) && p1536_payload_hash==p1536_expected_hash(p1536_ticket) &&
            p1534_io_at>=p1535_probe_sample_at && p1534_io_at-p1535_probe_sample_at<=p1274_ticks_ms(600) &&
            p1534_io_end>=p1534_io_at && p1534_restore_at>=p1534_io_end &&
            p1535_same_rate_window(p1535_io_khz_a,p1535_io_khz_z,p1535_io_epoch_a,p1535_io_epoch_z,p1535_probe_epoch);
        /* Worker only sends finish after fullfsync, reopen/byte comparison
         * and stock A-after. Reap of exact child must also succeed. */
        __atomic_store_n(&p1536_stage,exposed?4u:5u,__ATOMIC_RELEASE);
        __atomic_store_n(&p1535_probe_inflight,0,__ATOMIC_RELEASE);
    }
    lck_mtx_unlock(&p1277_auto_lock);return ok?0:ECANCELED;
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1536_write_finish,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED,NULL,0,p1536_write_finish,"I","Exact worker verified file and stock terminal, never grants ordinary I/O exemption");
static int p1536_write_stats(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(req->newptr)return EPERM;
    if(!lck_mtx_try_lock(&p1277_auto_lock))return EBUSY;
    unsigned state=__atomic_load_n(&p1533_phase,__ATOMIC_ACQUIRE);
    unsigned seen=state>=1 && state<=3?0:__atomic_load_n(&p1536_payload_seen,__ATOMIC_ACQUIRE);
    char out[320];snprintf(out,sizeof(out),"version=1 used=%u stage=%u ticket=%u seq=%u qualified=%u payload_seen=%u payload=%016llx long=%u scope=fixed_file_not_power_loss",
        p1536_used,p1536_stage,p1536_ticket,p1536_seq,p1536_qualified,seen,(unsigned long long)(seen?p1536_payload_hash:0),p1536_long);
    lck_mtx_unlock(&p1277_auto_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1536_write_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1536_write_stats,"A","Fixed scratch write evidence, qualified only after exact child exit");
/* Host-paced window uses existing 2.5s pulses and ordinary I/O abort.
 * No automatic re-arm; each new request still runs original admission.
 * A successful earlier boot is evidence, not a carried qualification bit. */
static int p1537_adaptive_ctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    int v=0,e=sysctl_io_number(req,v,sizeof(v),&v,NULL);
    if(e || !req->newptr)return e;
    if(v!=0 && v!=60 && v!=120 && v!=180)return EINVAL;
    if(!lck_mtx_try_lock(&p1277_auto_lock))return EBUSY;
    unsigned state=__atomic_load_n(&p1533_phase,__ATOMIC_ACQUIRE);
    if(!v){
        if(__atomic_load_n(&p1541_auto,__ATOMIC_ACQUIRE)){lck_mtx_unlock(&p1277_auto_lock);return EBUSY;}
        if(state==1 || state==2)__atomic_store_n(&p1533_cancel,1,__ATOMIC_RELEASE);
        if(p1533_busy()){lck_mtx_unlock(&p1277_auto_lock);return EBUSY;}
        __atomic_store_n(&p1537_active,0,__ATOMIC_RELEASE);lck_mtx_unlock(&p1277_auto_lock);return 0;
    }
    if(p1537_used || state || p1533_used || p1536_used || p1533_guard(1,mach_absolute_time(),true)){
        lck_mtx_unlock(&p1277_auto_lock);return EPERM;
    }
    p1537_used=1;p1538_adaptive_long=v==180;p1538_adaptive_quiet=0;__atomic_store_n(&p1537_ack_ticks,0,__ATOMIC_RELAXED);
    p1537_until=mach_absolute_time()+p1274_ticks_ms((unsigned)v*1000u);
    __atomic_store_n(&p1537_active,1,__ATOMIC_RELEASE);
    lck_mtx_unlock(&p1277_auto_lock);return 0;
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1537_adaptive,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1537_adaptive_ctl,"I","One explicit 60/120s or 180s progressive 949 window, max six/eight pulses");
static int p1537_adaptive_stats(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(req->newptr)return EPERM;
    if(!lck_mtx_try_lock(&p1277_auto_lock))return EBUSY;
    uint64_t now=mach_absolute_time(),ns=0,rem=0;
    absolutetime_to_nanoseconds(__atomic_load_n(&p1537_ack_ticks,__ATOMIC_ACQUIRE),&ns);
    if(p1537_is_active() && p1537_until>now)absolutetime_to_nanoseconds(p1537_until-now,&rem);
    char out[256];snprintf(out,sizeof(out),"version=1 used=%u active=%u remaining_ms=%llu attempts=%u ack_low_us=%llu progressive=%u quiet_streak=%u scope=bounded_pulses_not_sustained",
        p1537_used,(unsigned)p1537_is_active(),(unsigned long long)(rem/1000000u),p1534_attempts[1],(unsigned long long)(ns/1000u),p1538_adaptive_long,p1538_adaptive_quiet);
    lck_mtx_unlock(&p1277_auto_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1537_adaptive_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1537_adaptive_stats,"A","Adaptive window budget and accumulated ACK residency");

/* Opt in once per boot. A 180s window retains the tested 8-pulse and
 * 22s admission budget, 2.5/4s pulse lengths, exact fresh normal flush,
 * and clean I/O-abort retry only. No sustained floor, no boot override.
 * Auto state is published under auto_lock; the governor is sole ticker. */
static unsigned p1550_floor_started,p1550_floor_cancelled,p1550_floor_mask,p1550_floor_checks;
static uint64_t p1550_floor_quiet_at,p1550_floor_check_at,p1550_floor_first_at;
static void p1541_floor_begin_locked(int v){
    p1537_used=1;p1538_adaptive_long=1;p1538_adaptive_quiet=0;p1543_floor_extended=v==181;p1544_floor_quiet=v==182;p1545_floor_profile=v==183;p1545_noentries=p1545_noentry_mhz=0;
    p1541_auto_quiet=p1541_auto_seen=p1541_abort_count=0;
    p1542_auto_close=p1542_auto_waits=p1542_auto_wait_mask=0;p1542_auto_last_wait=0;p1542_floor_delay_ms=0;
    __atomic_store_n(&p1541_auto_stop,0,__ATOMIC_RELEASE);
    memset(&p1541_abort,0,sizeof(p1541_abort));
    p1541_auto_next=mach_absolute_time();
    __atomic_store_n(&p1537_ack_ticks,0,__ATOMIC_RELAXED);
    p1537_until=p1541_auto_next+p1274_ticks_ms(180000);
    __atomic_store_n(&p1537_active,1,__ATOMIC_RELEASE);
    __atomic_store_n(&p1541_auto,1,__ATOMIC_RELEASE);
}
/* Reuse the exact original bounded 183 controller. No new rate writer.
 * One admission per boot, five seconds of quiet after ordinary readiness.
 * Never initiate an extra flush or prolong an I/O reservation. */
static int p1550_floor_admit_locked(uint64_t now){
    P1277_ADMISSION(true,false);
    if(!lck_mtx_try_lock(&p1277_auto_lock))return EBUSY;
    unsigned state=__atomic_load_n(&p1533_phase,__ATOMIC_ACQUIRE);
    if(__atomic_load_n(&p1550_floor_cancelled,__ATOMIC_ACQUIRE) || p1537_used || state || p1533_used || p1536_used ||
       p1533_guard(1,now,true) || hakios_p152_state()!=0 || !hakios_p1546_ready() ||
       hakios_p1271463_thermal_stopped() || clusters[0].cur!=1053000u){
        lck_mtx_unlock(&p1277_auto_lock);return EPERM;
    }
    p1541_floor_begin_locked(183);
    __atomic_store_n(&p1550_floor_started,1,__ATOMIC_RELEASE);
    lck_mtx_unlock(&p1277_auto_lock);
    say("p1550-floor: admitted existing fresh 183 controller, max180s/8pulses/22s ACK\n");
    return 0;
}
static void p1550_floor_auto_tick(uint64_t now){
    static unsigned profile;
    if(!profile)profile=hakios_p1550_requested()?1u:2u;
    if(profile!=1 || __atomic_load_n(&p1550_floor_started,__ATOMIC_ACQUIRE) ||
       __atomic_load_n(&p1550_floor_cancelled,__ATOMIC_ACQUIRE))return;
    if(!p1550_floor_first_at)p1550_floor_first_at=now;
    if(now-p1550_floor_first_at>=p1274_ticks_ms(600000)){
        __atomic_store_n(&p1550_floor_mask,1024u,__ATOMIC_RELEASE);
        __atomic_store_n(&p1550_floor_cancelled,1,__ATOMIC_RELEASE);return;
    }
    if(p1550_floor_check_at && now-p1550_floor_check_at<p1274_ticks_ms(1000))return;
    p1550_floor_check_at=now;
    unsigned why=p1533_guard(1,now,true);
    if(!hakios_p1546_ready() || hakios_p152_state()!=0 || hakios_p1271463_thermal_stopped())why|=256u;
    if(clusters[0].cur!=1053000u)why|=512u;
    __atomic_store_n(&p1550_floor_mask,why,__ATOMIC_RELEASE);
    __atomic_fetch_add(&p1550_floor_checks,1,__ATOMIC_RELAXED);
    if(why){p1550_floor_quiet_at=0;return;}
    if(!p1550_floor_quiet_at)p1550_floor_quiet_at=now;
    if(now-p1550_floor_quiet_at<p1274_ticks_ms(5000))return;
    if(p1550_floor_admit_locked(now))p1550_floor_quiet_at=0;
}
static int p1550_floor_stats(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(req->newptr)return EPERM;
    char out[192];
    snprintf(out,sizeof(out),"version=1 enabled=%u started=%u cancelled=%u checks=%u guard=%u scope=existing_183_one_window",
        hakios_p1550_requested(),__atomic_load_n(&p1550_floor_started,__ATOMIC_ACQUIRE),
        __atomic_load_n(&p1550_floor_cancelled,__ATOMIC_ACQUIRE),__atomic_load_n(&p1550_floor_checks,__ATOMIC_RELAXED),
        __atomic_load_n(&p1550_floor_mask,__ATOMIC_ACQUIRE));
    return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1550_floor_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1550_floor_stats,"A","Automatic bounded awake floor admission");
static int p1541_floor_auto_ctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    int v=0,e=sysctl_io_number(req,v,sizeof(v),&v,NULL);
    if(e || !req->newptr)return e;
    if(v!=0 && v!=180 && v!=181 && v!=182 && v!=183)return EINVAL;
    P1277_ADMISSION(true,false);
    if(!lck_mtx_try_lock(&p1277_auto_lock))return EBUSY;
    unsigned s=__atomic_load_n(&p1533_phase,__ATOMIC_ACQUIRE);
    if(!v){
        __atomic_store_n(&p1550_floor_cancelled,1,__ATOMIC_RELEASE);
        if(__atomic_load_n(&p1541_auto,__ATOMIC_ACQUIRE)){
            __atomic_store_n(&p1541_auto_stop,1,__ATOMIC_RELEASE);
            if(s==1 || s==2)__atomic_store_n(&p1533_cancel,1,__ATOMIC_RELEASE);
        }
        lck_mtx_unlock(&p1277_auto_lock);
        (void)thread_wakeup_prim((event_t)&boost_event,FALSE,THREAD_AWAKENED);
        return s==6?EIO:0;
    }
    if(p1537_used || s || p1533_used || p1536_used || p1533_guard(1,mach_absolute_time(),true)){
        lck_mtx_unlock(&p1277_auto_lock);return EPERM;
    }
    p1541_floor_begin_locked(v);
    lck_mtx_unlock(&p1277_auto_lock);return 0;
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1541_floor_auto,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1541_floor_auto_ctl,"I","Explicit 180s autonomous progressive 949 pulses; zero requests stop");
static void p1541_auto_tick(uint64_t now){
    if(!__atomic_load_n(&p1541_auto,__ATOMIC_ACQUIRE))return;
    if(!lck_mtx_try_lock(&p1277_auto_lock))return;
    unsigned s=__atomic_load_n(&p1533_phase,__ATOMIC_ACQUIRE);
    bool stop=__atomic_load_n(&p1541_auto_stop,__ATOMIC_ACQUIRE) || now>=p1537_until ||
        hakios_display_requested_on()!=1 || hakios_p1271463_thermal_stopped();
    if(s>=1 && s<=3){
        if(stop && s!=3)__atomic_store_n(&p1533_cancel,1,__ATOMIC_RELEASE);
        lck_mtx_unlock(&p1277_auto_lock);return;
    }
    /* A clean restore may precede completion of the crossing I/O. Do not
     * discard the ticket or its witness until the reservation completes.
     * Expiry/explicit stop and hard faults still win. */
    if(s==5 && !stop && (p1533_reason==128u || p1533_reason==144u || p1533_reason==160u) &&
       !__atomic_load_n(&p1533_cancel,__ATOMIC_ACQUIRE) && !__atomic_load_n(&p1533_dvfs_error,__ATOMIC_ACQUIRE) &&
       !__atomic_load_n(&p1534_io_errors,__ATOMIC_ACQUIRE) &&
       __atomic_load_n(&p1533_io_abort,__ATOMIC_ACQUIRE) &&
       __atomic_load_n(&p1534_io_ready,__ATOMIC_ACQUIRE)!=2){
        p1542_auto_note(16,now);lck_mtx_unlock(&p1277_auto_lock);return;
    }
    if(p1533_seq!=p1541_auto_seen){
        p1541_auto_seen=p1533_seq;
        if(s==4)p1541_auto_quiet++;
        if(p1545_floor_profile){
            unsigned noentry=p1545_no_entry(1,s);
            p1545_noentries+=noentry;
            say("p1545-admission: seq=%u state=%u reason=%u no_entry=%u witnesses=%u pre_checks=%u pre_mask=%u witness_rejects=%u checks=%u mask=%u last_mask=%u expired=%u max_gap_ticks=%llu max_flush_age_ticks=%llu io_age_ticks=%llu scope=queued_admission\n",
                p1533_seq,s,p1533_reason,noentry,p1545_witnesses,p1545_pre_checks,p1545_pre_mask,p1545_witness_rejects,p1545_checks,p1545_admit_mask,p1545_admit_last,p1545_expired,
                (unsigned long long)p1545_max_gap,(unsigned long long)p1545_max_flush_age,(unsigned long long)p1545_last_io_age);
        }
        if(s==5 && __atomic_load_n(&p1534_io_ready,__ATOMIC_ACQUIRE)==2 &&
           __atomic_load_n(&p1533_io_abort,__ATOMIC_ACQUIRE)){
            p1541_abort_count++;
            p1541_abort.seq=p1533_seq;p1541_abort.reason=p1533_reason;
            p1541_abort.pid=p1534_io_pid;p1541_abort.part=p1534_io_part;p1541_abort.op=p1534_io_op;
            p1541_abort.task=p1534_io_task;p1541_abort.tid=p1534_io_tid;p1541_abort.bytes=p1534_io_bytes;
            p1541_abort.at=p1534_io_at;p1541_abort.end=p1534_io_end;
            p1541_abort.enter=p1540_restore_enter;p1541_abort.ack=p1540_restore_ack;p1541_abort.physical=p1534_restore_at;
            say("p1542-floor-abort: seq=%u reason=%u pid=%u task=%llu tid=%llu part=%u op=%u bytes=%llu at=%llu end=%llu enter=%llu ack=%llu physical=%llu flush=%llu begin=%llu delay_ms=%u\n",p1533_seq,p1533_reason,p1534_io_pid,(unsigned long long)p1534_io_task,(unsigned long long)p1534_io_tid,p1534_io_part,p1534_io_op,(unsigned long long)p1534_io_bytes,(unsigned long long)p1534_io_at,(unsigned long long)p1534_io_end,(unsigned long long)p1540_restore_enter,(unsigned long long)p1540_restore_ack,(unsigned long long)p1534_restore_at,(unsigned long long)p1534_flush_at,(unsigned long long)p1533_begin,p1542_floor_delay_ms);
        }
        /* Keep a full quiet recovery interval before another normal flush.
         * P1572 five 4KiB part24 writes crossed repeated floor pulses.
         * Shift a clean retry by two seconds, never delay the write. */
        unsigned quiet73=8000;
        if(p1568_on && s==5 && p1533_reason==144u && __atomic_load_n(&p1534_io_ready,__ATOMIC_ACQUIRE)==2 &&
           __atomic_load_n(&p1533_io_abort,__ATOMIC_ACQUIRE) && p1534_io_part==24u && p1534_io_op==1u && p1534_io_bytes==4096u &&
           !p1534_io_error && !__atomic_load_n(&p1533_dvfs_error,__ATOMIC_ACQUIRE) && p1534_restore_at && p1533_restore_khz>=1053000u){
            quiet73=10000;
            say("p1573-floor-phase: seq=%u quiet_ms=%u scope=post_io_retry_only\n",p1533_seq,quiet73);
        }
        p1541_auto_next=now+p1274_ticks_ms(quiet73);
    }
    /* Terminal classification is independent of transient live guards.
     * The original p1534_retry_ok remains mandatory at actual re-admission. */
    unsigned close=0;
    if(s==6)close=1;
    else if(stop)close=2;
    else if(p1534_attempts[1]>=p1537_attempt_limit(1))close=3;
    else if(__atomic_load_n(&p1537_ack_ticks,__ATOMIC_ACQUIRE)>=p1274_ticks_ms(p1543_floor_extended?28000:22000))close=4;
    else if(p1537_until<=now || p1537_until-now<p1274_ticks_ms(18000))close=5;
    else if(s==5 && !p1545_no_entry(1,s) && !p1554_retry_demand_restored(1,s) && ((p1533_reason!=128u && p1533_reason!=144u && p1533_reason!=160u) ||
        !p1533_stock_mhz || !p1533_restore_mhz || p1533_restore_khz<1053000u ||
        !p1273_rate_matches(p1533_restore_mhz,p1533_restore_khz) || !p1534_restore_at ||
        !__atomic_load_n(&p1533_io_abort,__ATOMIC_ACQUIRE) || __atomic_load_n(&p1533_cancel,__ATOMIC_ACQUIRE) ||
        __atomic_load_n(&p1533_dvfs_error,__ATOMIC_ACQUIRE) || __atomic_load_n(&p1533_transition,__ATOMIC_ACQUIRE) ||
        __atomic_load_n(&p1534_io_errors,__ATOMIC_ACQUIRE) || p1534_io_error))close=6;
    if(close){
        p1542_auto_close=close;p1542_floor_delay_ms=0;
        __atomic_store_n(&p1537_active,0,__ATOMIC_RELEASE);
        __atomic_store_n(&p1541_auto,0,__ATOMIC_RELEASE);
        lck_mtx_unlock(&p1277_auto_lock);return;
    }
    unsigned live=p1533_guard(1,now,true);
    /* c64 avoids queuing a new pulse immediately after native I/O.
     * This is only additional admission, never a hold on the I/O path.
     * The existing actual ACTIVE 300ms and fresh flush guards remain. */
    if(hakios_p1564_requested()){
        uint64_t last=__atomic_load_n(&p1533_ufs_last,__ATOMIC_ACQUIRE);
        if(last && (now<last || now-last<p1274_ticks_ms(300)))live|=8192u;
    }
    if(s==5 && !p1534_retry_ok(1,s) && !p1545_retry_noentry(1,s) && !p1554_retry_demand(1,s))live|=256u;
    /* Distinguish a restored demand abort from a transient busy storage
     * reservation/rate. Wait inside the ORIGINAL deadline and budget.
     * Actual admission still requires the original live predicate. */
    if(s==5 && p1554_retry_demand_restored(1,s) && !p1554_retry_demand(1,s) && now>=p1541_auto_next && (!p1542_auto_last_wait || now-p1542_auto_last_wait>=p1274_ticks_ms(1000)))
        say("p1572-floor-wait: seq=%u cur=%u refs=%u storage_safe=%u live=%x scope=wait_not_admit\n",p1533_seq,clusters[0].cur,__atomic_load_n(&p1533_ufs_refs,__ATOMIC_ACQUIRE),(unsigned)hakios_p124_ufs_safe(),live);
    bool due=now>=p1541_auto_next && !live;
    if(now>=p1541_auto_next && !due)p1542_auto_note(live,now);
    if(due)p1541_auto_next=now+p1274_ticks_ms(8000);
    lck_mtx_unlock(&p1277_auto_lock);
    if(due)(void)p1533_request(1,true);
}
static int p1541_floor_auto_stats(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(req->newptr)return EPERM;
    if(!lck_mtx_try_lock(&p1277_auto_lock))return EBUSY;
    char out[384];snprintf(out,sizeof(out),"version=1 active=%u stop=%u quiet=%u attempts=%u seq=%u close_reason=%u wait_samples=%u wait_mask=%u extended=%u quiet_profile=%u fresh_profile=%u no_entries=%u noentry_mhz=%u scope=auto_bounded_949",
        __atomic_load_n(&p1541_auto,__ATOMIC_ACQUIRE),__atomic_load_n(&p1541_auto_stop,__ATOMIC_ACQUIRE),
        p1541_auto_quiet,p1534_attempts[1],p1533_seq,p1542_auto_close,p1542_auto_waits,p1542_auto_wait_mask,p1543_floor_extended,p1544_floor_quiet,p1545_floor_profile,p1545_noentries,p1545_noentry_mhz);
    lck_mtx_unlock(&p1277_auto_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1541_floor_auto_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1541_floor_auto_stats,"A","Autonomous bounded floor qualification");
static int p1541_floor_abort(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(req->newptr)return EPERM;
    if(!lck_mtx_try_lock(&p1277_auto_lock))return EBUSY;
    char out[384];snprintf(out,sizeof(out),"version=1 count=%u seq=%u reason=%u pid=%u part=%u op=%u task=%llu tid=%llu bytes=%llu at=%llu end=%llu enter=%llu ack=%llu physical=%llu scope=native_abort_not_app_origin",
        p1541_abort_count,p1541_abort.seq,p1541_abort.reason,p1541_abort.pid,p1541_abort.part,p1541_abort.op,
        (unsigned long long)p1541_abort.task,(unsigned long long)p1541_abort.tid,(unsigned long long)p1541_abort.bytes,
        (unsigned long long)p1541_abort.at,(unsigned long long)p1541_abort.end,(unsigned long long)p1541_abort.enter,
        (unsigned long long)p1541_abort.ack,(unsigned long long)p1541_abort.physical);
    lck_mtx_unlock(&p1277_auto_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1541_floor_abort,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1541_floor_abort,"A","Retained native abort identity and rollback ticks, not application origin");
#endif
