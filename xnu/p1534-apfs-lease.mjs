// Optional expiring use of the already-qualified fixed RO roots.
import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
const file=path.join(process.argv[2]||'.','bsd/miscfs/apfs/apfs_vnops.c');
let s=fs.readFileSync(file,'utf8').replace(/\r\n/g,'\n');
if(s.includes('p1534_apfs_lease_sysctl')){
    assert(s.includes('p1534_apfs_live()')&&s.includes('p1534_apfs_slots'));
    // Upgrade cached/pre-existing overlay too; only the host-facing lease.
    const old='SYSCTL_PROC(_kern_hakios,OID_AUTO,p1534_apfs_lease,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED,NULL';
    const fixed=old.replace('CTLFLAG_LOCKED,NULL','CTLFLAG_LOCKED|CTLFLAG_KERN,NULL');
    if(s.includes(old)){assert.equal(s.split(old).length,2);s=s.replace(old,fixed);fs.writeFileSync(file,s);}
    assert.equal(s.split(fixed).length,2);
    console.log('P1534 APFS lease already applied (USB ABI checked)');process.exit(0);
}
function rep(a,b){assert.equal(s.split(a).length,2,a.slice(0,100));s=s.replace(a,b);}
rep('static unsigned p1529_probe_trial; /* 0 ordinary, 1 stock, 2 candidate */',`static unsigned p1529_probe_trial; /* 0 ordinary, 1 stock, 2 candidate */
static uint64_t p1534_apfs_deadline;
static unsigned p1534_apfs_slots;
static bool p1534_apfs_live(void){
    uint64_t until=os_atomic_load(&p1534_apfs_deadline,acquire);
    return !until || mach_absolute_time()<until;
}`);
rep('    os_atomic_store(&p1523_apfs_cursor_opt,0,release);\n    os_atomic_inc(&p1525_policy_gen,acq_rel);',`    os_atomic_store(&p1523_apfs_cursor_opt,0,release);
    os_atomic_store(&p1534_apfs_deadline,0,release);
    os_atomic_store(&p1534_apfs_slots,0,release);
    os_atomic_inc(&p1525_policy_gen,acq_rel);`);
rep('static bool p1523_apfs_eligible(struct apfs_mount *am,struct apfs_node *an){',`/* Opt-in, time-limited use; even lost host/serial falls back on expiry.
 * Existing mode 3 qualification remains available for legacy A/B/A. */
static int p1534_apfs_lease_sysctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    int v=0,e=sysctl_io_number(req,v,sizeof(v),&v,NULL);
    if(e || !req->newptr)return e;
    if(v!=120 && v!=300)return EINVAL;
    thread_t expect=NULL,self=current_thread();
    if(!__atomic_compare_exchange_n(&p1525_probe_thread,&expect,self,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))return EBUSY;
    if(os_atomic_load(&p1523_apfs_cursor_opt,acquire)){
        __atomic_store_n(&p1525_probe_thread,NULL,__ATOMIC_RELEASE);return EBUSY;
    }
    uint64_t span=0;nanoseconds_to_absolutetime((uint64_t)v*NSEC_PER_SEC,&span);
    os_atomic_store(&p1534_apfs_slots,0,release);
    os_atomic_inc(&p1525_policy_gen,acq_rel);
    os_atomic_store(&p1534_apfs_deadline,mach_absolute_time()+span,release);
    os_atomic_store(&p1523_apfs_cursor_opt,3,release);
    __atomic_store_n(&p1525_probe_thread,NULL,__ATOMIC_RELEASE);
    return 0;
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1534_apfs_lease,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1534_apfs_lease_sysctl,"I","120/300s fixed-root mode3 lease; qualify both on current boot");
static int p1534_apfs_lease_stats(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    uint64_t until=os_atomic_load(&p1534_apfs_deadline,acquire),now=mach_absolute_time(),ns=0;
    unsigned mode=os_atomic_load(&p1523_apfs_cursor_opt,acquire),slots=os_atomic_load(&p1534_apfs_slots,acquire);
    if(until>now)absolutetime_to_nanoseconds(until-now,&ns);
    char out[240];snprintf(out,sizeof(out),"version=1 mode=%u slots=%u active=%u remaining_ms=%llu deadline=%llu gen=%llu scope=fixed_root_only",
        mode,slots,(unsigned)(mode==3 && slots==3 && until>now),(unsigned long long)(ns/NSEC_PER_MSEC),(unsigned long long)until,(unsigned long long)os_atomic_load(&p1525_policy_gen,acquire));
    return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1534_apfs_lease_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1534_apfs_lease_stats,"A","Expiring fixed-root authority; expiry denies new cursor reuse");
static bool p1523_apfs_eligible(struct apfs_mount *am,struct apfs_node *an){`);
rep('if(opt!=3 || !(vfs_flags(am->am_mp)&MNT_ROOTFS))return false;', 'if(opt!=3 || !(vfs_flags(am->am_mp)&MNT_ROOTFS) || !p1534_apfs_live())return false;');
rep('    if(probe && trial)return trial==2;\n    uint64_t gen=', '    if(probe && trial)return trial==2;\n    if(os_atomic_load(&p1534_apfs_deadline,acquire) && os_atomic_load(&p1534_apfs_slots,acquire)!=3)return false;\n    uint64_t gen=');
rep('    if(os_atomic_load(&p1523_apfs_cursor_opt,acquire)!=3){','    if(os_atomic_load(&p1523_apfs_cursor_opt,acquire)!=3 || !p1534_apfs_live()){');
rep('    os_atomic_inc(&p1529_checks,relaxed);','    os_atomic_store(&p1534_apfs_slots,os_atomic_load(&p1534_apfs_slots,acquire)&~(1u<<slot),release);\n    os_atomic_inc(&p1529_checks,relaxed);');
rep('               os_atomic_load(&p1523_apfs_cursor_opt,acquire)!=3 ||','               os_atomic_load(&p1523_apfs_cursor_opt,acquire)!=3 || !p1534_apfs_live() ||');
rep('    if(approved)os_atomic_inc(&p1529_approved,relaxed);','    if(approved){os_atomic_inc(&p1529_approved,relaxed);os_atomic_store(&p1534_apfs_slots,os_atomic_load(&p1534_apfs_slots,acquire)|(1u<<slot),release);}');
fs.writeFileSync(file,s);console.log('P1534 bounded current-generation fixed-root lease overlay applied');
