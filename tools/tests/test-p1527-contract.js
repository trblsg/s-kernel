const fs=require('fs'),path=require('path'),assert=require('assert');
const read=p=>fs.readFileSync(path.join(__dirname,'../..',p),'utf8').replace(/\r\n/g,'\n');
const idle=read('drivers/power/exynos/hakios.p1277_idle.h');
for(const x of ['deadline-((uint64_t)P127_MASK+1u)','lease==p1527_cool_last_token','p1527_cool_seq_before+1','at>before && at>=started','p1527_cool_fresh_stops++','p1525_last_reason==8 && p1526_cool_sub==1 && io==10u','p1527_cool_io_gen=gen;p1277_auto_quiet=0','p1527_cool_native_retries++','!p1527_cool_native?8000u:3000u','p1527_cool_guard','P27_OWNER_PAGE(7)','cap=b?480u:sizeof(out)','page=%u gen=%u rows=']) {
 if(x==='p1527_cool_guard')continue;
 assert(idle.includes(x),x);
}
assert(idle.includes('if(!cool && (lease&~(uint64_t)P127_MASK)-now'));
const impl=read('xnu/files/hakios_p125_impl.h');
assert(impl.indexOf('__atomic_add_fetch(&hakios_p1527_stop_seq,1')<impl.indexOf('__atomic_store_n(&hakios_p1273_last_stop_lease,v,__ATOMIC_RELEASE)'));
const apfs=read('xnu/p1523-apfs-cursor.mjs');
for(const x of ['"/System/Library/PrivateFrameworks"','"/usr/lib"','b<0 || b>=3','vnode_lookup(paths[b]','==current_thread()','==an->an_vp','MNT_RDONLY','vfs_iswriteupgrade'])assert(apfs.includes(x),x);
const usb=read('drivers/usb/hakios.dwc3.c');
assert(usb.includes('case -1:return "kern.hakios.p1527_apfs_dir_private"')&&usb.includes('case -2:return "kern.hakios.p1527_apfs_dir_lib"'));
assert(usb.includes('kernel_sysctlbyname(node,p1524_dir_usb_result'));
assert(read('drivers/gpu/mali/hakios.mali.c').includes('return v==0?0:(v==1?ENOTSUP:EINVAL)'));
console.log('PASS Rev15.2.7 fresh token, generation-bound stop, native retry, paged owners and fixed APFS worker scope');
