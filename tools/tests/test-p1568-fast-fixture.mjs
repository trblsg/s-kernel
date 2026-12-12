import fs from 'node:fs';
import assert from 'node:assert/strict';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8').replace(/\r\n/g,'\n');
const c=read('drivers/gpu/mali/hakios.mali.c'),cpp=read('drivers/gpu/mali/hakios.mali.cpp');
const a=c.indexOf('bool hakios_p1568_private_ready(uint64_t seq){'),b=c.indexOf('static int p1568_fast_stats(',a);
assert(a>=0&&b>a);
// The extracted fixture supplies its own lock; independently check the real TU's declaration order.
const lock='static LCK_MTX_DECLARE(mali_queue_lock, &mali_lock_group);';
const group='static LCK_GRP_DECLARE(mali_lock_group, "hakios-mali");';
assert.equal(c.split(lock).length,2,'one real queue mutex declaration');
assert(c.indexOf(group)>=0 && c.indexOf(group)<c.indexOf(lock) && c.indexOf(lock)<a,'P1568 real queue mutex must be declared before fast wait');
assert(cpp.includes('b->p1568_private_wc=true;')&&cpp.includes('kIOMapWriteCombineCache, (vm_size_t) size, PAGE_SIZE'));
assert(cpp.includes('kind==0 && b->p1568_private_wc && generation && !b->closing && !fClosing && seq && hakios_p1568_private_ready(seq)'));
assert(cpp.includes('if (!fast68 && selector == kPanfrostWaitBO && ret == kIOReturnSuccess && seq != 0)'));
assert(cpp.includes('fast68 || seq == 0 || hakios_p1567_wait(seq,'));
fs.writeFileSync(process.argv[2],`
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
static unsigned p1568_wait_on,p11_dma_uncertain;
static uint64_t p1568_fast[4],p1566_wait_all,p1566_wait_immediate,mali_done_seq;
static uint64_t p1569_fast_ticks,p1569_fast_samples;
static uint64_t mach_absolute_time(void){static uint64_t t=0;return ++t;}
static unsigned mali_queue_lock;
static bool lck_mtx_try_lock(unsigned *l){if(*l)return false;*l=1;return true;}
static void lck_mtx_unlock(unsigned *l){assert(*l);*l=0;}
`+c.slice(a,b)+`
int main(void){
 mali_done_seq=9;
 assert(!hakios_p1568_private_ready(5));
 p1568_wait_on=1;
 assert(!hakios_p1568_private_ready(0));
 mali_queue_lock=1;assert(!hakios_p1568_private_ready(5)&&mali_queue_lock==1&&p1568_fast[1]==1);
 mali_queue_lock=0;assert(!hakios_p1568_private_ready(10)&&mali_queue_lock==0&&p1568_fast[2]==1);
 p11_dma_uncertain=1;assert(!hakios_p1568_private_ready(5)&&mali_queue_lock==0&&p1568_fast[3]==1);
 p11_dma_uncertain=0;assert(hakios_p1568_private_ready(9)&&mali_queue_lock==0&&p1568_fast[0]==1);
 assert(p1566_wait_all==1&&p1566_wait_immediate==1);
 assert(p1569_fast_samples==1&&p1569_fast_ticks==1);
 puts("PASS P1568 actual nonblocking queue lock path, fallback on pending/busy/uncertain");
 return 0;
}
`);
console.log('PASS P1568 extracted private BO fast wait and ownership contract');
