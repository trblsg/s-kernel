// Expand only the explicit expiring independent-root lease; preserve the legacy pair.
import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
const base=path.join(process.argv[2]||'.','bsd/miscfs/apfs');
const file=path.join(base,'apfs_vnops.c'),header=path.join(base,'apfs.h');
let s=fs.readFileSync(file,'utf8').replace(/\r\n/g,'\n'),h=fs.readFileSync(header,'utf8').replace(/\r\n/g,'\n');
if(s.includes('p15371_apfs_lease')){
    assert(h.includes('an_p15371_slot'));
    const old='SYSCTL_PROC(_kern_hakios,OID_AUTO,p15371_apfs_lease,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED,NULL';
    const fixed=old.replace('CTLFLAG_LOCKED,NULL','CTLFLAG_LOCKED|CTLFLAG_KERN,NULL');
    if(s.includes(old)){assert.equal(s.split(old).length,2);s=s.replace(old,fixed);fs.writeFileSync(file,s);}
    assert.equal(s.split(fixed).length,2);
    console.log('P15371 APFS roots already applied (USB ABI checked)');process.exit(0);
}
function rep(a,b){assert.equal(s.split(a).length,2,a.slice(0,100));s=s.replace(a,b);}
const field='    uint64_t an_p1529_gen,an_p1529_root,an_p1529_xid,an_p1529_integrity; /* am_lock, vnode lifetime */';
assert.equal(h.split(field).length,2);h=h.replace(field,field+'\n    unsigned an_p15371_slot; /* qualified slot, same am_lock and generation */');
rep("static unsigned p1534_apfs_slots;","static unsigned p1534_apfs_slots;\nstatic unsigned p15371_independent;\nstatic uint64_t p15371_root_hits[4];");
rep("    os_atomic_store(&p1534_apfs_deadline,0,release);\n    os_atomic_store(&p1534_apfs_slots,0,release);","    os_atomic_store(&p1534_apfs_deadline,0,release);\n    os_atomic_store(&p1534_apfs_slots,0,release);\n    os_atomic_store(&p15371_independent,0,release);");
rep("static int p1534_apfs_lease_sysctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){","static int p1534_apfs_lease_sysctl(__unused struct sysctl_oid *o,__unused void *a,int b,struct sysctl_req *req){");
rep("    os_atomic_store(&p1534_apfs_slots,0,release);\n    os_atomic_inc(&p1525_policy_gen,acq_rel);","    os_atomic_store(&p1534_apfs_slots,0,release);\n    os_atomic_store(&p15371_independent,b==1?1u:0u,release);\n    os_atomic_inc(&p1525_policy_gen,acq_rel);");
rep("static int p1534_apfs_lease_stats(","SYSCTL_PROC(_kern_hakios,OID_AUTO,p15371_apfs_lease,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,1,p1534_apfs_lease_sysctl,\"I\",\"Independent fixed RO root lease 120/300 seconds\");\nstatic int p1534_apfs_lease_stats(");
rep("mode==3 && slots==3 && until>now","mode==3 && (os_atomic_load(&p15371_independent,acquire)?slots!=0:slots==3) && until>now");
rep("    if(os_atomic_load(&p1534_apfs_deadline,acquire) && os_atomic_load(&p1534_apfs_slots,acquire)!=3)return false;","    if(os_atomic_load(&p1534_apfs_deadline,acquire)){\n        unsigned slots=os_atomic_load(&p1534_apfs_slots,acquire);\n        if(os_atomic_load(&p15371_independent,acquire)){\n            if(an->an_p15371_slot>=4 || !(slots&(1u<<an->an_p15371_slot)))return false;\n        }else if(slots!=3)return false;\n    }");
rep("static const char *const paths[]={\"/System/Library/Frameworks\",\"/System/Library/PrivateFrameworks\"};","static const char *const paths[]={\"/System/Library/Frameworks\",\"/System/Library/PrivateFrameworks\",\"/System/Library\",\"/usr/lib\"};");
rep("if(req->newptr || slot<0 || slot>=2)return EINVAL;","if(req->newptr || slot<0 || slot>=4)return EINVAL;");
rep("    if(os_atomic_load(&p1523_apfs_cursor_opt,acquire)!=3 || !p1534_apfs_live()){","    if(os_atomic_load(&p1523_apfs_cursor_opt,acquire)!=3 || !p1534_apfs_live() ||\n       (slot>=2 && !os_atomic_load(&p15371_independent,acquire))){");
rep("an->an_p1529_gen=gen;approved=1;","an->an_p15371_slot=(unsigned)slot;an->an_p1529_gen=gen;approved=1;");
rep("static int p1529_apfs_stats(","SYSCTL_PROC(_kern_hakios,OID_AUTO,p15371_apfs_qual2,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,2,p1529_apfs_qual,\"A\",\"Fixed System/Library qualification, independent lease only\");\nSYSCTL_PROC(_kern_hakios,OID_AUTO,p15371_apfs_qual3,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,3,p1529_apfs_qual,\"A\",\"Fixed usr/lib qualification, independent lease only\");\nstatic int p15371_apfs_stats(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){\n    if(req->newptr)return EPERM;\n    char out[256];snprintf(out,sizeof(out),\"version=1 independent=%u slots=%u gen=%llu hits0=%llu hits1=%llu hits2=%llu hits3=%llu scope=normal_cursor_reuse\",\n        os_atomic_load(&p15371_independent,acquire),os_atomic_load(&p1534_apfs_slots,acquire),\n        (unsigned long long)os_atomic_load(&p1525_policy_gen,acquire),\n        (unsigned long long)os_atomic_load(&p15371_root_hits[0],relaxed),(unsigned long long)os_atomic_load(&p15371_root_hits[1],relaxed),\n        (unsigned long long)os_atomic_load(&p15371_root_hits[2],relaxed),(unsigned long long)os_atomic_load(&p15371_root_hits[3],relaxed));\n    return SYSCTL_OUT(req,out,strlen(out)+1);\n}\nSYSCTL_PROC(_kern_hakios,OID_AUTO,p15371_apfs_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p15371_apfs_stats,\"A\",\"Per-root actual normal reuse counters\");\nstatic int p1529_apfs_stats(");
rep("}else os_atomic_inc(&p1529_normal_hits,relaxed);","}else {\n                            os_atomic_inc(&p1529_normal_hits,relaxed);\n                            if(os_atomic_load(&p15371_independent,acquire) && an->an_p15371_slot<4)os_atomic_inc(&p15371_root_hits[an->an_p15371_slot],relaxed);\n                        }");
fs.writeFileSync(file,s);fs.writeFileSync(header,h);
console.log('P15371 independent fixed RO root lease overlay applied');
