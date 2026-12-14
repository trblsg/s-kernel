const fs=require('fs'),assert=require('assert'),path=require('path');
const r=p=>fs.readFileSync(path.join(__dirname,'../..',p),'utf8');
const e=r('userland/src/eagl.c'),m=r('drivers/gpu/mali/hakios.mali.c'),c=r('drivers/gpu/mali/hakios.mali.cpp'),d=r('tools/mesa/hakios-drm/hakios.drm.c'),p=r('drivers/display/panel/hakios.s6e3ha8.c');
for(const s of ['p11_shadow_capture(e,image,base)','memcmp(base,image->p11_shadow,size)==0','p11_shadow_bytes==size','image->p11_hash_pending_upload','p12711-freshness-retire:','kern.hakios.p12711_hash_policy','g21_diag_on = p1279_gl_on','p11_sampling_retired'])assert(e.includes(s),s);
for(const s of ['p11_wrapped_reject','hakios_mali_unmap_checked(b->address,b->size)','bool safe75=hakios_mali_reclaim_safe(b->last_seq);','bool disposed75=safe75 && p11_dispose(b,try83?&busy83:nullptr);','b->generation==generations[i]','if(flushSurface(clean[k]))MiniIOSurfaceCleaned','ro_live=0','deferred_owner'])assert(c.includes(s),s);
for(const s of ['p12711_hash_policy','p11_hash_policy=0','v==0?0:(v==1?ENOTSUP:EINVAL)','p11_dma_uncertain','HakiosMaliReap(); /* after releasing queue and job locks */','asok81=as0_update(pt_transtab,pt_transcfg())','if(on && !asok81)','hakios_p12711_pilot_claim(1)'])assert(m.includes(s),s);
assert(p.includes('hakios_p12711_pilot_claim(2)'));
assert(d.includes('p12711-describe:')&&d.includes('p11_raw_ioreturn=(uint32_t)result'));
console.log('Rev11 source integration contracts: PASS (not native compile or runtime proof)');
