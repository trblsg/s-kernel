// Generate a host harness around the ACTUAL production admission function.
// Fake MMIO/locks/time only; not a native driver or a concurrency proof.
const fs=require('fs'),path=require('path'),assert=require('assert');
const root=path.join(__dirname,'../..'),src=fs.readFileSync(path.join(root,'drivers/display/dpu/hakios.exynos_dpu.c'),'utf8');
const a=src.indexOf('static bool p144_hold_begin(bool quiet)'),b=src.indexOf('/* The closed gate',a);
assert(a>=0&&b>a);assert(process.argv.length===3,'output .c path required');
const pre=String.raw`
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "hakios.p1278_panel.h"
#define NSEC_PER_MSEC 1
#define SHADOW_REQ 1
#define TRIG_CONTROL 2
#define HW_TRIG_EN 1u
#define HW_TRIG_MASKED 16u
#define SW_TRIG_EN 256u
#define __builtin_arm_dsb(x) ((void)0)
static int p1278_transition_lock,psr_lock,decon;
static bool p1278_hold,p145_quiet_wait,p1278_hold_fault;
static unsigned p1462_phase;
static bool valid,off_requested,psr_ok,idle,masked_ok,restore_ok,late_shadow;
static unsigned lock_busy,shadow_at,drain_at,cancel_at,now,mask_writes,unlocks,release_calls,published,last_reason;
static uint32_t shadow,trig,frame,p1278_saved_trigger;
static struct p145_sample { uint32_t valid,shadow,trig,frame; } sample;
struct p145_trace { uint32_t lock_polls,pre_polls,masked_polls,frame_changes; uint64_t start; struct p145_sample first,last; };
static bool p145_valid_locked(void){return valid&&!p1278_hold_fault;}
static bool p145_off_requested(void){return off_requested;}
static bool lck_mtx_try_lock(int *m){if(lock_busy){lock_busy--;return false;}assert(!*m);*m=1;return true;}
static void lck_mtx_unlock(int *m){assert(*m);*m=0;unlocks++;}
static void lck_spin_lock(int *m){assert(!*m);*m=1;}
static void lck_spin_unlock(int *m){assert(*m);*m=0;}
static uint64_t mach_absolute_time(void){return now;}
static void clock_interval_to_deadline(unsigned ms,unsigned unit,uint64_t *d){(void)unit;*d=now+ms;}
static uint32_t rd(int base,int reg){(void)base;assert(valid);return reg==SHADOW_REQ?shadow:trig;}
static void wr(int base,int reg,uint32_t v){(void)base;assert(valid);assert(reg==TRIG_CONTROL);mask_writes++;trig=masked_ok?v:v^HW_TRIG_MASKED;if(late_shadow)shadow=0x8000003f;}
static bool psr_release_locked(void){return psr_ok;}
static bool p1278_dpu_transfer_idle(void){return idle;}
static struct p145_sample p145_sample_locked(void){
    sample=(struct p145_sample){valid,shadow,trig,frame};return sample;
}
static void p145_sample_next(struct p145_trace *t){struct p145_sample s=p145_sample_locked();if(t->last.valid&&s.valid&&s.frame!=t->last.frame)t->frame_changes++;t->last=s;}
static void p145_publish(struct p145_trace *t,unsigned reason){(void)t;assert(!psr_lock);published++;last_reason=reason;}
static void IOSleep(unsigned ms){
    assert(!psr_lock);now+=ms;
    if(shadow_at && now>=shadow_at && !(trig&HW_TRIG_MASKED)){shadow=0;frame++;}
    if(drain_at && now>=drain_at)idle=true;
    if(cancel_at && now>=cancel_at)off_requested=false;
}
bool hakios_p1278_dpu_hold_end(void){
    assert(p1278_hold && p1278_transition_lock && !psr_lock);
    release_calls++;p1278_hold=false;
    if(restore_ok)trig=p1278_saved_trigger;else p1278_hold_fault=true;
    lck_mtx_unlock(&p1278_transition_lock);return restore_ok;
}
`;
const post=String.raw`
static void reset(void){
    p1278_transition_lock=psr_lock=0;
    p1278_hold=p145_quiet_wait=p1278_hold_fault=false;
    valid=off_requested=psr_ok=idle=masked_ok=restore_ok=true;late_shadow=false;
    lock_busy=shadow_at=drain_at=cancel_at=now=mask_writes=unlocks=release_calls=published=last_reason=0;
    shadow=0;trig=HW_TRIG_EN;frame=1;
}
static void refused(unsigned reason,bool was_masked){
    assert(!p144_hold_begin(true));assert(last_reason==reason && published==1);
    assert(!p1278_transition_lock && !psr_lock && !p145_quiet_wait && !p1278_hold);
    assert(mask_writes==(unsigned)was_masked && release_calls==(unsigned)was_masked);
}
int main(void){
    reset();shadow=0x8000003f;shadow_at=34;idle=false;drain_at=39;
    assert(p144_hold_begin(true));assert(last_reason==P145_OK && now==39);
    assert(p1278_transition_lock && p1278_hold && !psr_lock && shadow==0 && frame>1);
    assert(hakios_p1278_dpu_hold_end());assert(!p1278_transition_lock);
    reset();lock_busy=100;refused(P145_MUTEX,false);assert(now==40);
    reset();valid=false;refused(P145_ELIG,false);
    reset();psr_ok=false;refused(P145_PSR,false);assert(p1278_hold_fault);
    reset();shadow=0x8000003f;refused(P145_SHADOW,false);assert(now==100 && shadow==0x8000003f);
    reset();trig=HW_TRIG_EN|HW_TRIG_MASKED;refused(P145_TRIGGER,false);
    reset();masked_ok=false;refused(P145_MASK,true);
    reset();idle=false;refused(P145_DRAIN,true);assert(now==25);
    reset();shadow=0x8000003f;cancel_at=5;refused(P145_CANCEL,false);
    reset();idle=false;cancel_at=5;refused(P145_CANCEL,true);
    reset();idle=false;restore_ok=false;refused(P145_RESTORE,true);assert(p1278_hold_fault);
    reset();late_shadow=true;refused(P145_LATE_SHADOW,true);assert(shadow==0x8000003f);
    reset();off_requested=false;shadow=0x8000003f;assert(p144_hold_begin(false));assert(!published);assert(hakios_p1278_dpu_hold_end());
    puts("Rev14.5 actual hold function fake-MMIO: 13 admission/cancel/rollback paths PASS");
    return 0;
}
`;
fs.writeFileSync(process.argv[2],pre+src.slice(a,b)+post);
