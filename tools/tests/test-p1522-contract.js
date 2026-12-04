const fs=require('fs'),path=require('path'),assert=require('assert');
const root=path.resolve(__dirname,'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8');
const disp=read('drivers/soc/exynos/hakios.p127545_disp.h');
const idle=read('drivers/power/exynos/hakios.p1277_idle.h');
const ufs=read('drivers/storage/ufs/hakios.ufshc.c');
const gl=read('userland/src/eagl.c');
const gpu=read('drivers/gpu/mali/hakios.mali.cpp');
for(const s of ['p1522_hold_bit','p1522_hold_qual','p1522_hold_elapsed<p1522_hold_request','p1522_hold_samples','p1522_disp_hold_stats','composite=0'])assert(disp.includes(s),s);
for(const s of ['p1522_retry_hist','p1522_retry_resets','fast && p150_fast_io_gen==io_gen','p1274_ticks_ms(p1523_ufs_quiet_ms)'])assert(idle.includes(s),s);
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
// The USB tick must never execute the long hold synchronously.
const usb=read('drivers/usb/hakios.dwc3.c');
const worker=usb.slice(usb.indexOf('p1522_hold_usb_worker(__unused'),usb.indexOf('/*\n * swipe [l|r|u|d|lr|ud]'));
assert(worker.includes('kernel_thread_start(p1522_hold_usb_worker,NULL,&thread)'));
assert((worker.match(/kernel_sysctlbyname\("kern\.hakios\.p1522_disp_hold"/g)||[]).length===1,'exactly one hold syscall in worker');
assert(!worker.includes('pump_in(')&&!worker.includes('events();')&&!worker.includes('start_xfer('),'worker may not touch USB endpoint state');
assert(worker.includes('__atomic_store_n(&p1522_hold_usb_state,2u,__ATOMIC_RELEASE)'));
assert(worker.includes('if(state!=2u)return;') && worker.includes('transport live, not clock proof'));
assert(worker.includes('completion ACK follows rollback'));
for(const n of ['200005','200020','200060','134005','134020','134060'])assert(worker.includes('!strcmp(v,"'+n+'")'));
assert(usb.indexOf('p1522_hold_usb_dispatch(arg))return;')<usb.indexOf('console_sysctl(arg);'));
assert(usb.includes('p1522_hold_usb_complete();\n\t\tevents();\n\t\tpump_in();'));
assert(usb.includes('p1522_hold_usb_quiescing=true;'));
console.log('PASS P1522 source boundaries and USB hold worker separation (not native or hardware qualification)');
