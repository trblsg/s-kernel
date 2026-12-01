// Compile the actual Rev14.6.6 no-BTA scanout resync against deterministic
// DPU gate/trigger state. This is host logic coverage, not panel proof.
const fs=require('fs'),path=require('path'),assert=require('assert');
const src=fs.readFileSync(path.join(__dirname,'../../drivers/display/dpu/hakios.exynos_dpu.c'),'utf8');
assert(process.argv.length===3);
const a=src.indexOf('bool hakios_p1271466_scanout_resync(unsigned quiet_us){');
const b=src.indexOf('static int p1466_resync_stats',a);
assert(a>=0&&b>a);
const fn=src.slice(a,b).replaceAll('#if __has_include(<kern/hakios_p125.h>)','#if 1');
const pre=String.raw`
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#define NSEC_PER_USEC 1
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
static uint64_t p1466_resync_elapsed_us;
static int psr_lock;
static uint32_t p1278_saved_trigger=0x1001,p1462_phase;
static bool p1278_hold;
static uint64_t now;
static struct p145_sample sample;
static bool prepare_ok=true,hold_ok=true,abort_ok=true,display_on=true;
static void (*sleep_hook)(void);
static void say(const char *f,...){
 (void)f;
}
static void lck_spin_lock(int *m){
 assert(!*m);
 *m=1;
}
static void lck_spin_unlock(int *m){
 assert(*m);
 *m=0;
}
static uint64_t mach_absolute_time(void){
 return now;
}
static void absolutetime_to_nanoseconds(uint64_t v,uint64_t *n){
 *n=v*1000;
}
static void clock_interval_to_deadline(unsigned t,unsigned unit,uint64_t *d){
 *d=now+(uint64_t)t*unit;
}
static void IOSleep(unsigned ms){
 assert(!psr_lock);
 now+=(uint64_t)ms*1000;
 if(sleep_hook)sleep_hook();
}
static int hakios_display_requested_on(void){
 return display_on?1:0;
}
static struct p145_sample p145_sample_locked(void){
 assert(psr_lock);
 return sample;
}
static bool hakios_p1271462_prepare_awake(void){
 if(!prepare_ok)return false;
 p1462_phase=1;
 return true;
}
static bool hakios_p1278_dpu_hold_begin(void){
 if(!hold_ok)return false;
 p1278_hold=true;
 sample.valid=1;
 sample.trig=p1278_saved_trigger|HW_TRIG_MASKED;
 return true;
}
static bool hakios_p1271465_awake_abort(void){
 p1278_hold=false;
 p1462_phase=0;
 sample.trig=p1278_saved_trigger;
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
 psr_lock=0;p1462_phase=0;p1278_hold=false;now=0;prepare_ok=hold_ok=abort_ok=display_on=true;sleep_hook=NULL;
 sample=(struct p145_sample){.valid=1,.trig=p1278_saved_trigger,.frame=77};
}
int main(void){
 reset();assert(hakios_p1271466_scanout_resync(3000));assert(p1466_resync_result==1&&p1466_resync_reason==0&&p1466_resync_cleanup==1&&p1462_phase==0&&!p1278_hold&&sample.trig==p1278_saved_trigger&&p1466_resync_before_frame==77&&p1466_resync_after_frame==77&&p1466_resync_masked_trig==(p1278_saved_trigger|HW_TRIG_MASKED));
 reset();sample.shadow=0x8000003f;assert(!hakios_p1271466_scanout_resync(3000));assert(p1466_resync_reason==3&&p1462_phase==0&&!p1278_hold&&sample.trig==p1278_saved_trigger);
 reset();sleep_hook=[]{}; /* replaced below for C compatibility */
 return 0;
}
`.replace('sleep_hook=[]{}; /* replaced below for C compatibility */','display_on=false;assert(!hakios_p1271466_scanout_resync(3000));assert((p1466_resync_reason==4||p1466_resync_reason==7)&&p1462_phase==0&&!p1278_hold);');
fs.writeFileSync(process.argv[2],pre+fn+post);
