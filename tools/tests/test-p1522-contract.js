const fs=require('fs'),path=require('path'),assert=require('assert');
const root=path.resolve(__dirname,'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8');
const disp=read('drivers/soc/exynos/hakios.p127545_disp.h');
const idle=read('drivers/power/exynos/hakios.p1277_idle.h');
const ufs=read('drivers/storage/ufs/hakios.ufshc.c');
const gl=read('userland/src/eagl.c');
const gpu=read('drivers/gpu/mali/hakios.mali.cpp');
for(const s of ['p1522_hold_bit','p1522_hold_qual','p1522_hold_elapsed<p1522_hold_request','p1522_hold_samples','p1522_disp_hold_stats','composite=0'])assert(disp.includes(s),s);
for(const s of ['p1522_retry_hist','p1522_retry_resets','fast && p150_fast_io_gen==io_gen','p1274_ticks_ms(1500)'])assert(idle.includes(s),s);
for(const s of ['p1522_irq_handler','p1522_irq_mask','assert_wait_deadline','THREAD_TIMED_OUT','p1522_ufs_irq_stats','hc_done_sign','hc_finish','1u<<24'])assert(ufs.includes(s),s);
// Native declaration ordering and scheduler header visibility: catch the
// two regressions seen by the actual ARM64 BSD compiler.
assert(disp.indexOf('SYSCTL_DECL(_kern_hakios);')>=0 && disp.indexOf('SYSCTL_DECL(_kern_hakios);')<disp.indexOf('SYSCTL_PROC(_kern_hakios,'),'DISP parent declaration must precede first SYSCTL_PROC');
assert(ufs.indexOf('#include <kern/sched_prim.h>')>=0 && ufs.indexOf('#include <kern/sched_prim.h>')<ufs.indexOf('thread_wakeup((event_t)&p1522_irq_gen)'),'UFS scheduler API header required');
assert(ufs.includes('if(w==THREAD_WAITING){') && ufs.includes('w=thread_block(THREAD_CONTINUE_NULL);'),'only block on an asserted wait');
const handler=ufs.slice(ufs.indexOf('static void p1522_irq_handler('),ufs.indexOf('static void p1522_irq_mask(void){'));
assert(!handler.includes('hc_read(')&&!handler.includes('hc_write('));
for(const s of ['p1522_gl_timing_stride','p1522-gl-timing','p12711_hash_policy'])assert(gl.includes(s),s);
assert(gpu.includes('HakiosMaliP1522Wake'));
console.log('PASS P1522 source boundaries (not native or hardware qualification)');
