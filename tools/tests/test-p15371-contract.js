const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path');
const r=p=>fs.readFileSync(path.resolve(__dirname,'../..',p),'utf8').replace(/\r\n/g,'\n');
const a=r('xnu/p15371-apfs-roots.mjs'),m=r('userland/src/metalvk/NativeBridgeMetalFrontend.mm'),w=r('drivers/wifi/hakios.sta.c'),ap=r('drivers/wifi/hakios.apple80211.c'),u=r('drivers/storage/ufs/hakios.ufs.c'),h=r('drivers/storage/ufs/hakios.ufshc.c');
for(const k of ['an_p15371_slot','p15371_independent','/System/Library','/usr/lib','p15371_apfs_qual2','p15371_apfs_qual3','p15371_root_hits','slots&(1u<<an->an_p15371_slot)','else if(slots!=3)'])assert(a.includes(k),k);
assert(r('xnu/fork.sh').includes('p15371-apfs-roots.mjs'));
assert(r('drivers/usb/hakios.dwc3.c').includes('i>=-6')&&r('drivers/usb/hakios.dwc3.c').includes('p15371_apfs_qual3'));
for(const k of ['p15371_cost_target','p15371_poster_target','p15371_render_entries[8]','entry.vertex==v && entry.fragment==f','a.vertex==b.vertex && a.fragment==b.fragment','memcmp(a.colors,b.colors','memcmp(a.attributes,b.attributes','memcmp(a.layouts,b.layouts','enabled && !options && !reflection && archives.empty()','state.p15371_owner=owner','if(!_p15371_owner)nmb_render_pipeline_release','p15371_cache_hits.fetch_add(1)+1'])assert(m.includes(k),k);
assert(m.includes('static void p141_watchDrawables(){\n if(!p141_target())return;'));
assert(m.indexOf('p15371_cache_hits.fetch_add(1)+1;gTimePipeline.add')<m.lastIndexOf('nmb_render_pipeline_new_with_options(gDevice,p,&creation)'));
for(const k of ['p15371_published_serial!=p1532_serial','p15371_published_epoch!=p1531_scan_epoch','ns>3ULL*NSEC_PER_SEC','heard[i].age_ms>5000u-age','heard[i].age_ms+=age','p15371_published_serial=0; /* exactly one replay per real scan */','key.n==p1533_effective_n','memcmp(key.freq,p1533_effective_freq','p15371_pending_saved++','p15371_replay_cancelled++','if(emit)hakios_apple80211_event(HAKIOS_STA_SCAN_DONE,0)'])assert(w.includes(k),k);
assert(w.indexOf('ops->heard(heard_one, NULL);')<w.indexOf('p15371_published_scan=scan;'));
assert(ap.includes('(asked->name_count?4u:0u) | (asked->flags?8u:0u)')&&ap.includes('(what->frequency_count!=asked->channel_count?2048u:0u)')&&ap.includes('bool strict=reject==0;'));
assert(u.includes('p15371_irq_begin=mach_absolute_time();hakios_p15371_irq_sample(p15371_irq_a)')&&u.includes('hakios_p15371_irq_sample(p15371_irq_z);p15371_irq_end=mach_absolute_time()'));
assert(h.includes('out[1]=p152_us(os_atomic_load(&p152_spin_ticks,relaxed))'));
// USB shell kernel_sysctlbyname requires CTLFLAG_KERN; symbol existence alone is insufficient.
const floor=r('drivers/power/exynos/hakios.p1533_floor.h'),gpu=r('drivers/gpu/mali/hakios.mali_lab.h'),thermal=r('drivers/power/hakios.thermal_provider.c'),lease=r('xnu/p1534-apfs-lease.mjs'),acpm=r('drivers/soc/exynos/hakios.exynos_acpm.c');
const hostNodes=[
 [u,'p1537_irq_boot_stats','RD','STRING'],[u,'p15371_irq_boot_window','RD','STRING'],
 [floor,'p1537_adaptive','RW','INT'],[floor,'p1537_adaptive_stats','RD','STRING'],
 [gpu,'p1537_gpu','RW','INT'],[gpu,'p1537_gpu_stats','RD','STRING'],
 [thermal,'p15371_poster','RW','INT'],[thermal,'p15371_revision','RD','INT'],
 [lease,'p1534_apfs_lease','RW','INT'],[lease,'p1534_apfs_lease_stats','RD','STRING'],
 [a,'p15371_apfs_lease','RW','INT'],[a,'p15371_apfs_stats','RD','STRING'],
 [a,'p15371_apfs_qual2','RD','STRING'],[a,'p15371_apfs_qual3','RD','STRING'],
 [w,'p15371_wifi_reuse','RW','INT'],[w,'p15371_wifi_stats','RD','STRING'],
 [acpm,'p1537_acpm_stats','RD','STRING'],[h,'p1522_ufs_irq','RW','INT']
];
for(const [src,name,access,type] of hostNodes)
 assert(src.includes('SYSCTL_PROC(_kern_hakios,OID_AUTO,'+name+',CTLTYPE_'+type+'|CTLFLAG_'+access+'|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL'),name+' USB ABI');
for(const name of ['p1534_flush_pending','p1534_flush_done','p1536_write_claim','p1536_write_finish']){
 const line=floor.split('\n').find(l=>l.includes('SYSCTL_PROC(_kern_hakios,OID_AUTO,'+name+','));
 assert(line && !line.includes('CTLFLAG_KERN'),name+' must remain worker-only');
}
console.log('PASS P15371 independent roots, exact scoped pipeline cache, latest-only scan replay, boot IRQ bracket and USB ABI');
