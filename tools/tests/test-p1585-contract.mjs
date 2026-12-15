import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8').replace(/\r\n/g,'\n');
const cut=(s,a,b)=>{const i=s.indexOf(a),j=s.indexOf(b,i+1);assert(i>=0&&j>i,a);return s.slice(i,j)};
const ct=read('userland/src/cputop.c'),pm=read('xnu/p1585-pmap.mjs'),lab=read('drivers/gpu/mali/hakios.mali_lab.h');
for(const k of ['p1585_looks_left=10','boot85>=8 && boot85<51','names85<256','proc_pidinfo(now[count].pid,17,0,&id85,sizeof(id85))','p1585_prev && p1585_delta_valid(a,b)','scope=taskinfo_delta_not_xpc_count','gettimeofday(&wall85,NULL)','scope=existing_cpu_look','user_total_ns=','scope=cumulative_not_delta_or_birth'])assert(ct.includes(k),k);
assert(ct.includes('user_ns=%llu system_ns=%llu')&&read('userland/src/metalvk/HakiosMetalVK.mm').includes('scope=current_thread_not_submitter'));
assert(pm.includes('db2612d5966dde12f8bc4ac752437d3a305d8ed9e61f50837a77d95f6dca309f'));
for(const k of ['#if !XNU_MONITOR','n<32768u && !(n&255u)','pmap_update_cache_attributes_locked(pn, cacheattr, true)','pmap_sync_wimg(pn, wimg_bits_prev, wimg_bits_new)'])assert(pm.includes(k),k);
assert(read('xnu/fork.sh').includes('node "$HERE/p1585-pmap.mjs" osfmk/arm/pmap/pmap.c || return 1'));
for(const k of ['p1585_pmap_wc','p1585_reclaim_age'])assert(lab.includes(k+',CTLTYPE_STRING|CTLFLAG_RD'));
const jobs=read('userland/mkjobs.py');
assert(jobs.includes("targets = ('com.apple.dmd.policy', 'com.apple.wifi.manager', 'com.apple.kvsd',")&&jobs.includes('scope=declaration_not_live_service')&&jobs.includes('p1585_provider_audit()'));
const sample=cut(ct,'struct sample {','static struct sample last');
const identity=cut(ct,'static const char *const p1585_names[]','static int p141_read_int').replace('_Static_assert','static_assert');
const pmap=cut(pm,'static unsigned p1585_wc_seen;','\n#endif\nuint64_t hakios_p1585_pmap_read');
if(process.argv[2])fs.writeFileSync(process.argv[2],`
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#define VM_WIMG_WCOMB 5u
`+sample+'\n'+identity+'\n'+pmap+`
int main(){
 assert(sizeof(p1585_unique)==56);
 assert(p1585_target("SpringBoard")!=0&&p1585_target("mDNSResponder")!=0&&!p1585_target("SpringBoardExtra"));
 sample a{},b{};a.pid=b.pid=8;a.target85=b.target85=p1585_target("SpringBoard");a.identity85=b.identity85=123;a.user=50;b.user=20;a.sys=10;b.sys=5;
 assert(p1585_delta_valid(&a,&b));assert(!p1585_delta_valid(&a,nullptr));
 b.identity85=124;assert(!p1585_delta_valid(&a,&b));b.identity85=123;b.user=51;assert(!p1585_delta_valid(&a,&b));b.user=20;b.target85=2;assert(!p1585_delta_valid(&a,&b));b.target85=a.target85;a.identity85=0;assert(!p1585_delta_valid(&a,&b));
 assert(!p1585_wc_sample(0));unsigned n=0;for(unsigned i=0;i<40000;i++)if(p1585_wc_sample(VM_WIMG_WCOMB))n++;
 assert(n==128&&p1585_wc_seen==32768);
 p1585_wc_account(1,3,8,9,20,true);assert(p1585_wc_stats[0]==1&&p1585_wc_stats[1]==1&&p1585_wc_stats[2]==2&&p1585_wc_stats[3]==5&&p1585_wc_stats[4]==1&&p1585_wc_stats[5]==11&&p1585_wc_stats[6]==19);
 puts("PASS P1585 exact PID identity and bounded WC phase accounting");
}
`);
console.log('PASS P1585 boot XPC clock and identity contract, scalar cache sync preserved, reclaim age and provider audit');
