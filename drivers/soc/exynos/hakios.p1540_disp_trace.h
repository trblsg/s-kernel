/* P1540 observational DISP hold trace. Single writer owns the existing
 * admission mutex; every published member is atomic. Readers (including
 * USB heartbeat) never take ACPM/admission locks, read MMIO, or wait.
 * A trace is NOT a restoration grant or a replacement for completion ACK.
 */
enum {
    P1540_WAIT_ACPM=1, P1540_ENTRY=2, P1540_GATE_CLOSE=3, P1540_GATE_CLOSED=4,
    P1540_SET200=5, P1540_SET134=6, P1540_LOW_VERIFIED=7,
    P1540_DWELL_SLEEP=8, P1540_DWELL_RELOCK=9, P1540_DWELL_CHECK=10,
    P1540_RESTORE=11, P1540_TERMINAL=12, P1540_REOPEN=13,
    P1542_CMU_READ=14, P1542_CMU_DONE=15
};
static uint32_t p1540_trace_seq,p1540_trace_ticket,p1540_trace_cmd,p1540_trace_phase;
static uint32_t p1540_trace_samples,p1540_trace_elapsed,p1540_trace_seen,p1540_trace_restored;
static uint32_t p1540_trace_reason,p1540_trace_result;
static uint64_t p1540_trace_ticks,p1540_trace_deadline;
static uint64_t p1541_phase_ticks[16];
/* The command budget starts before acpm_lock, not after a stalled SET.
 * No competing thread may write DVFS to force a rollback. */
static bool p1540_trace_budget(unsigned reserve_us){
    return deadline_us(reserve_us)<=__atomic_load_n(&p1540_trace_deadline,__ATOMIC_SEQ_CST);
}

static void p1540_trace_publish(unsigned cmd,unsigned phase,unsigned samples,unsigned elapsed,
    unsigned seen,unsigned restored,unsigned reason,unsigned result){
    __atomic_add_fetch(&p1540_trace_seq,1u,__ATOMIC_SEQ_CST);
    if(cmd){
        for(unsigned i=0;i<16;i++)__atomic_store_n(&p1541_phase_ticks[i],0,__ATOMIC_SEQ_CST);
        __atomic_add_fetch(&p1540_trace_ticket,1u,__ATOMIC_SEQ_CST);
        __atomic_store_n(&p1540_trace_cmd,cmd,__ATOMIC_SEQ_CST);
        __atomic_store_n(&p1540_trace_deadline,deadline_us((cmd%100u+4u)*1000000u),__ATOMIC_SEQ_CST);
    }
    __atomic_store_n(&p1540_trace_phase,phase,__ATOMIC_SEQ_CST);
    __atomic_store_n(&p1540_trace_samples,samples,__ATOMIC_SEQ_CST);
    __atomic_store_n(&p1540_trace_elapsed,elapsed,__ATOMIC_SEQ_CST);
    __atomic_store_n(&p1540_trace_seen,seen,__ATOMIC_SEQ_CST);
    __atomic_store_n(&p1540_trace_restored,restored,__ATOMIC_SEQ_CST);
    __atomic_store_n(&p1540_trace_reason,reason,__ATOMIC_SEQ_CST);
    __atomic_store_n(&p1540_trace_result,result,__ATOMIC_SEQ_CST);
    uint64_t now=mach_absolute_time();
    if(phase<16)__atomic_store_n(&p1541_phase_ticks[phase],now,__ATOMIC_SEQ_CST);
    __atomic_store_n(&p1540_trace_ticks,now,__ATOMIC_SEQ_CST);
    __atomic_add_fetch(&p1540_trace_seq,1u,__ATOMIC_SEQ_CST);
}

bool hakios_p1540_disp_trace(char *out,size_t capacity);
bool hakios_p1540_disp_trace(char *out,size_t capacity){
    for(unsigned attempt=0;attempt<2;attempt++){
        unsigned seq=__atomic_load_n(&p1540_trace_seq,__ATOMIC_SEQ_CST);
        if(seq&1u)continue;
        unsigned ticket=__atomic_load_n(&p1540_trace_ticket,__ATOMIC_SEQ_CST);
        unsigned cmd=__atomic_load_n(&p1540_trace_cmd,__ATOMIC_SEQ_CST);
        unsigned phase=__atomic_load_n(&p1540_trace_phase,__ATOMIC_SEQ_CST);
        unsigned samples=__atomic_load_n(&p1540_trace_samples,__ATOMIC_SEQ_CST);
        unsigned elapsed=__atomic_load_n(&p1540_trace_elapsed,__ATOMIC_SEQ_CST);
        unsigned seen=__atomic_load_n(&p1540_trace_seen,__ATOMIC_SEQ_CST);
        unsigned restored=__atomic_load_n(&p1540_trace_restored,__ATOMIC_SEQ_CST);
        unsigned reason=__atomic_load_n(&p1540_trace_reason,__ATOMIC_SEQ_CST);
        unsigned result=__atomic_load_n(&p1540_trace_result,__ATOMIC_SEQ_CST);
        uint64_t ticks=__atomic_load_n(&p1540_trace_ticks,__ATOMIC_SEQ_CST);
        uint64_t deadline=__atomic_load_n(&p1540_trace_deadline,__ATOMIC_SEQ_CST);
        if(seq!=__atomic_load_n(&p1540_trace_seq,__ATOMIC_SEQ_CST))continue;
        unsigned expired=deadline && phase!=P1540_TERMINAL && mach_absolute_time()>=deadline;
        int n=snprintf(out,capacity,"version=1 ticket=%u cmd=%u phase=%u samples=%u elapsed_ms=%u seen=%u restored=%u reason=%u result=%u ticks=%llu deadline=%llu expired=%u scope=hold_phase_not_ack",
            ticket,cmd,phase,samples,elapsed,seen,restored,reason,result,(unsigned long long)ticks,(unsigned long long)deadline,expired);
        return n>=0 && (size_t)n<capacity;
    }
    return false;
}
