import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8').replace(/\r\n/g,'\n');
const cut=(s,a,b)=>{const i=s.indexOf(a),j=s.indexOf(b,i+1);assert(i>=0&&j>i,a);return s.slice(i,j)};
const c=read('drivers/gpu/mali/hakios.mali.c'),cpp=read('drivers/gpu/mali/hakios.mali.cpp'),lab=read('drivers/gpu/mali/hakios.mali_lab.h');
for(const k of ['b->size>=65536u && b->size<=262144u','(small84 || medium84)','<(2ull<<20)-b->size','medium84?p1584_reclaim:p1583_reclaim','if(medium84)__atomic_fetch_add(&p1584_reclaim[3]','safe75 && b->p1568_private_wc && !b->user && !b->surface'])assert(cpp.includes(k),k);
assert(c.includes('stats && size>=65536u && size<1048576u && __atomic_fetch_add(&p1584_unmap_reserved,1u,__ATOMIC_RELAXED)<128u'));
assert(c.includes('if(busy83 && !lck_mtx_try_lock(&mali_job_lock)){*busy83=true;return false;}'));
for(const k of ['p1584_ref','p1584_vm_entry','p1584_reclaim','p1584_medium_unmap'])assert(lab.includes(k+',CTLTYPE_STRING|CTLFLAG_RD'));
const ref=read('xnu/p1584-named-entry.mjs'),vm=read('xnu/p1584-vm-entry.mjs'),fork=read('xnu/fork.sh');
assert(ref.includes('72e8573c3e816e7d74a3b54332ec8e444de00b8e07202b0a8b1c07136d23a717'));
assert(vm.includes('a96a9e5006025253d7f245aa39e0dce7e7d256b65bfa49e3b239a0a3653609bb'));
for(const k of ['mach_make_memory_entry_internal(map,','memory_entry_check_for_adjustment(map, entry','memoryReferenceAlloc(ref->capacity + kCapacityInc, ref)','scope84.success=err==KERN_SUCCESS'])assert(ref.includes(k),k);
for(const k of ['vm_map_copy_extract(target_map,','vm_object_change_wimg_mode(object, wimg_mode)','vm_object_unlock(object)','mach_memory_entry_allocate(object_handle)','p1584_vm_account(extract84,object84,change84,alloc84'])assert(vm.includes(k),k);
assert(fork.indexOf('node "$HERE/p1584-named-entry.mjs"')>fork.indexOf('node "$HERE/p1583-iomd.mjs"') && fork.includes('node "$HERE/p1584-vm-entry.mjs" osfmk/vm/vm_user.c'));
const ct=read('userland/src/cputop.c');
for(const k of ['base_budget84=16,event_budget84=2','proc_pidinfo(pid,28,0,ids,sizeof(ids))','proc_pidinfo(pid,15,ids[i],&t,sizeof(t))','mc84>=1000 && mc84<64000','boot84>=320 && boot84<400','scope=unique_thread_delta_not_callback','strcmp(name,"PosterBoard")','<=8000000000.0'])assert(ct.includes(k),k);
const rhelper=cut(ref,'static unsigned p1584_ref_reserved','\n`;\nconst edits=');
const vhelper=cut(vm,'static unsigned p1584_vm_reserved','\n`;\nconst edits=');
const threads=cut(ct,'static struct p1552_thread_row prior84[32];','#define MAX_PROCS').replace('top[4]={{0}}','top[4]={}').replace('struct p1552_threadinfo t={0}','struct p1552_threadinfo t={}'); // C zero-init idioms in C++ fixture only.
if(process.argv[2])fs.writeFileSync(process.argv[2],`
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
static uint64_t tick=10;
static uint64_t mach_absolute_time(){return ++tick;}
struct p1552_thread_row {uint64_t tid,user,system;};
struct p1552_threadinfo {uint64_t user,system;int32_t cpu_usage,policy,run_state,flags,sleep_time,curpri,priority,maxpriority;char name[64];};
static bool exact84=true;static unsigned reads84;static uint64_t cpu84=10;
static int proc_name(int,void *p,uint32_t n){const char *s=exact84?"PosterBoard":"Other";assert(n>strlen(s));strcpy(static_cast<char*>(p),s);return (int)strlen(s);}
static int proc_pidinfo(int,int flavor,uint64_t arg,void *p,int n){
 reads84++;
 if(flavor==28){assert(n>=16);auto *ids=static_cast<uint64_t*>(p);ids[0]=101;ids[1]=202;return 16;}
 assert(flavor==15 && n==(int)sizeof(p1552_threadinfo));
 auto *t=static_cast<p1552_threadinfo*>(p);t->user=cpu84*arg;t->system=cpu84;strcpy(t->name,"SnapshotQueue");return n;
}
`+rhelper+'\n'+vhelper+'\n'+threads+`
int main(){
 {P1584ReferenceScope s(false);assert(!s.start());s.entry(32);}
 assert(!hakios_p1584_ref_read(0));
 {P1584ReferenceScope s(true);auto t=s.start();tick+=8;s.end(1,t);s.entry(33554432);s.success=true;}
 assert(hakios_p1584_ref_read(0)==1&&hakios_p1584_ref_read(1)==0&&hakios_p1584_ref_read(2)==1&&hakios_p1584_ref_read(3)==33554432&&hakios_p1584_ref_read(5)==9);
 {P1584ReferenceScope s(true);s.entry(0);}
 assert(hakios_p1584_ref_read(1)==1&&hakios_p1584_ref_read(2)==2);
 for(unsigned i=0;i<40;i++){P1584ReferenceScope s(true);}
 assert(hakios_p1584_ref_read(0)==32&&hakios_p1584_ref_read(9)==0);
 for(unsigned i=0;i<40;i++){bool admitted=__atomic_fetch_add(&p1584_vm_reserved,1u,__ATOMIC_RELAXED)<32u;assert(admitted==(i<32u));}
 p1584_vm_account(10,100,95,4,120,1);
 p1584_vm_account(5,6,0,1,14,0);
 assert(hakios_p1584_vm_read(0)==2&&hakios_p1584_vm_read(1)==15&&hakios_p1584_vm_read(2)==106&&hakios_p1584_vm_read(3)==95&&hakios_p1584_vm_read(4)==5&&hakios_p1584_vm_read(5)==134&&hakios_p1584_vm_read(6)==1&&hakios_p1584_vm_read(7)==0&&hakios_p1584_vm_read(8)==0);
 p1584_poster_threads(42,false,320,1,1);assert(prior_count84==2&&prior_pid84==42&&reads84==3&&base_budget84==15);
 p1584_poster_threads(42,false,324,1,1);assert(reads84==3);
 cpu84=11;p1584_poster_threads(42,true,324,1,1);assert(reads84==6&&event_budget84==1&&prior84[0].user==1111);
 exact84=false;p1584_poster_threads(42,true,325,1,1);assert(reads84==6&&!prior_count84&&!prior_end84);
 puts("PASS P1584 named entry bounded timings, nested cache mode accounting, PosterBoard thread budget and identity");
}
`);
console.log('PASS P1584 named entry, medium reclaim, bounded thread evidence');
