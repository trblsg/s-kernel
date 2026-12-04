// Compile actual DPU gate/park/adopt/finish and XNU RAII/cancel branch
// against deterministic fake MMIO, clock, locks and surface refs.
const fs=require('fs'),path=require('path'),assert=require('assert');
const d=fs.readFileSync(path.join(__dirname,'../../drivers/display/dpu/hakios.exynos_dpu.c'),'utf8');
assert(process.argv.length===4,'output .cpp and native framebuffer path');
const x=fs.readFileSync(process.argv[3],'utf8').replace(/\r\n/g,'\n');
function cut(s,a,b){const i=s.indexOf(a),j=s.indexOf(b,i+1);assert(i>=0&&j>i,a);return s.slice(i,j)}
const gate=cut(d,'#define P1462_CLOSED','static void p1278_transition_exit').replaceAll('#if __has_include(<kern/hakios_p125.h>)','#if 1');
const guard=cut(d,'static bool p1462_witness_locked(void)','SYSCTL_DECL(_kern_hakios);');
const lease=cut(x,'extern "C" unsigned hakios_p1271462_xnu_api(void)','void\nIOMobileFramebuffer::presenter(void)');
const cancel=cut(x,'        if(!lease.allowed()){\n            /* Once','\t\t/* the frame before is done');
const pre=String.raw`
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "hakios.p1278_panel.h"
#define NSEC_PER_MSEC 1
#define TRIG_CONTROL 1
#define SHADOW_REQ 2
#define FRAME_COUNT 3
#define HW_TRIG_EN 1
#define HW_TRIG_MASKED 16
#define SW_TRIG_EN 256
#define __builtin_arm_dsb(v) ((void)0)
static int psr_lock,p1278_transition_lock,decon,probed=1,mode=2;
static bool p1278_hold,p1278_hold_fault,p145_quiet_wait,p545_dpu_masked,valid=true,idle=true;
static unsigned psr_owner,requested,writes;
static uint32_t p1278_saved_trigger=0x1001,trig,shadow,frame;
static uint64_t now;
static uintptr_t me=1;
static void (*sleep_hook)();
static unsigned present_hints;
void hakios_p1271464_present_hint(void){present_hints++;}
static void *current_thread(){return (void*)me;}
int hakios_display_requested_on(void){return requested;}
static void lck_spin_lock(int *m){assert(!*m);*m=1;}
static void lck_spin_unlock(int *m){assert(*m);*m=0;}
static bool lck_mtx_try_lock(int *m){if(*m)return false;*m=1;return true;}
static void lck_mtx_unlock(int *m){assert(*m);*m=0;}
static void clock_interval_to_deadline(unsigned t,unsigned, uint64_t *v){*v=now+t;}
static uint64_t mach_absolute_time(){return now;}
static void absolutetime_to_nanoseconds(uint64_t v,uint64_t *ns){*ns=v;}
static void IOSleep(unsigned ms){assert(!psr_lock);now+=ms;if(sleep_hook)sleep_hook();}
typedef void *event_t;
typedef int wait_result_t;
#define FALSE false
#define THREAD_AWAKENED 0
#define THREAD_WAITING 1
#define THREAD_TIMED_OUT 2
#define THREAD_UNINT 0
static uint64_t deadline;
static bool awakened;
bool hakios_p148_guarded_off(){return requested==0;}
static wait_result_t assert_wait_deadline(event_t,int,uint64_t until){assert(!psr_lock);deadline=until;awakened=false;return THREAD_WAITING;}
static void thread_wakeup_prim(event_t,bool,int){awakened=true;}
static wait_result_t thread_block(void*){assert(!psr_lock);if(sleep_hook)sleep_hook();if(awakened)return THREAD_AWAKENED;now=deadline;return THREAD_TIMED_OUT;}
static bool p145_valid_locked(){return valid&&!p1278_hold_fault&&!p545_dpu_masked;}
static bool p1278_dpu_transfer_idle(){return idle;}
static uint32_t rd(int,int reg){assert(psr_lock);return reg==TRIG_CONTROL?trig:reg==SHADOW_REQ?shadow:frame;}
static void wr(int,int reg,uint32_t value){assert(psr_lock&&reg==TRIG_CONTROL);trig=value;writes++;}
`;
const middle=String.raw`
#define SWAP_LAYERS 2
#define SWAP_QUEUE 2
#define SWAP_ID 0
struct MiniIOSurface {int refs,use;};
static void MiniIOSurfaceUse(MiniIOSurface *s,int delta){s->use+=delta;assert(s->use>=0);}
static void MiniIOSurfaceDrop(MiniIOSurface *s){assert(s->refs>0);s->refs--;}
static uint32_t swapWord(uint32_t *s,int idx){return s[idx];}
static void IOLockLock(int *m){assert(!*m);*m=1;}
static void IOLockUnlock(int *m){assert(*m);*m=0;}
static void IOLockWakeup(int *m,unsigned*,bool){assert(*m);}
struct Queue {
 int lock=0,*fSwapLock=&lock;
 unsigned fSwapsWaiting=1,fSwapFirst=0,fStatLost=0,fFpsLost=0;
 uint32_t fSwap[SWAP_QUEUE][1]={{17},{18}};
 MiniIOSurface *fSwapSurfaces[SWAP_QUEUE][SWAP_LAYERS]={{nullptr,nullptr},{nullptr,nullptr}};
 uint8_t fSwapInUse[SWAP_QUEUE]={1,0};
 uint32_t marked=0;
 void markShown(uint32_t id){assert(!lock);marked=id;}
 void once(){for(unsigned i=0;i<1;i++){
 P1462PresentLease lease;
`;
const post=String.raw`
 assert(false&&"guarded cancellation must not reach drawing");
 }}
};
static void reset(){
 p1462_gate=p1462_phase=p1462_epoch=p1462_refusal=p1462_parks=p1462_adopts=p1462_releases=p1462_samples=p1462_violations=p1462_deferred=p1462_cancelled=0;
 p1462_present_seen=false;p1464_present_notified=false;present_hints=0;p1462_present_owner=0;psr_lock=p1278_transition_lock=0;
 p1278_hold=p1278_hold_fault=p145_quiet_wait=p545_dpu_masked=p148_park_valid=false;valid=idle=true;psr_owner=requested=writes=0;me=1;now=0;sleep_hook=nullptr;
 p1465_awake_aborts=p1465_awake_abort_faults=0;
 p149_present_opt=p149_present_gen=0;p149_present_waits=p149_present_timeouts=p149_present_ticks=p149_present_signals=0;
 trig=p1278_saved_trigger;shadow=0;frame=4300;
}
static void seen(){ {P1462PresentLease l;assert(l.allowed()&&p1462_scan_allowed());}assert(p1462_gate==0&&present_hints==1);}
static void held(){p1278_hold=true;p1278_transition_lock=1;trig=p1278_saved_trigger|HW_TRIG_MASKED;}
static void parked(){seen();assert(hakios_p1271462_prepare());held();assert(hakios_p1271462_park(frame,true));assert(!p1278_transition_lock&&!p1278_hold&&p1462_phase==2&&p1462_gate==P1462_CLOSED);}
int main(){
 reset();assert(!hakios_p1271462_prepare());assert(!hakios_p1271462_present_enter(1461));
 seen();assert(hakios_p1271462_present_enter(1462));
 sleep_hook=[](){assert(p1462_closed()&&p1462_scan_allowed());me=2;assert(!p1462_scan_allowed());me=1;hakios_p1271462_present_exit();sleep_hook=nullptr;};
 assert(hakios_p1271462_prepare()&&p1462_gate==P1462_CLOSED);hakios_p1271462_cancel();assert(p1462_gate==0);
 reset();seen();assert(hakios_p1271462_present_enter(1462));assert(!hakios_p1271462_prepare()&&p1462_gate==1&&p1462_refusal==1);hakios_p1271462_present_exit();
 reset();seen();assert(hakios_p1271462_present_enter(1462));sleep_hook=[](){requested=1;sleep_hook=nullptr;};assert(!hakios_p1271462_prepare()&&p1462_gate==1);hakios_p1271462_present_exit();
 reset();seen();requested=1;assert(hakios_p1271462_prepare_awake()&&p1462_phase==1&&p1462_epoch==0);hakios_p1271462_cancel();assert(p1462_gate==0&&p1462_phase==0);
 reset();seen();requested=1;assert(hakios_p1271462_prepare_awake());held();p1278_hold_fault=true;p145_quiet_wait=true;
 assert(hakios_p1271465_awake_abort()&&p1462_gate==0&&p1462_phase==0&&!p1278_hold&&!p1278_hold_fault&&!p1278_transition_lock&&trig==p1278_saved_trigger&&writes==1&&p1465_awake_aborts==1&&!p1465_awake_abort_faults);
 reset();seen();requested=1;assert(hakios_p1271462_prepare_awake());p1278_hold_fault=true;
 assert(hakios_p1271465_awake_abort()&&p1462_gate==0&&p1462_phase==0&&!p1278_hold_fault&&!p1278_transition_lock&&writes==0&&p1465_awake_aborts==1);
 reset();seen();requested=1;assert(hakios_p1271462_prepare_awake());trig=p1278_saved_trigger|SW_TRIG_EN;
 assert(!hakios_p1271465_awake_abort()&&p1462_gate==0&&p1462_phase==0&&!p1278_hold_fault&&!p1278_transition_lock&&p1465_awake_abort_faults==1);

 // Rev15.2: test the extracted production epoch witnesses, not a replacement.
 reset();assert(!hakios_p152_park_epoch()&&!hakios_p152_review_epoch());
 parked();assert(hakios_p152_park_epoch()==1&&!hakios_p152_review_epoch()&&writes==0);
 p545_dpu_masked=true;assert(!hakios_p152_park_epoch()&&writes==0);
 p545_dpu_masked=false;requested=1;assert(hakios_p152_park_epoch()==1&&writes==0);
 assert(hakios_p1271462_adopt()&&!hakios_p152_park_epoch()&&!hakios_p152_review_epoch());
 assert(hakios_p1271462_finish(true)&&hakios_p152_review_epoch()==1&&writes==1);
 reset();parked();frame++;assert(!hakios_p152_park_epoch()&&p1462_violations==1&&!p148_park_valid&&writes==0);
 reset();parked();shadow=1;assert(!hakios_p152_park_epoch()&&p1462_violations==1&&writes==0);
 reset();parked();assert(hakios_p1271462_adopt());assert(!hakios_p1271462_finish(false)&&!hakios_p152_review_epoch());
 puts("Rev15.2 actual DPU park/review epoch, conflicting owner and fail-closed witness PASS (mock)");
 reset();parked();for(unsigned i=0;i<60;i++){IOSleep(1000);lck_spin_lock(&psr_lock);assert(p1462_witness_locked());lck_spin_unlock(&psr_lock);P1462PresentLease l;assert(!l.allowed());}
 assert(now==60000&&writes==0&&!p1278_transition_lock&&frame==4300&&trig==0x1011);
 MiniIOSurface surface={2,2};Queue q;q.fSwapSurfaces[0][0]=&surface;q.once();assert(q.marked==17&&q.fSwapsWaiting==0&&q.fStatLost==1&&surface.refs==1&&surface.use==1&&p1462_cancelled==1);
 assert(hakios_p1271462_adopt()&&p1462_sleep_ms==60000);IOSleep(125);{P1462PresentLease l;assert(!l.allowed());}Queue q2;q2.fSwapSurfaces[0][0]=&surface;q2.once();assert(q2.fSwapsWaiting==1&&!q2.marked&&surface.refs==1);
 assert(hakios_p1271462_finish(true)&&p1462_phase==0&&p1462_gate==0&&writes==1&&trig==0x1001&&!p1278_transition_lock);seen();
 reset();parked();frame++;assert(!hakios_p1271462_adopt()&&p1462_phase==4&&p1462_gate==P1462_CLOSED&&writes==0);
 reset();parked();shadow=0x8000003f;assert(!hakios_p1271462_adopt()&&writes==0);
 reset();parked();trig=0x1001;assert(!hakios_p1271462_adopt()&&writes==0);
 reset();parked();idle=false;assert(!hakios_p1271462_adopt()&&writes==0);
 reset();parked();assert(hakios_p1271462_adopt());assert(!hakios_p1271462_finish(false)&&p1462_phase==4&&p1462_gate==P1462_CLOSED&&!p1278_transition_lock&&writes==0);
 reset();seen();assert(hakios_p1271462_prepare());held();assert(!hakios_p1271462_park(frame,false)&&p1462_phase==4&&!p1278_transition_lock&&writes==0);
 reset();parked();p1278_transition_lock=1;assert(!hakios_p1271462_adopt()&&p1462_phase==4&&p1462_refusal==6&&writes==0);
 reset();parked();p149_present_opt=1;auto gen=hakios_p149_present_token();
 assert(hakios_p149_present_wait(gen)&&now==1000&&p149_present_timeouts==1);
 gen=hakios_p149_present_token();hakios_p149_present_signal();assert(!hakios_p149_present_wait(gen)); // enqueue before assert
 gen=hakios_p149_present_token();sleep_hook=[](){hakios_p149_present_signal();sleep_hook=nullptr;};
 assert(hakios_p149_present_wait(gen)&&now==1000&&p149_present_timeouts==1); // enqueue during wait
 gen=hakios_p149_present_token();sleep_hook=[](){assert(hakios_p1271462_adopt());assert(hakios_p1271462_finish(true));sleep_hook=nullptr;};
 assert(hakios_p149_present_wait(gen)&&p1462_gate==0&&p149_present_timeouts==1);
 assert(!hakios_p149_present_wait(hakios_p149_present_token()));
 puts("Rev1462/1465/149 actual gate/guard + idle event wait: admission, enqueue race, timeout, wake, fail-closed PASS (mock)");
 return 0;
}
`;
fs.writeFileSync(process.argv[2],pre+gate+guard+lease+middle+cancel+post);
