// Extract the actual handlers, and model the pinned XNU syscall restart loop.
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const s=fs.readFileSync(path.resolve(__dirname,'../../drivers/power/exynos/hakios.exynos_cpufreq.c'),'utf8').replace(/\r\n/g,'\n');
function extract(name){
    const a=s.indexOf('static int '+name+'(');
    const b=s.indexOf('\nSYSCTL_PROC(',a);
    assert(a>=0 && b>a,name);return s.slice(a,b);
}
const pre=String.raw`
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <errno.h>
#include <string.h>
#define __unused __attribute__((unused))
#define P127_MASK 1023u
#define P127545_COMPOSITE 69u
#define P77_ACTIVE 4u
struct sysctl_oid{int ignored;};
struct sysctl_req{void *newptr;int value,error,out;};
typedef void *proc_t;
static unsigned p1529_var_opt,p1529_var_budget,p1529_var_hints,p1529_var_stops,p1530_var_attempt_budget,p1530_var_entries,p1530_var_lock_busy,p1530_var_refused,p1530_var_rate,p1530_var_exhausted;
static uint64_t p1530_var_last_hint,p1529_var_token,p1529_var_seq,p1529_var_at,p1277_auto_lease,hakios_p1527_stop_seq,hakios_p127543_stop_at;
static unsigned p148_auto_owned,p1525_cooldown,p1277_auto_fault,p1277_auto_stage,p1277_auto_state,p1277_auto_was_active,p1277_l2_state,p1277_l2_request;
static int p1277_auto_lock,screen,guard,stop_ok=1,lock_ok=1,caller_ok=1;
static uint64_t now;
static uint64_t mach_absolute_time(void){return now;}
static uint64_t p1274_ticks_ms(unsigned v){return v;}
static bool lck_mtx_try_lock(int *p){(void)p;return lock_ok;}
static void lck_mtx_unlock(int *p){(void)p;}
static int hakios_display_requested_on(void){return screen;}
static bool hakios_p148_guarded_off(void){return true;}
static bool hakios_p1271463_thermal_stopped(void){return false;}
static bool p1277_l2_restored(void){return true;}
static bool p13_ufs_block_floor(void){return false;}
static bool hakios_p124_ufs_busy(void){return false;}
static bool hakios_p12713_ufs_untracked(void){return false;}
static unsigned p1277_auto_guard_reason(uint64_t l){(void)l;return (unsigned)guard;}
static bool hakios_p12710_stop_owned(uint64_t l,int r,int sub){assert(l==p1277_auto_lease && r==13 && sub==0);return stop_ok;}
static int sysctl_io_number(struct sysctl_req *r,int v,size_t n,int *o,void *x){(void)v;(void)n;(void)x;*o=r->value;return r->error;}
static int sysctl_out(struct sysctl_req *r,const void *v,size_t n){assert(n==sizeof(int));memcpy(&r->out,v,n);return 0;}
#define SYSCTL_OUT(r,v,n) sysctl_out(r,v,n)
#define say(...) do{}while(0)
static int proc_selfpid(void){return 30;}
static proc_t proc_find(int p){return p==30?(proc_t)(uintptr_t)1:NULL;}
static const char *proc_best_name(proc_t p){(void)p;return caller_ok?"var_sync":"other";}
static void proc_rele(proc_t p){(void)p;}
`;
const post=String.raw`
static int once(int value,int err){
    struct sysctl_req req={.newptr=&value,.value=value,.error=err};
    unsigned entries=0;int rc;
    /* Same retry condition as pinned kern_newsysctl.c: must terminate in one invocation. */
    do{assert(++entries==1);rc=p1529_var_flush_hint(NULL,NULL,0,&req);}while(rc==EAGAIN);
    return rc;
}
static int ready(void){struct sysctl_req req={0};assert(!p1530_var_ready(NULL,NULL,0,&req));return req.out;}
int main(void){
    now=10000;p1277_auto_lease=(1000000u&~P127_MASK)|P127545_COMPOSITE;
    p1277_auto_stage=5;p1277_auto_state=P77_ACTIVE;p1277_auto_was_active=1;
    assert(!ready() && once(1,0)==ECANCELED);
    p1529_var_opt=p148_auto_owned=1;p1529_var_budget=2;p1530_var_attempt_budget=24;
    assert(ready());
    caller_ok=0;assert(once(1,0)==EPERM);caller_ok=1;
    assert(once(1,EAGAIN)==EBUSY);
    lock_ok=0;assert(once(1,0)==EBUSY);lock_ok=1;
    guard=8;assert(once(1,0)==EBUSY);assert(p1529_var_budget==2 && p1530_var_attempt_budget==23);
    assert(!ready() && once(1,0)==EBUSY && p1530_var_rate==1);
    guard=0;now+=4000;assert(ready() && !once(1,0));assert(p1529_var_stops==1 && p1529_var_budget==1);
    p1529_var_token=0;now+=4000;assert(!once(1,0));assert(p1529_var_budget==0 && !ready());
    now+=5000;assert(once(1,0)==ECANCELED && !ready());
    assert(p1529_var_hints==3 && p1530_var_refused==1 && p1530_var_lock_busy==1);
    assert(p1530_var_entries==p1529_var_hints+p1530_var_lock_busy+p1530_var_rate+p1530_var_exhausted);
    p1529_var_budget=2;p1530_var_attempt_budget=1;p1529_var_token=0;guard=8;now+=5000;
    assert(once(1,0)==EBUSY && p1530_var_attempt_budget==0 && !ready());
    now+=5000;assert(once(1,0)==ECANCELED);
    puts("PASS native P1530 actual handlers: terminal refusal under XNU retry loop, rate/attempt/stop budgets and entry accounting");
    return 0;
}
`;
fs.writeFileSync(process.argv[2],pre+extract('p1530_var_ready')+'\n'+extract('p1529_var_flush_hint')+'\n'+post);
