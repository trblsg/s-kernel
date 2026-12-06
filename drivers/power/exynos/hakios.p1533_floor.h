/* Awake lower-only pilot. Governor owns rate writes and measured witnesses.
 * Native I/O is NEVER delayed/failed; a crossing disqualifies the pilot.
 * State 1 queued, 2 active, 3 restore, 4 qualified pulse, 5 clean abort,
 * 6 unresolved restore (interlock remains until reboot).
 */
#ifndef HAKIOS_P1533_FLOOR_H
#define HAKIOS_P1533_FLOOR_H
static uint32_t p1533_mode,p1533_seq,p1533_reason,p1533_pass949,p1533_used;
static uint32_t p1533_samples,p1533_stock_mhz,p1533_low_mhz,p1533_restore_mhz,p1533_restore_khz;
static uint64_t p1533_queue_until,p1533_begin,p1533_until,p1533_restore_until,p1533_sample_at,p1533_low_ticks;
static int p1533_initial[3];
static unsigned p1533_guard(unsigned mode,uint64_t now,bool start){
    unsigned why=0;
    int b=hakios_exynos_tmu_zone_mc(0),l=hakios_exynos_tmu_zone_mc(1),g=hakios_exynos_tmu_zone_mc(2),bat=hakios_battery_temperature();
    if(!p1530_work_awake() || !p124_enabled || !gov_running || gov_policy!=2 ||
       ocp_on || clusters[0].online!=4 || clusters[1].online!=4 || hakios_cpu_exit_mask ||
       big_cores!=SCION_BIG_CORES || !__atomic_load_n(&p152_start_done,__ATOMIC_ACQUIRE) ||
       __atomic_load_n(&p124_cpu_until,__ATOMIC_ACQUIRE) || __atomic_load_n(&p12_cpu_mode,__ATOMIC_ACQUIRE) ||
       __atomic_load_n(&hakios_p1274_deadline,__ATOMIC_ACQUIRE) || hakios_p127_mode() ||
       p1530_work_state==1 || p1530_work_state==2)why|=1;
    if(b<0 || l<0 || g<0 || bat<=0 || hakios_exynos_tmu_age_ms()>2000 ||
       p143_thermal_mask(b,l,g,bat) || hakios_p152_state()>=3 ||
       (!start && !s9_p1241_rise_ok(b,l,g,p1533_initial[0],p1533_initial[1],p1533_initial[2])))why|=2;
    if(!hakios_p123_input_quiet(now) || frames_moving(now) || touch_held(now))why|=4;
    if(clusters[0].floor!=1053000u || !p124_rate_present(&clusters[0],s9_p124_floor_request(mode)) ||
       s9_p124_floor_request(mode)<clusters[0].dt_min || ceiling_now(&clusters[0])<1053000u ||
       !hakios_p124_ufs_safe() || p13_ufs_block_floor())why|=8;
    if(__atomic_load_n(&p1533_ufs_refs,__ATOMIC_ACQUIRE) || hakios_p124_ufs_busy())why|=16;
    if(clusters[0].sum_now>=80u || clusters[1].sum_now>=160u)why|=32;
    if(!start && __atomic_load_n(&p1533_cancel,__ATOMIC_ACQUIRE))why|=64;
    if(!start && __atomic_load_n(&p1533_io_abort,__ATOMIC_ACQUIRE))why|=128;
    return why;
}
static uint32_t p1533_floor(uint64_t now){
    if(__atomic_load_n(&p1533_phase,__ATOMIC_ACQUIRE)!=2 || now>=p1533_until ||
       p1533_guard(p1533_mode,now,false))return 0;
    return s9_p124_floor_request(p1533_mode);
}
static void p1533_restore(uint64_t now,unsigned reason){
    p1533_reason=reason;p1533_restore_until=now+p1274_ticks_ms(3000);
    __atomic_store_n(&p1533_phase,3,__ATOMIC_RELEASE);
}
static void p1533_tick(uint64_t now){
    unsigned state=__atomic_load_n(&p1533_phase,__ATOMIC_ACQUIRE);
    if(state==1){
        unsigned why=p1533_guard(p1533_mode,now,true);
        if(__atomic_load_n(&p1533_cancel,__ATOMIC_ACQUIRE) || now>=p1533_queue_until){
            p1533_reason=__atomic_load_n(&p1533_cancel,__ATOMIC_ACQUIRE)?64u:(why|256u);
            if(__atomic_load_n(&p1533_dvfs_error,__ATOMIC_ACQUIRE)){p1533_reason|=2048;__atomic_store_n(&p1533_phase,6,__ATOMIC_RELEASE);return;}
            /* Never entered ACTIVE: no changed floor to restore. */
            __atomic_store_n(&p1533_phase,5,__ATOMIC_RELEASE);return;
        }
        uint64_t last=__atomic_load_n(&p1533_ufs_last,__ATOMIC_ACQUIRE);
        if(why || (last && (now<last || now-last<p1274_ticks_ms(100))) || clusters[0].cur!=1053000u)return;
        uint32_t m=measure_mhz(&clusters[0]);
        if(!p1273_rate_matches(m,1053000u) || p1533_guard(p1533_mode,mach_absolute_time(),true))return;
        p1533_stock_mhz=m;
        p1533_initial[0]=hakios_exynos_tmu_zone_mc(0);p1533_initial[1]=hakios_exynos_tmu_zone_mc(1);p1533_initial[2]=hakios_exynos_tmu_zone_mc(2);
        p1533_begin=mach_absolute_time();p1533_until=p1533_begin+p1274_ticks_ms(2500);
        p1533_sample_at=p1533_begin;p1533_low_ticks=0;
        __atomic_store_n(&p1533_phase,2,__ATOMIC_RELEASE);
        say("p1533-floor: begin seq=%u mode=%u stock_mhz=%u\n",p1533_seq,p1533_mode,m);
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
            p1533_restore_mhz=m;p1533_restore_khz=cur;
            if(__atomic_load_n(&p1533_dvfs_error,__ATOMIC_ACQUIRE)){p1533_reason|=2048;__atomic_store_n(&p1533_phase,6,__ATOMIC_RELEASE);return;}
            bool pass=!p1533_reason && p1533_samples>=3 && p1533_low_ticks>=p1274_ticks_ms(1200) &&
                !__atomic_load_n(&p1533_io_abort,__ATOMIC_ACQUIRE) && !__atomic_load_n(&p1533_overlap,__ATOMIC_ACQUIRE) &&
                hakios_p124_ufs_safe();
            if(pass && p1533_mode==1)p1533_pass949=1;
            if(!pass && !p1533_reason)p1533_reason=512;
            say("p1533-floor: terminal seq=%u mode=%u pass=%u reason=%u samples=%u restore_mhz=%u\n",p1533_seq,p1533_mode,(unsigned)pass,p1533_reason,p1533_samples,m);
            __atomic_store_n(&p1533_phase,pass?4u:5u,__ATOMIC_RELEASE);
            return;
        }
    }
    if(now>=p1533_restore_until){p1533_reason|=1024;__atomic_store_n(&p1533_phase,6,__ATOMIC_RELEASE);}
}
static int p1533_floor_ctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    int v=0,e=sysctl_io_number(req,v,sizeof(v),&v,NULL);
    if(e || !req->newptr)return e;
    if(v<0 || v>2)return EINVAL;
    P1277_ADMISSION(true,false);
    if(!lck_mtx_try_lock(&p1277_auto_lock))return EBUSY;
    unsigned state=__atomic_load_n(&p1533_phase,__ATOMIC_ACQUIRE);
    if(!v){
        if(state==1 || state==2)__atomic_store_n(&p1533_cancel,1,__ATOMIC_RELEASE);
        lck_mtx_unlock(&p1277_auto_lock);return state==6?EIO:0;
    }
    if(p1533_busy() || (p1533_used&(1u<<v)) || (v==2 && !p1533_pass949)){
        lck_mtx_unlock(&p1277_auto_lock);return EPERM;
    }
    if(!p1530_work_awake() || p1530_work_state==1 || p1530_work_state==2 || !p1277_auto_table()){
        lck_mtx_unlock(&p1277_auto_lock);return EBUSY;
    }
    p1533_mode=(unsigned)v;p1533_seq++;p1533_used|=1u<<v;
    p1533_reason=p1533_samples=p1533_stock_mhz=p1533_low_mhz=p1533_restore_mhz=p1533_restore_khz=0;
    p1533_begin=p1533_until=p1533_low_ticks=0;
    __atomic_store_n(&p1533_cancel,0,__ATOMIC_RELEASE);
    __atomic_store_n(&p1533_dvfs_error,0,__ATOMIC_RELEASE);
    __atomic_store_n(&p1533_io_abort,0,__ATOMIC_RELEASE);
    __atomic_store_n(&p1533_overlap,0,__ATOMIC_RELEASE);
    p1533_queue_until=mach_absolute_time()+p1274_ticks_ms(8000);
    __atomic_store_n(&p1533_phase,1,__ATOMIC_RELEASE);
    lck_mtx_unlock(&p1277_auto_lock);
    (void)thread_wakeup_prim((event_t)&boost_event,FALSE,THREAD_AWAKENED);
    return 0;
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1533_floor_ctl,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1533_floor_ctl,"I","One bounded awake floor pulse per exact row; 832 requires qualified 949");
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
#endif
