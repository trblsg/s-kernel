import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8').replace(/\r\n/g,'\n');
const cut=(s,a,b)=>{const i=s.indexOf(a),j=s.indexOf(b,i+1);assert(i>=0&&j>i,a);return s.slice(i,j)};
const c=read('drivers/gpu/mali/hakios.mali.c'),cpp=read('drivers/gpu/mali/hakios.mali.cpp'),lab=read('drivers/gpu/mali/hakios.mali_lab.h');
assert(c.includes('if(busy83 && !lck_mtx_try_lock(&mali_job_lock)){*busy83=true;return false;}'));
assert(c.includes('bool due=mali_queue_count!=0;')&&c.includes('HakiosMaliReap(); /* after releasing queue and job locks */'));
for(const k of ['safe75 && b->p1568_private_wc && !b->user && !b->surface','small84=b->size<65536u','(small84 || medium84)','<32u','<(2ull<<20)-b->size','hakios_p1583_reap_due();','b->p1583_deferred=busy83','if(!deferred83)HakiosMaliReap()','if(busy83 && *busy83)return false','else __atomic_fetch_add(&p1583_reclaim[3]'])assert(cpp.includes(k),k);
assert(c.includes('p1583_submit_account(hold82,wake83,setup83,wait83,end83,status)'));
for(const k of ['p1583_iomd','p1583_reclaim','p1583_submit'])assert(lab.includes(k+',CTLTYPE_STRING|CTLFLAG_RD'));
const overlay=read('xnu/p1583-iomd.mjs');
assert(overlay.includes('9963ef1a82cfe5e1bfca797c17c686c54eeea6e631ed349babfc80ac8c824379'));
for(const k of ['initMemoryEntries(dataSize, mapper)','memoryReferenceCreate(0, &_memRef)','IOReturn prepResult83=prepare();','error = wireVirtual(forDirection);','scope83.end(0,wire83)','P1583 modified base'])assert(overlay.includes(k),k);
assert(read('xnu/fork.sh').includes('node "$HERE/p1583-iomd.mjs" iokit/Kernel/IOMemoryDescriptor.cpp || return 1'));
const ct=read('userland/src/cputop.c');
assert(ct.includes('history83[4]')&&ct.includes('scope=prior_top_list_not_ipc')&&ct.includes('if(history_count83<4)history_count83++'));
const helper=cut(overlay,'static unsigned p1583_iomd_reserved','\n`;\nconst edits=');
const free=cut(cpp,'bool\nHakiosMaliUserClient::freeBuffer(', '\n/*\n * A handle');
const reap=cut(cpp,'void HakiosMaliReap(void){','void HakiosMaliP12711Stats(');
const age=cut(cpp,'static uint64_t p1585_age[2][4];','static IOLock * gMaliLock;');
const timing=cut(c,'static uint64_t p1583_submit_ticks','struct p1273_wake_info');
if(process.argv[2])fs.writeFileSync(process.argv[2],`
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
using task_t=void*;using IOByteCount=uint64_t;using IOOptionBits=unsigned;
static int task;static task_t kernel_task=&task;
enum {kIOMemoryPersistent=1,kIOMemoryAutoPrepare=2,kIOMemoryBufferPageable=4};
static uint64_t tick=10;
static uint64_t mach_absolute_time(){return ++tick;}
static uint64_t p1574_us(uint64_t t){return mach_absolute_time()-t;}
static void p1575_add(unsigned,uint64_t){}
static unsigned hakios_p1575_mali_profile(){return 1;}
static bool safe=true,due=true,busy=true;static unsigned disposes,refs,lock;
static unsigned *gMaliLock=&lock;
static void IOLockLock(unsigned *l){assert(!*l);*l=1;}
static void IOLockUnlock(unsigned *l){assert(*l);*l=0;}
struct OSObject {void retain(){refs++;}void release(){assert(!lock&&refs);refs--;}};
struct mali_buffer {bool closing,p1568_private_wc,user,p1583_deferred;void *surface;uint64_t size,last_seq,deferred_at85;OSObject *deferred_owner;struct mali_buffer *deferred_next;};
struct HakiosMaliUserClient:OSObject{bool freeBuffer(mali_buffer*,bool=false);};
static bool hakios_mali_reclaim_safe(uint64_t){return safe;}
static bool hakios_p1583_reap_due(){return due;}
static uint64_t p1583_reclaim[4],p1584_reclaim[4],p11_deferred_bytes;
static uint32_t p11_pending,p11_highwater,p11_reclaimed;
static mali_buffer *p11_deferred;
static bool p11_dispose(mali_buffer*b,bool*pending=nullptr){
 if(pending&&busy){*pending=true;return false;}
 disposes++;memset(b,0,sizeof(*b));return true;
}
`+helper+'\n'+timing+'\n'+age+'\n'+free+'\n'+reap+`
static mali_buffer small(){mali_buffer b{};b.p1568_private_wc=true;b.size=4096;return b;}
int main(){
 assert(p1583_iomd_match(kernel_task,32u*1024u*1024u,3));
 assert(!p1583_iomd_match(kernel_task,32u*1024u*1024u,7));
 {P1583DescriptorScope x(0,true);auto a=x.start();tick+=5;x.end(0,a);auto b=x.start();tick+=7;x.end(1,b);auto d=x.start();tick+=3;x.end(2,d);x.success=true;}
 {P1583DescriptorScope x(1,true);auto a=x.start();tick+=9;x.end(0,a);x.success=true;}
 assert(hakios_p1583_iomd_read(0)==1&&hakios_p1583_iomd_read(1)==0&&hakios_p1583_iomd_read(2)==6&&hakios_p1583_iomd_read(3)==8&&hakios_p1583_iomd_read(4)==4);
 assert(hakios_p1583_iomd_read(6)==1&&hakios_p1583_iomd_read(7)==0&&hakios_p1583_iomd_read(8)==10);
 for(unsigned i=0;i<40;i++){P1583DescriptorScope x(0,true);}
 assert(hakios_p1583_iomd_read(0)==32&&hakios_p1583_iomd_read(1)==31);
 p1583_submit_account(1,4,6,15,20,0);assert(p1583_submit_ticks[0]==1&&p1583_submit_ticks[2]==3&&p1583_submit_ticks[3]==2&&p1583_submit_ticks[4]==9&&p1583_submit_ticks[5]==5&&p1583_submit_ticks[6]==19);
 HakiosMaliUserClient owner;auto b=small();
 lock=1;assert(owner.freeBuffer(&b,true));assert(b.closing&&b.p1583_deferred&&b.deferred_owner==&owner&&p11_pending==1&&p11_deferred_bytes==4096&&refs==1&&!disposes);lock=0;
 safe=false;HakiosMaliReap();assert(p11_pending==1&&refs==1&&!disposes);
 safe=true;busy=false;HakiosMaliReap();assert(!p11_pending&&!refs&&disposes==1&&p1583_reclaim[3]==1);
 busy=true;due=false;b=small();lock=1;assert(!owner.freeBuffer(&b,true));lock=0;assert(disposes==2&&!p11_pending);
 due=true;b=small();b.user=true;lock=1;assert(!owner.freeBuffer(&b,true));lock=0;assert(disposes==3&&!p11_pending);
 b=small();p11_pending=32;lock=1;assert(!owner.freeBuffer(&b,true));lock=0;assert(disposes==4&&p11_pending==32);p11_pending=0;
 b=small();busy=false;lock=1;assert(!owner.freeBuffer(&b,true));lock=0;assert(disposes==5&&p1583_reclaim[0]==2&&p1583_reclaim[1]==1&&p1583_reclaim[2]==1);
 // P1584: medium candidate with same global limits; large and pressure fall back.
 b=small();b.size=65536;busy=true;lock=1;assert(owner.freeBuffer(&b,true));lock=0;
 assert(p1584_reclaim[0]==1&&p1584_reclaim[1]==1&&refs==1&&p11_pending==1&&p11_deferred_bytes==65536);
 busy=false;HakiosMaliReap();assert(!p11_pending&&!refs&&p1584_reclaim[3]==1);
 b=small();b.size=262144;busy=true;lock=1;assert(owner.freeBuffer(&b,true));lock=0;
 busy=false;HakiosMaliReap();assert(p1584_reclaim[3]==2);
 b=small();b.size=266240;busy=true;lock=1;assert(!owner.freeBuffer(&b,true));lock=0;assert(!p11_pending&&p1584_reclaim[0]==2);
 b=small();b.size=262144;p11_deferred_bytes=(2ull<<20)-b.size;lock=1;assert(!owner.freeBuffer(&b,true));lock=0;assert(!p11_pending&&p1584_reclaim[0]==2);p11_deferred_bytes=0;
 assert(HakiosMaliP1585Age(0)==1&&HakiosMaliP1585Age(4)==2&&HakiosMaliP1585Age(1)>0&&HakiosMaliP1585Age(5)>0);
 p1585_age_account(false,1,26000001);assert(HakiosMaliP1585Age(3)==1&&HakiosMaliP1585Age(2)==26000000);
 puts("PASS P1583/84/85 descriptor phases, submit timing, defer/reap age and ownership");
}
`);
console.log('PASS P1583 descriptor pin, safe deferred reclaim, submit split, prior context');
