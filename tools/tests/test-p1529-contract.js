const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path');
const r=p=>fs.readFileSync(path.resolve(__dirname,'../..',p),'utf8');
const c=r('drivers/power/exynos/hakios.exynos_cpufreq.c'),i=r('drivers/power/exynos/hakios.p1277_idle.h'),v=r('userland/src/var_sync.c'),a=r('xnu/p1529-apfs-qual.mjs'),s=r('userland/src/p1529_ufs_verify.c'),t=r('drivers/power/hakios.thermal_provider.c');
for(const k of ['p1529_var_budget=p1529_var_opt?2u:0u','p1529_var_budget--','p1529_var_flush_hint','p1529_var_stats','planned_not_io_guard'])assert(c.includes(k),k);
for(const k of ['p1529_var_token!=lease','p1529_var_seq+1','p1527_fresh_stop','p1529_var_restores++'])assert(i.includes(k),k);
assert(v.includes('!terminating && every==5 && !requested && display==0'));
assert(v.indexOf('p1529_var_flush_hint')<v.indexOf('sync();'));
assert(v.includes('fcntl(fd,F_FULLFSYNC)==0'));
for(const k of ['MNT_RDONLY|MNT_ROOTFS','an->an_p1529_gen==gen','p1529_apfs_same(&first[0],&candidate[0])','p1529_apfs_same(&first[1],&last[1])','!hits','an->an_p1529_gen=gen','p1529_normal_hits'])assert(a.includes(k),k);
assert(s.includes('/private/var/tmp/p1529-ufs.'));
// Darwin unistd.h already declares getmode(const void *, mode_t).
assert(!/\bgetmode\s*\(/.test(s),'scratch verifier must not collide with BSD getmode');
assert.equal((s.match(/\bp1529_get_irq_mode\s*\(/g)||[]).length,4);
assert(s.includes('static int p1529_get_irq_mode(void)'));
assert(s.includes('F_FULLFSYNC') && s.includes('F_NOCACHE') && s.includes('memcmp'));
assert(t.includes('p1529_revision') && t.includes('p1529_wake_name'));
console.log('PASS P1529 planned stop, root cursor authority, scratch verifier and wake attribution source contracts');
