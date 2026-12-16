/* P1588: bounded interrupted-PC witness, not a periodic CPU profiler.
 * Existing IRQs only, no additional timer, stack walk, task lookup or log in IRQ.
 * Single IRQ writer per CPU; atomic sequence publication for governor reader. */
#define P1588_CPUS 8u
#define P1588_RING 256u
#define P1588_BINS 2048u
extern unsigned hakios_p1588_phase(void);
/* OSFMK task serial, not BSD proc uniqueid. Same source as IRQ rows. */
uint64_t hakios_p1589_task_identity(void);
uint64_t hakios_p1589_task_identity(void){
    task_t task=current_task();
    return task?task->task_uniqueid:0;
}
static uint64_t p1588_last[P1588_CPUS],p1588_head[P1588_CPUS];
struct p1588_irq_row { uint64_t seq,at,identity,tid,pc,lr; unsigned pid,mode,phase; };
static struct p1588_irq_row p1588_ring[P1588_CPUS][P1588_RING];
static uint64_t p1588_seen[P1588_CPUS],p1588_kept[P1588_CPUS],p1588_idle[P1588_CPUS];
void hakios_p1588_irq(unsigned cpu,unsigned mode,unsigned long long pc,unsigned long long lr);
void hakios_p1588_irq(unsigned cpu,unsigned mode,unsigned long long pc,unsigned long long lr){
    unsigned phase=hakios_p1588_phase();
    if(cpu>=P1588_CPUS)return;
    /* IRQ-only idle windows must not activate the BSD syscall tables. */
    if(!phase && __atomic_load_n(&hakios_p1596_idle_active,__ATOMIC_ACQUIRE))phase=7;
    if(!phase)return;
    uint64_t now=mach_absolute_time();
    if(phase==7&&now>=__atomic_load_n(&hakios_p1596_idle_end,__ATOMIC_ACQUIRE))return;
    __atomic_fetch_add(&p1588_seen[cpu],1,__ATOMIC_RELAXED);
    /* S9 26MHz monotonic clock. Existing IRQs may be sparse or biased. */
    if(now-p1588_last[cpu]<260000u)return;
    p1588_last[cpu]=now;
    thread_t th=current_thread();
    if(!th || (th->state&TH_IDLE)){__atomic_fetch_add(&p1588_idle[cpu],1,__ATOMIC_RELAXED);return;}
    task_t task=get_threadtask(th);
    if(!task || !pc)return;
    uint64_t seq=__atomic_fetch_add(&p1588_head[cpu],1,__ATOMIC_RELAXED)+1;
    struct p1588_irq_row *r=&p1588_ring[cpu][(seq-1)%P1588_RING];
    __atomic_store_n(&r->seq,seq*2-1,__ATOMIC_SEQ_CST);
    __atomic_store_n(&r->at,now,__ATOMIC_SEQ_CST);
    __atomic_store_n(&r->identity,task->task_uniqueid,__ATOMIC_SEQ_CST);
    __atomic_store_n(&r->tid,th->thread_id,__ATOMIC_SEQ_CST);
    __atomic_store_n(&r->pid,task==kernel_task?0u:(unsigned)task_pid(task),__ATOMIC_SEQ_CST);
    __atomic_store_n(&r->mode,mode?1u:0u,__ATOMIC_SEQ_CST);
    __atomic_store_n(&r->phase,phase,__ATOMIC_SEQ_CST);
    __atomic_store_n(&r->pc,mode?hakios_p125_code((uintptr_t)pc):pc,__ATOMIC_SEQ_CST);
    __atomic_store_n(&r->lr,mode?hakios_p125_code((uintptr_t)lr):lr,__ATOMIC_SEQ_CST);
    __atomic_store_n(&r->seq,seq*2,__ATOMIC_SEQ_CST);
    __atomic_fetch_add(&p1588_kept[cpu],1,__ATOMIC_RELAXED);
}
/* Only governor worker calls dump. No IRQ-side aggregation or sorting. */
struct p1588_bin {uint64_t identity,pc,lr,tid; unsigned pid,mode,n,mask;};
static struct p1588_bin p1588_bins[P1588_BINS];
void hakios_p1588_dump_pc(unsigned phase,uint64_t now,uint64_t span,int (*emit)(const char *,...));
void hakios_p1588_dump_pc(unsigned phase,uint64_t now,uint64_t span,int (*emit)(const char *,...)){
    memset(p1588_bins,0,sizeof(p1588_bins));
    unsigned samples=0,unstable=0,dropped=0;
    uint64_t seen=0,kept=0,idle=0;
    for(unsigned cpu=0;cpu<P1588_CPUS;cpu++){
        seen+=__atomic_load_n(&p1588_seen[cpu],__ATOMIC_RELAXED);
        kept+=__atomic_load_n(&p1588_kept[cpu],__ATOMIC_RELAXED);
        idle+=__atomic_load_n(&p1588_idle[cpu],__ATOMIC_RELAXED);
        uint64_t head=__atomic_load_n(&p1588_head[cpu],__ATOMIC_ACQUIRE);
        uint64_t first=head>P1588_RING?head-P1588_RING+1:1;
        for(uint64_t seq=first;seq<=head;seq++){
            struct p1588_irq_row *r=&p1588_ring[cpu][(seq-1)%P1588_RING];
            uint64_t a=__atomic_load_n(&r->seq,__ATOMIC_SEQ_CST);
            if(a!=seq*2){unstable++;continue;}
            uint64_t at=__atomic_load_n(&r->at,__ATOMIC_SEQ_CST),id=__atomic_load_n(&r->identity,__ATOMIC_SEQ_CST);
            uint64_t tid=__atomic_load_n(&r->tid,__ATOMIC_SEQ_CST),pc=__atomic_load_n(&r->pc,__ATOMIC_SEQ_CST),lr=__atomic_load_n(&r->lr,__ATOMIC_SEQ_CST);
            unsigned pid=__atomic_load_n(&r->pid,__ATOMIC_SEQ_CST),mode=__atomic_load_n(&r->mode,__ATOMIC_SEQ_CST),ph=__atomic_load_n(&r->phase,__ATOMIC_SEQ_CST);
            if(a!=__atomic_load_n(&r->seq,__ATOMIC_SEQ_CST)){unstable++;continue;}
            if(ph!=phase || at>now || now-at>span)continue;
            samples++;
            unsigned slot=(unsigned)((pc>>6)^id^(id>>32)^mode)&(P1588_BINS-1);
            unsigned i;
            for(i=0;i<8;i++,slot=(slot+1)&(P1588_BINS-1)){
                struct p1588_bin *b=&p1588_bins[slot];
                if(!b->n){*b=(struct p1588_bin){id,pc,lr,tid,pid,mode,1,1u<<cpu};break;}
                if(b->identity==id && b->pid==pid && b->mode==mode && (b->pc>>6)==(pc>>6)){b->n++;b->mask|=1u<<cpu;break;}
            }
            if(i==8)dropped++;
        }
    }
    emit("p1588-pc-summary: phase=%u at=%llu span=%llu samples=%u unstable=%u dropped=%u irq_seen=%llu kept=%llu idle=%llu scope=irq_biased_not_periodic\n",phase,(unsigned long long)now,(unsigned long long)span,samples,unstable,dropped,(unsigned long long)seen,(unsigned long long)kept,(unsigned long long)idle);
    /* One best site per task first, then global hot sites. Retain only 16 rows. */
    uint64_t selected[16]={0};unsigned selected_pid[16]={0},selected_n=0;
    for(unsigned rank=0;rank<16;rank++){
        unsigned best=P1588_BINS;
        for(unsigned i=0;i<P1588_BINS;i++){
            struct p1588_bin *b=&p1588_bins[i];if(!b->n)continue;
            bool used=false;
            if(rank<8)for(unsigned k=0;k<selected_n;k++)if(selected[k]==b->identity && selected_pid[k]==b->pid)used=true;
            if(!used && (best==P1588_BINS || b->n>p1588_bins[best].n))best=i;
        }
        if(best==P1588_BINS){if(rank<8)continue;break;}
        struct p1588_bin *b=&p1588_bins[best];
        selected[selected_n]=b->identity;selected_pid[selected_n++]=b->pid;
        emit("p1588-pc: phase=%u at=%llu pid=%u identity=%llu tid=%llu mode=%u pc=%llx lr=%llx n=%u cpus=%x scope=64byte_bin_representative_not_stack\n",phase,(unsigned long long)now,b->pid,(unsigned long long)b->identity,(unsigned long long)b->tid,b->mode,(unsigned long long)b->pc,(unsigned long long)b->lr,b->n,b->mask);
        b->n=0;
    }
}
