// Compile the actual Rev14.6.7 no-BTA scanout resync against deterministic
// DPU gate/trigger state. This is host logic coverage, not panel proof.
const fs=require('fs'),path=require('path'),assert=require('assert');
const src=fs.readFileSync(path.join(__dirname,'../../drivers/display/dpu/hakios.exynos_dpu.c'),'utf8');
assert(process.argv.length===3);
const a=src.indexOf('static bool p1467_awake_hold_quiet(void){');
const b=src.indexOf('static int p1466_resync_stats',a);
assert(a>=0&&b>a);
const fn=src.slice(a,b).replaceAll('#if __has_include(<kern/hakios_p125.h>)','#if 1');
const pre=String.raw`
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#define NSEC_PER_USEC 1
#define NSEC_PER_MSEC 1000
#define HW_TRIG_EN 1u
#define HW_TRIG_MASKED 16u
#define SW_TRIG_EN 256u
struct p145_sample {uint32_t valid,shadow,trig,frame,gc,path0,path1,busy_i,busy_d,owner;};
static uint32_t p1466_resync_seq,p1466_resync_result,p1466_resync_reason;
static uint32_t p1466_resync_before_frame,p1466_resync_after_frame;
static uint32_t p1466_resync_before_shadow,p1466_resync_after_shadow;
static uint32_t p1466_resync_before_trig,p1466_resync_masked_trig,p1466_resync_after_trig;
static uint32_t p1466_resync_before_busy_i,p1466_resync_before_busy_d;
static uint32_t p1466_resync_after_busy_i,p1466_resync_after_busy_d;
static uint32_t p1466_resync_quiet_us,p1466_resync_cleanup;
static uint32_t p1467_quiet_hold_reason,p1467_quiet_pre_polls,p1467_quiet_frame;
static uint64_t p1466_resync_elapsed_us;
static int psr_lock,p1278_transition_lock;
static uint32_t p1278_saved_trigger=0x1001,p1462_phase;
static bool p1278_hold,p145_quiet_wait;
static uint64_t now;
static struct p145_sample sample;
static bool prepare_ok=true,abort_ok=true,display_on=true,valid_ok=true,psr_ok=true,transfer_idle=true;
static unsigned clear_shadow_after_ms;
static void say(const char *f,...){(void)f;}
static bool lck_mtx_try_lock(int *m){if(*m)return false;*m=1;return true;}
static void lck_mtx_unlock(int *m){assert(*m);*m=0;}
static void lck_spin_lock(int *m){assert(!*m);*m=1;}
static void lck_spin_unlock(int *m){assert(*m);*m=0;}
static uint64_t mach_absolute_time(void){return now;}
static void absolutetime_to_nanoseconds(uint64_t v,uint64_t *n){*n=v*1000;}
static void clock_interval_to_deadline(unsigned t,unsigned unit,uint64_t *d){*d=now+(uint64_t)t*unit;}
static void IOSleep(unsigned ms){
 assert(!psr_lock);
 now+=(uint64_t)ms*1000;
 if(clear_shadow_after_ms && now>=(uint64_t)clear_shadow_after_ms*1000){
  if(sample.shadow){sample.shadow=0;sample.frame++;}
 }
}
static int hakios_display_requested_on(void){return display_on?1:0;}
static struct p145_sample p145_sample_locked(void){assert(psr_lock);return sample;}
static bool p145_valid_locked(void){return valid_ok;}
static bool psr_release_locked(void){assert(psr_lock);return psr_ok;}
static bool p1278_dpu_transfer_idle(void){return transfer_idle;}
static void wr(uintptr_t b,uint32_t o,uint32_t v){(void)b;(void)o;sample.trig=v;}
static uint32_t rd(uintptr_t b,uint32_t o){(void)b;(void)o;return sample.trig;}
static uintptr_t decon;
#define TRIG_CONTROL 0
#define __builtin_arm_dsb(x) ((void)(x))
static bool hakios_p1271462_prepare_awake(void){
 if(!prepare_ok)return false;
 p1462_phase=1;
 return true;
}
static bool hakios_p1271465_awake_abort(void){
 bool owned=p1278_hold;
 p1278_hold=false;
 p1462_phase=0;
 p145_quiet_wait=false;
 sample.trig=p1278_saved_trigger;
 if(owned || p1278_transition_lock)lck_mtx_unlock(&p1278_transition_lock);
 return abort_ok;
}
`;
const post=String.raw`
static void reset(void){
 p1466_resync_seq=p1466_resync_result=p1466_resync_reason=0;
 p1466_resync_before_frame=p1466_resync_after_frame=p1466_resync_before_shadow=p1466_resync_after_shadow=0;
 p1466_resync_before_trig=p1466_resync_masked_trig=p1466_resync_after_trig=0;
 p1466_resync_before_busy_i=p1466_resync_before_busy_d=p1466_resync_after_busy_i=p1466_resync_after_busy_d=0;
 p1466_resync_quiet_us=p1466_resync_cleanup=0;p1466_resync_elapsed_us=0;
 p1467_quiet_hold_reason=p1467_quiet_pre_polls=p1467_quiet_frame=0;
 psr_lock=p1278_transition_lock=0;p1462_phase=0;p1278_hold=p145_quiet_wait=false;now=0;
 prepare_ok=abort_ok=display_on=valid_ok=psr_ok=transfer_idle=true;clear_shadow_after_ms=0;
 sample=(struct p145_sample){.valid=1,.trig=p1278_saved_trigger,.frame=77};
}
int main(void){
 reset();
 assert(hakios_p1271466_scanout_resync(3000));
 assert(p1466_resync_result==1&&p1466_resync_reason==0&&p1467_quiet_hold_reason==0&&p1466_resync_cleanup==1);
 assert(p1462_phase==0&&!p1278_hold&&!p1278_transition_lock&&sample.trig==p1278_saved_trigger);
 assert(p1466_resync_before_frame==77&&p1466_resync_after_frame==77&&p1466_resync_before_shadow==0);
 assert(p1466_resync_masked_trig==(p1278_saved_trigger|HW_TRIG_MASKED));

 reset();
 sample.shadow=0x8000003f;clear_shadow_after_ms=2;
 assert(hakios_p1271466_scanout_resync(3000));
 assert(p1466_resync_result==1&&p1467_quiet_pre_polls>=2&&p1467_quiet_frame==78);
 assert(p1466_resync_before_shadow==0&&p1466_resync_before_frame==78);

 reset();
 sample.shadow=0x8000003f;
 assert(!hakios_p1271466_scanout_resync(3000));
 assert(p1466_resync_reason==2&&p1467_quiet_hold_reason==5&&p1466_resync_cleanup==1);
 assert(p1462_phase==0&&!p1278_hold&&!p1278_transition_lock&&sample.trig==p1278_saved_trigger);

 reset();
 sample.shadow=0x8000003f;display_on=false;
 assert(!hakios_p1271466_scanout_resync(3000));
 assert(p1466_resync_reason==2&&p1467_quiet_hold_reason==1&&p1462_phase==0&&!p1278_hold&&!p1278_transition_lock);
 puts("Rev14.6.7 resync: pending shadow drains unmasked before trigger mask; stable 3ms pause/re-arm and safe abort PASS");
 return 0;
}
`;
fs.writeFileSync(process.argv[2],pre+fn+post);
