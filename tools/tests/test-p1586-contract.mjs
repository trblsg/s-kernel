import fs from 'node:fs';
import assert from 'node:assert/strict';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8').replace(/\r\n/g,'\n');
const c=read('drivers/gpu/mali/hakios.mali.c');
// The native XNU scheduler header owns the ABI. Never shadow it with
// an old manually declared int/void* prototype (P1586 build regression).
assert(c.includes('#include <kern/sched_prim.h>'));
assert(!/\bextern\s+[^;{}]*\bthread_block\s*\(/.test(c),'stale thread_block declaration conflicts with XNU scheduler header');
assert(c.includes('(void)thread_block(THREAD_CONTINUE_NULL); /* yield'));
const start=c.indexOf('if (assert_wait_deadline((event_t)&mali_wait_event');
const end=c.indexOf('\n\t\t}',start);
assert(start>0&&end>start);
const wait=c.slice(start,end);
assert(wait.indexOf('assert_wait_deadline')<wait.indexOf('job_bits(rd(mali'));
assert(wait.indexOf('job_bits(rd(mali')<wait.indexOf('clear_wait(current_thread()'));
assert(wait.indexOf('clear_wait(current_thread()')<wait.indexOf('thread_block(THREAD_CONTINUE_NULL)'));
assert(c.includes('clock_interval_to_deadline(MALI_IRQ_WATCH_US, NSEC_PER_USEC, &nap)'));
assert(c.includes('lck_mtx_sleep_deadline(&mali_wait_lock'));
assert(c.includes('hold82-acquire86'));
assert(c.includes('wait83=mach_absolute_time()'));
assert(read('drivers/gpu/mali/hakios.mali_lab.h').includes('p1586_gpu_wait,CTLTYPE_STRING|CTLFLAG_RD'));
const ct=read('userland/src/cputop.c');
assert(ct.includes('mc84>=1000 && mc84<64000')&&ct.includes('p1586-poster-guard:'));
assert(read('xnu/p1585-pmap.mjs').includes('pmap_sync_wimg(pn, wimg_bits_prev, wimg_bits_new)'));
if(process.argv[2])fs.writeFileSync(process.argv[2],`
#include <cassert>
#include <cstdint>
using event_t=void*;
#define THREAD_UNINT 0
#define THREAD_WAITING 1
#define THREAD_AWAKENED 2
#define THREAD_CONTINUE_NULL nullptr
static int mali_wait_event, mali, at, mask, want, nap;
static uint64_t p1586_irq_arm_recheck,p1586_irq_blocks,mali_naps,p1278_naps_total;
static bool armed, done, cancel, rejected;
static unsigned block_calls, read_calls;
static int assert_wait_deadline(event_t,int,int){armed=true;return rejected?0:THREAD_WAITING;}
static int rd(int,int){assert(armed);read_calls++;return done;}
static bool job_bits(int v,int,int){return v!=0;}
static int current_thread(){return 1;}
static int clear_wait(int,int){assert(armed);cancel=true;return 0;}
using wait_result_t=int;
using thread_continue_t=void (*)(void*,wait_result_t);
static wait_result_t thread_block(thread_continue_t){assert(armed);block_calls++;return 0;}
static void run(){${wait}}
int main(){
 done=true;run();assert(cancel&&block_calls==1&&read_calls==1&&p1586_irq_arm_recheck==1&&p1586_irq_blocks==0);
 done=false;cancel=false;run();assert(!cancel&&block_calls==2&&read_calls==2&&p1586_irq_blocks==1&&mali_naps==1);
 rejected=true;run();assert(block_calls==2&&read_calls==2);
}
`);
console.log('PASS P1586 arm-before-raw-recheck, independent acquire counter, thermal guard and scalar cache contract');
