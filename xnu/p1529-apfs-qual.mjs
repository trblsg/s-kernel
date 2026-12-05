// Extend the pinned P1523 overlay with a bounded two-stream A/B/A qualification.
import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
const base=path.join(process.argv[2]||'.','bsd/miscfs/apfs');
const files=['apfs.h','apfs_vnops.c'];
const src=Object.fromEntries(files.map(f=>[f,fs.readFileSync(path.join(base,f),'utf8').replace(/\r\n/g,'\n')]));
const vfs=fs.readFileSync(path.join(base,'apfs_vfsops.c'),'utf8');
assert(/if \(vfs_isupdate\(mp\)\)\s*\{[\s\S]{0,160}return vfs_iswriteupgrade\(mp\) \? EROFS : 0;/.test(vfs));
assert(vfs.includes('vfs_setflags(mp, MNT_RDONLY | MNT_LOCAL)'));
assert(vfs.includes('kalloc_type(struct apfs_node, Z_WAITOK | Z_ZERO)'));
function rep(f,a,b){assert.equal(src[f].split(a).length,2,f+': '+a.slice(0,90));src[f]=src[f].replace(a,b);}
if(src['apfs_vnops.c'].includes('p1529_apfs_qual0')){
  assert(src['apfs.h'].includes('an_p1529_gen'));console.log('P1529 APFS qualification already applied');process.exit(0);
}
rep('apfs.h','    struct p1523_apfs_cursor *an_p1523_cursor; /* am_lock; allocated only for eligible directories */',
    '    struct p1523_apfs_cursor *an_p1523_cursor; /* am_lock; allocated only for eligible directories */\n    uint64_t an_p1529_gen,an_p1529_root,an_p1529_xid,an_p1529_integrity; /* am_lock, vnode lifetime */');
rep('apfs_vnops.c','static vnode_t p1525_probe_vp;',`static vnode_t p1525_probe_vp;
static unsigned p1529_probe_trial; /* 0 ordinary, 1 stock, 2 candidate */
static uint64_t p1529_checks,p1529_approved,p1529_rejected,p1529_probe_hits,p1529_normal_hits;`);
rep('apfs_vnops.c',`    if(v<0 || v>2)return EINVAL;
    if(__atomic_load_n(&p1525_probe_thread,__ATOMIC_ACQUIRE))return EBUSY;
    os_atomic_inc(&p1525_policy_gen,acq_rel);
    os_atomic_store(&p1523_apfs_cursor_opt,(unsigned)v,release);return 0;`,`    if(v<0 || v>3)return EINVAL;
    /* Serialize policy changes and probe lifetimes with the same slot. */
    thread_t expect=NULL,self=current_thread();
    if(!__atomic_compare_exchange_n(&p1525_probe_thread,&expect,self,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))return EBUSY;
    os_atomic_store(&p1523_apfs_cursor_opt,0,release);
    os_atomic_inc(&p1525_policy_gen,acq_rel);
    os_atomic_store(&p1523_apfs_cursor_opt,(unsigned)v,release);
    __atomic_store_n(&p1525_probe_thread,NULL,__ATOMIC_RELEASE);return 0;`);
rep('apfs_vnops.c','"RO readdir resume: 1 sealed, 2 unsealed fixed probe only"','"RO readdir resume: 1 sealed, 2 fixed probe, 3 qualified root directories"');
rep('apfs_vnops.c',`    /* Unsealed mode is confined to one fixed directory, one thread,
     * one traversal. Never publish the cursor for normal VFS consumers. */
    return opt==2 && __atomic_load_n(&p1525_probe_thread,__ATOMIC_ACQUIRE)==current_thread() &&
        __atomic_load_n(&p1525_probe_vp,__ATOMIC_ACQUIRE)==an->an_vp;`,`    bool probe=__atomic_load_n(&p1525_probe_thread,__ATOMIC_ACQUIRE)==current_thread() &&
        __atomic_load_n(&p1525_probe_vp,__ATOMIC_ACQUIRE)==an->an_vp;
    if(opt==2)return probe;
    if(opt!=3 || !(vfs_flags(am->am_mp)&MNT_ROOTFS))return false;
    unsigned trial=os_atomic_load(&p1529_probe_trial,acquire);
    if(probe && trial)return trial==2;
    uint64_t gen=os_atomic_load(&p1525_policy_gen,acquire);
    return gen && an->an_p1529_gen==gen && an->an_p1529_root==am->am_vol.tree.root &&
        an->an_p1529_xid==am->am_nx.xid && an->an_p1529_integrity==am->am_vol.integrity_meta_oid;`);
rep('apfs_vnops.c','sealed_only=1 unsealed_probe_only=1 calls=','sealed_only=%u unsealed_probe_only=%u calls=');
rep('apfs_vnops.c','        (unsigned long long)os_atomic_load(&p1524_apfs_calls,relaxed),','        os_atomic_load(&p1523_apfs_cursor_opt,acquire)!=3?1u:0u,os_atomic_load(&p1523_apfs_cursor_opt,acquire)!=3?1u:0u,\n        (unsigned long long)os_atomic_load(&p1524_apfs_calls,relaxed),');
rep('apfs_vnops.c','struct apfs_rd_ctx {',`/* Fixed paths only, two independent offsets, two calls per stream before
 * switching streams; alternating 512/1024-byte buffers, all A/B/A legs equal.
 * The root filesystem implementation refuses write upgrades. Raw external
 * modification is not supported. No arbitrary vnode or mount authorization. */
struct p1529_walk {uint64_t hash,bytes;off_t off;unsigned calls,entries;int eof;};
static int p1529_apfs_pair(vnode_t vp,vfs_context_t ctx,struct p1529_walk w[2]){
    for(unsigned j=0;j<2;j++)w[j]=(struct p1529_walk){.hash=0xcbf29ce484222325ULL};
    for(unsigned step=0;step<128 && (!w[0].eof || !w[1].eof);step++){
        for(unsigned j=0;j<2;j++)for(unsigned k=0;k<2 && !w[j].eof;k++){
            struct p1529_walk *s=&w[j];
            uint8_t buf[1024]={0};unsigned cap=((s->calls+j)&1u)?512u:1024u;
            uio_t uio=uio_create(1,s->off,UIO_SYSSPACE,UIO_READ);
            if(!uio)return ENOMEM;
            int error=uio_addiov(uio,(user_addr_t)(uintptr_t)buf,cap),n=0;
            if(!error){s->calls++;error=VNOP_READDIR(vp,uio,0,&s->eof,&n,ctx);}
            user_ssize_t resid=uio_resid(uio);off_t next=uio_offset(uio);
            uio_free(uio);
            if(error)return error;
            if(resid<0 || resid>(user_ssize_t)cap || n<0 || next<s->off)return EIO;
            unsigned got=cap-(unsigned)resid;
            if(!s->eof && (!got || next==s->off))return EIO;
            for(unsigned i=0;i<got;i++){s->hash^=buf[i];s->hash*=1099511628211ULL;}
            s->hash^=(uint64_t)next;s->hash*=1099511628211ULL;
            s->bytes+=got;s->entries+=(unsigned)n;s->off=next;
        }
    }
    return w[0].eof && w[1].eof?0:EAGAIN;
}
static bool p1529_apfs_same(const struct p1529_walk *a,const struct p1529_walk *b){
    return a->eof && b->eof && a->hash==b->hash && a->bytes==b->bytes &&
        a->off==b->off && a->calls==b->calls && a->entries==b->entries;
}
static int p1529_apfs_qual(__unused struct sysctl_oid *o,__unused void *a,int slot,struct sysctl_req *req){
    static const char *const paths[]={"/System/Library/Frameworks","/System/Library/PrivateFrameworks"};
    if(req->newptr || slot<0 || slot>=2)return EINVAL;
    thread_t expect=NULL,self=current_thread();
    if(!__atomic_compare_exchange_n(&p1525_probe_thread,&expect,self,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))return EBUSY;
    if(os_atomic_load(&p1523_apfs_cursor_opt,acquire)!=3){
        __atomic_store_n(&p1525_probe_thread,NULL,__ATOMIC_RELEASE);return EPERM;
    }
    os_atomic_inc(&p1529_checks,relaxed);
    vfs_context_t ctx=vfs_context_kernel();vnode_t vp=NULL;
    struct p1529_walk first[2]={{0}},candidate[2]={{0}},last[2]={{0}};
    uint64_t gen=os_atomic_load(&p1525_policy_gen,acquire),root=0,xid=0,integrity=0,hits=0;
    unsigned approved=0;
    int error=vnode_lookup(paths[slot],0,&vp,ctx);
    if(!error){
        mount_t mp=vnode_mount(vp);
        if(!vnode_isdir(vp) || (vfs_flags(mp)&(MNT_RDONLY|MNT_ROOTFS))!=(MNT_RDONLY|MNT_ROOTFS) ||
           strcmp(vfs_statfs(mp)->f_fstypename,"apfs"))error=ENOTSUP;
        else{
            struct apfs_node *an=APFS_VP(vp);
            struct apfs_mount *am=an->an_mount;
            apfs_lock(am);
            an->an_p1529_gen=0;p1523_apfs_cursor_free(an);
            root=am->am_vol.tree.root;xid=am->am_nx.xid;integrity=am->am_vol.integrity_meta_oid;
            apfs_unlock(am);
            __atomic_store_n(&p1525_probe_vp,vp,__ATOMIC_RELEASE);
            os_atomic_store(&p1529_probe_trial,1,release);
            error=p1529_apfs_pair(vp,ctx,first);
            if(!error && (first[0].entries<128 || first[1].entries<128))error=ENOTSUP;
            if(!error){
                hits=os_atomic_load(&p1529_probe_hits,relaxed);
                os_atomic_store(&p1529_probe_trial,2,release);
                error=p1529_apfs_pair(vp,ctx,candidate);
                hits=os_atomic_load(&p1529_probe_hits,relaxed)-hits;
            }
            if(!error){
                os_atomic_store(&p1529_probe_trial,1,release);
                error=p1529_apfs_pair(vp,ctx,last);
            }
            apfs_lock(am);
            p1523_apfs_cursor_free(an);
            if(!error && (!hits || !p1529_apfs_same(&first[0],&candidate[0]) ||
               !p1529_apfs_same(&first[1],&candidate[1]) ||
               !p1529_apfs_same(&first[0],&last[0]) || !p1529_apfs_same(&first[1],&last[1]) ||
               gen!=os_atomic_load(&p1525_policy_gen,acquire) ||
               os_atomic_load(&p1523_apfs_cursor_opt,acquire)!=3 ||
               root!=am->am_vol.tree.root || xid!=am->am_nx.xid || integrity!=am->am_vol.integrity_meta_oid ||
               (vfs_flags(mp)&(MNT_RDONLY|MNT_ROOTFS))!=(MNT_RDONLY|MNT_ROOTFS)))error=EIO;
            if(!error){
                an->an_p1529_root=root;an->an_p1529_xid=xid;an->an_p1529_integrity=integrity;
                an->an_p1529_gen=gen;approved=1;
            }
            apfs_unlock(am);
            os_atomic_store(&p1529_probe_trial,0,release);
            __atomic_store_n(&p1525_probe_vp,NULL,__ATOMIC_RELEASE);
        }
        vnode_put(vp);
    }
    if(approved)os_atomic_inc(&p1529_approved,relaxed);
    else os_atomic_inc(&p1529_rejected,relaxed);
    __atomic_store_n(&p1525_probe_thread,NULL,__ATOMIC_RELEASE);
    char out[240];
    snprintf(out,sizeof(out),"version=1 slot=%d error=%d approved=%u streams=2 legs=3 entries=%u probe_hits=%llu gen=%llu hash0=%016llx hash1=%016llx",
        slot,error,approved,first[0].entries,(unsigned long long)hits,(unsigned long long)gen,
        (unsigned long long)first[0].hash,(unsigned long long)first[1].hash);
    return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1529_apfs_qual0,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1529_apfs_qual,"A","Fixed root Frameworks two-stream A/B/A qualification");
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1529_apfs_qual1,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,1,p1529_apfs_qual,"A","Fixed root PrivateFrameworks two-stream A/B/A qualification");
static int p1529_apfs_stats(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    char out[200];snprintf(out,sizeof(out),"version=1 gen=%llu checks=%llu approved=%llu rejected=%llu probe_hits=%llu normal_hits=%llu",
        (unsigned long long)os_atomic_load(&p1525_policy_gen,acquire),
        (unsigned long long)os_atomic_load(&p1529_checks,relaxed),
        (unsigned long long)os_atomic_load(&p1529_approved,relaxed),
        (unsigned long long)os_atomic_load(&p1529_rejected,relaxed),
        (unsigned long long)os_atomic_load(&p1529_probe_hits,relaxed),
        (unsigned long long)os_atomic_load(&p1529_normal_hits,relaxed));
    return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1529_apfs_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1529_apfs_stats,"A","Root cursor qualification and normal reuse witnesses");
struct apfs_rd_ctx {`);
rep('apfs_vnops.c','                    os_atomic_inc(&p1523_apfs_hits,relaxed);',`                    os_atomic_inc(&p1523_apfs_hits,relaxed);
                    if(os_atomic_load(&p1523_apfs_cursor_opt,acquire)==3){
                        if(__atomic_load_n(&p1525_probe_thread,__ATOMIC_ACQUIRE)==current_thread()){
                            if(os_atomic_load(&p1529_probe_trial,acquire)==2)os_atomic_inc(&p1529_probe_hits,relaxed);
                        }else os_atomic_inc(&p1529_normal_hits,relaxed);
                    }`);
for(const f of files)fs.writeFileSync(path.join(base,f),src[f]);
console.log('P1529 bounded fixed root directory qualification overlay applied');
