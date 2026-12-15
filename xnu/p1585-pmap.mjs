// Bounded observation of the original scalar pmap path; no cache or TLB changes.
import fs from 'node:fs';
import crypto from 'node:crypto';
const p=process.argv[2];if(!p)throw Error('usage: p1585-pmap.mjs pmap.c');
let s=fs.readFileSync(p,'utf8').replace(/\r\n/g,'\n');
const pin='db2612d5966dde12f8bc4ac752437d3a305d8ed9e61f50837a77d95f6dca309f';
const helper=`#include <mach/mach_time.h>
/* P1585: non-monitor scalar WC path only, sample every 256th of first
 * 32768 WC candidates. Generic pages, not object/caller identity. */
#if !XNU_MONITOR
static unsigned p1585_wc_seen;
static uint64_t p1585_wc_stats[8];
static bool p1585_wc_sample(unsigned attr){
    if(attr!=VM_WIMG_WCOMB || __atomic_load_n(&p1585_wc_seen,__ATOMIC_RELAXED)>=32768u)return false;
    unsigned n=__atomic_fetch_add(&p1585_wc_seen,1u,__ATOMIC_RELAXED);
    return n<32768u && !(n&255u);
}
static void p1585_wc_account(uint64_t begin,uint64_t locked,uint64_t updated,uint64_t unlocked,uint64_t end,bool changed){
    const uint64_t v[8]={1,changed,locked-begin,updated-locked,unlocked-updated,end-unlocked,end-begin,0};
    for(unsigned i=0;i<7;i++)__atomic_fetch_add(&p1585_wc_stats[i],v[i],__ATOMIC_RELAXED);
}
#endif
uint64_t hakios_p1585_pmap_read(unsigned i);
uint64_t hakios_p1585_pmap_read(unsigned i){
#if !XNU_MONITOR
    if(i==7)return __atomic_load_n(&p1585_wc_seen,__ATOMIC_RELAXED);
    return i<7?__atomic_load_n(&p1585_wc_stats[i],__ATOMIC_RELAXED):0;
#else
    (void)i;return 0;
#endif
}
`;
const edits=[
['#include <san/kasan.h>','#include <san/kasan.h>\n'+helper],
['\tif (cacheattr & VM_WIMG_USE_DEFAULT) {\n\t\tcacheattr = VM_WIMG_DEFAULT;\n\t}\n\n\tpai = pa_index(paddr);\n\n\tpvh_lock(pai);','\tif (cacheattr & VM_WIMG_USE_DEFAULT) {\n\t\tcacheattr = VM_WIMG_DEFAULT;\n\t}\n\n\tpai = pa_index(paddr);\n#if !XNU_MONITOR\n\tbool trace85=p1585_wc_sample(cacheattr);\n\tuint64_t begin85=trace85?mach_absolute_time():0;\n#endif\n\tpvh_lock(pai);\n#if !XNU_MONITOR\n\tuint64_t locked85=trace85?mach_absolute_time():0;\n#endif'],
['\tif (wimg_bits_new != wimg_bits_prev) {\n\t\tpmap_update_cache_attributes_locked(pn, cacheattr, true);\n\t}\n\n\tpvh_unlock(pai);\n\n\tpmap_sync_wimg(pn, wimg_bits_prev, wimg_bits_new);','\tif (wimg_bits_new != wimg_bits_prev) {\n\t\tpmap_update_cache_attributes_locked(pn, cacheattr, true);\n\t}\n#if !XNU_MONITOR\n\tuint64_t updated85=trace85?mach_absolute_time():0;\n#endif\n\tpvh_unlock(pai);\n#if !XNU_MONITOR\n\tuint64_t unlocked85=trace85?mach_absolute_time():0;\n#endif\n\tpmap_sync_wimg(pn, wimg_bits_prev, wimg_bits_new);\n#if !XNU_MONITOR\n\tif(trace85)p1585_wc_account(begin85,locked85,updated85,unlocked85,mach_absolute_time(),wimg_bits_prev!=wimg_bits_new);\n#endif']
];
const hash=t=>crypto.createHash('sha256').update(t).digest('hex');
if(s.includes('static unsigned p1585_wc_seen')){
 let restored=s;for(const [old,next] of [...edits].reverse()){if(restored.split(next).length!==2)throw Error('P1585 pmap incomplete overlay');restored=restored.replace(next,old);}
 if(hash(restored)!==pin)throw Error('P1585 pmap modified base '+hash(restored));
 console.log('P1585 pmap overlay already exact');process.exit(0);
}
if(hash(s)!==pin)throw Error('P1585 unexpected pmap source '+hash(s));
for(const [old,next] of edits){if(s.split(old).length!==2)throw Error('P1585 ambiguous anchor '+old.slice(0,70));s=s.replace(old,next);}
fs.writeFileSync(p,s);console.log('P1585 scalar WC timing installed');
