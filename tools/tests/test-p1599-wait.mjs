import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8');
const cut=(s,a,b)=>{const i=s.indexOf(a),j=s.indexOf(b,i+1);assert(i>=0&&j>i);return s.slice(i,j);};
const cpu=read('xnu/files/cpu.c'),usb=read('drivers/usb/hakios.dwc3.c');
const overlay=read('xnu/p125-timer-observer.py');
const edits=JSON.parse(overlay.split("EDITS=json.loads(r'''")[1].split("''')")[0]);
assert(edits['osfmk/kern/sched_prim.c'].some(x=>x[1].includes('hakios_p1599_wait_note(thread,thread->wait_timer_armed?1u:2u')));
assert(edits['osfmk/kern/waitq.c'].some(x=>x[1].includes('hakios_p1599_wait_note(thread,0,deadline>now?deadline-now:0,leeway)')));
for(const s of ['cline.len || cline.overflow','(pep[PEP_IN].active?8u:0u)','!want_return','!want_restart','hold_log_until || p1522_hold_usb_quiescing','(rd(GEVNTCOUNT)&GEVNTCOUNT_MASK)','n_events!=events99','quiet99=deny==0'])assert(usb.includes(s));
const c=`#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
static uint64_t wall=100;
static unsigned mock_cpu=3;
static uint64_t mach_absolute_time(void){return wall;}
static unsigned hakios_p125_cpu(void){return mock_cpu;}
struct mock_thread {uint64_t thread_id,owner,pid,site;};
typedef struct mock_thread *thread_t;
static void hakios_p125_owner(void *p,uint64_t *o,uint64_t *a,uint64_t *s){
 thread_t t=p;*o=t->owner;*a=t->pid;*s=t->site;
}
${cut(cpu,'volatile uint32_t hakios_p1596_idle_active','#include "hakios_p1588_impl.h"')}
${cut(cpu,'struct p1599_wait_row {','void hakios_p1241_timer_observe(unsigned cpu,unsigned reasons);')}
${cut(usb,'static unsigned p1599_usb_choose(','extern int hakios_display_requested_on')}
int main(void){
 unsigned streak=0;for(unsigned i=0;i<49;i++)assert(p1599_usb_choose(1,1,2,&streak)==2);
 assert(p1599_usb_choose(1,1,2,&streak)==8);
 assert(p1599_usb_choose(1,0,2,&streak)==2&&streak==0);
 assert(p1599_usb_choose(1,1,20,&streak)==20&&streak==0);
 assert(p1599_usb_choose(0,1,2,&streak)==2);
 struct mock_thread t={123,456,99,0};
 hakios_p1599_wait_note(&t,1,0,0);assert(!hakios_p1599_wait[0][3][0].tid);
 hakios_p1596_idle_active=1;hakios_p1596_idle_end=200;
 hakios_p1599_wait_note(&t,0,100,0);hakios_p1599_wait_note(&t,0,40000,1);
 hakios_p1599_wait_note(&t,1,0,0);hakios_p1599_wait_note(&t,2,0,0);
 struct p1599_wait_row *b=&hakios_p1599_wait[0][3][0];
 assert(b->tid==123&&b->owner==456&&b->pid==99&&b->arms==2&&b->expires==1&&b->stale==1&&b->short_arms==1&&b->zero_leeway==1);
 mock_cpu=4;hakios_p1599_wait_note(&t,1,0,0);assert(hakios_p1599_wait[0][4][0].expires==1);
 mock_cpu=3;for(unsigned i=0;i<32;i++){t.thread_id=1000+i;hakios_p1599_wait_note(&t,1,0,0);}
 assert(hakios_p1599_wait_drop[0][3][1]==1&&!hakios_p1596_idle_writers[0]);
 wall=200;hakios_p1599_wait_note(&t,1,0,0);assert(hakios_p1599_wait_drop[0][3][1]==1);
 puts("PASS P1599 wait ownership and adaptive cadence");return 0;
}
`;
if(process.argv[2])fs.writeFileSync(process.argv[2],c);
console.log('PASS P1599 source contracts');
