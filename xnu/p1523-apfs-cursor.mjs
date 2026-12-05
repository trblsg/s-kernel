// Exact 16.5 APFS source overlay; retain byte offsets and legacy wrapper.
// A resume cursor contains block addresses/indices, never cache data pointers.
import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
const root=process.argv[2]||'.';
const base=path.join(root,'bsd/miscfs/apfs');
const files=['apfs.h','apfs_lib.h','apfs_lib.c','apfs_vnops.c'];
// Require the exact RO mount contract before offering the unsealed probe.
const vfsops=fs.readFileSync(path.join(base,'apfs_vfsops.c'),'utf8');
assert(/if \(vfs_isupdate\(mp\)\)\s*\{[\s\S]{0,160}return vfs_iswriteupgrade\(mp\) \? EROFS : 0;/.test(vfsops));
assert(vfsops.includes('vfs_setflags(mp, MNT_RDONLY | MNT_LOCAL)'));
const src=Object.fromEntries(files.map(f=>[f,fs.readFileSync(path.join(base,f),'utf8').replace(/\r\n/g,'\n')]));
function rep(f,a,b){assert.equal(src[f].split(a).length,2,f+': anchor '+a.slice(0,90));src[f]=src[f].replace(a,b);}
if(src['apfs_vnops.c'].includes('p1523_apfs_cursor_sysctl')){
  assert(src['apfs_lib.c'].includes('apfs_readdir_resume(')&&src['apfs.h'].includes('an_p1523_cursor')&&src['apfs_lib.h'].includes('apfs_readdir_resume(')&&src['apfs_vnops.c'].includes('p1525_probe_thread')&&src['apfs_vnops.c'].includes('readdir_us=%llu')&&src['apfs_vnops.c'].includes('p1527_apfs_dir_private'));
  console.log('P1523 APFS cursor overlay already applied');process.exit(0);
}
rep('apfs.h','struct apfs_node {',`struct p1523_apfs_cursor {
    struct apfs_cursor cursor;
    uint64_t root,xid,integrity,policy_gen;
    off_t offset;
};
struct apfs_node {`);
rep('apfs.h','\tuint32_t           an_read_window;','\tuint32_t           an_read_window;\n    struct p1523_apfs_cursor *an_p1523_cursor; /* am_lock; allocated only for eligible directories */');
rep('apfs_lib.h','int apfs_readdir(struct apfs_vol *vol, uint64_t dir_id, apfs_dir_cb cb, void *ctx);',`int apfs_readdir(struct apfs_vol *vol, uint64_t dir_id, apfs_dir_cb cb, void *ctx);
int apfs_readdir_resume(struct apfs_vol *vol,uint64_t dir_id,apfs_dir_cb cb,void *ctx,
    struct apfs_cursor *resume,bool reuse);`);
rep('apfs_lib.c',`apfs_readdir(struct apfs_vol *vol, uint64_t dir_id, apfs_dir_cb cb, void *ctx)
{
\tstruct apfs_cursor cur;
\tstruct apfs_rec rec;
\tint error;

\terror = apfs_seek(&vol->tree, dir_id, APFS_TYPE_DIR_REC, &cur);
\tif (error) {
\t\treturn error;
\t}`,`apfs_readdir_resume(struct apfs_vol *vol,uint64_t dir_id,apfs_dir_cb cb,void *ctx,
    struct apfs_cursor *resume,bool reuse)
{
    struct apfs_cursor cur,before={0};
    struct apfs_rec rec;
    int error;
    if(reuse && resume && resume->tree==&vol->tree)cur=*resume;
    else {
        error=apfs_seek(&vol->tree,dir_id,APFS_TYPE_DIR_REC,&cur);
        if(error){if(resume)resume->tree=NULL;return error;}
    }
    if(resume)resume->tree=NULL; /* valid only when a callback stops before a record */`);
const start=src['apfs_lib.c'].indexOf('apfs_readdir_resume(struct apfs_vol *vol,');
const end=src['apfs_lib.c'].indexOf('struct lookup_ctx {',start);
assert(start>=0&&end>start);
let section=src['apfs_lib.c'].slice(start,end);
assert.equal(section.split('\t\terror = apfs_cursor_next(&cur, &rec);').length,2);
section=section.replace('\t\terror = apfs_cursor_next(&cur, &rec);','        if(resume)before=cur;\n\t\terror = apfs_cursor_next(&cur, &rec);');
assert.equal(section.split('\t\terror = cb(ctx, name, name_len, file_id, d_type);\n\t\tif (error) {\n\t\t\treturn error;').length,2);
section=section.replace('\t\terror = cb(ctx, name, name_len, file_id, d_type);\n\t\tif (error) {\n\t\t\treturn error;','\t\terror = cb(ctx, name, name_len, file_id, d_type);\n\t\tif (error) {\n            if(resume && error==EEXIST)*resume=before;\n\t\t\treturn error;');
section+=`int
apfs_readdir(struct apfs_vol *vol,uint64_t dir_id,apfs_dir_cb cb,void *ctx)
{
    return apfs_readdir_resume(vol,dir_id,cb,ctx,NULL,false);
}

`;
src['apfs_lib.c']=src['apfs_lib.c'].slice(0,start)+section+src['apfs_lib.c'].slice(end);
rep('apfs_vnops.c','#include <sys/errno.h>','#include <sys/errno.h>\n#include <sys/sysctl.h>\n#include <sys/vnode_if.h>\n#include <kern/clock.h>\n#include <mach/mach_time.h>');
rep('apfs_vnops.c','struct apfs_rd_ctx {',`/* Runtime opt-in, sealed immutable volume only. Preserve old byte cookies.
 * No shared/exclusive lock conversion, no cache pointer surviving a call. */
static unsigned p1523_apfs_cursor_opt,p1523_apfs_cursor_live;
static uint64_t p1525_policy_gen;
static thread_t p1525_probe_thread;
static vnode_t p1525_probe_vp;
static uint64_t p1523_apfs_hits,p1523_apfs_misses,p1523_apfs_saves;
static uint64_t p1524_apfs_calls,p1524_apfs_writable,p1524_apfs_unsealed;
SYSCTL_DECL(_kern_hakios);
static int p1523_apfs_cursor_sysctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    int v=(int)os_atomic_load(&p1523_apfs_cursor_opt,acquire);
    int e=sysctl_io_number(req,v,sizeof(v),&v,NULL);
    if(e || !req->newptr)return e;
    if(v<0 || v>2)return EINVAL;
    if(__atomic_load_n(&p1525_probe_thread,__ATOMIC_ACQUIRE))return EBUSY;
    os_atomic_inc(&p1525_policy_gen,acq_rel);
    os_atomic_store(&p1523_apfs_cursor_opt,(unsigned)v,release);return 0;
}
static int p1523_apfs_cursor_stats(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    char out[320];
    snprintf(out,sizeof(out),"version=2 enabled=%u live=%u hits=%llu misses=%llu saves=%llu sealed_only=1 unsealed_probe_only=1 calls=%llu writable=%llu unsealed=%llu",
        os_atomic_load(&p1523_apfs_cursor_opt,acquire),os_atomic_load(&p1523_apfs_cursor_live,relaxed),
        (unsigned long long)os_atomic_load(&p1523_apfs_hits,relaxed),
        (unsigned long long)os_atomic_load(&p1523_apfs_misses,relaxed),
        (unsigned long long)os_atomic_load(&p1523_apfs_saves,relaxed),
        (unsigned long long)os_atomic_load(&p1524_apfs_calls,relaxed),
        (unsigned long long)os_atomic_load(&p1524_apfs_writable,relaxed),
        (unsigned long long)os_atomic_load(&p1524_apfs_unsealed,relaxed));
    return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1523_apfs_cursor,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1523_apfs_cursor_sysctl,"I","RO readdir resume: 1 sealed, 2 unsealed fixed probe only");
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1523_apfs_cursor_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1523_apfs_cursor_stats,"A","Bounded RO directory cursor cache");
static bool p1523_apfs_eligible(struct apfs_mount *am,struct apfs_node *an){
    unsigned opt=os_atomic_load(&p1523_apfs_cursor_opt,acquire);
    if(!opt || !(vfs_flags(am->am_mp)&MNT_RDONLY))return false;
    if(opt==1)return am->am_vol.integrity_meta_oid!=0;
    /* Unsealed mode is confined to one fixed directory, one thread,
     * one traversal. Never publish the cursor for normal VFS consumers. */
    return opt==2 && __atomic_load_n(&p1525_probe_thread,__ATOMIC_ACQUIRE)==current_thread() &&
        __atomic_load_n(&p1525_probe_vp,__ATOMIC_ACQUIRE)==an->an_vp;
}
static void p1523_apfs_cursor_free(struct apfs_node *an){
    if(an->an_p1523_cursor){
        kfree_data(an->an_p1523_cursor,sizeof(*an->an_p1523_cursor));
        an->an_p1523_cursor=NULL;
        os_atomic_dec(&p1523_apfs_cursor_live,relaxed);
    }
}
/* Fixed read-only directory workload. Compare complete returned dirent
 * bytes and byte cookies across A/B/A. No arbitrary path or writes.
 * Bounded calls and data; a blocked storage request is not timed out here. */
static int p1524_apfs_dir_probe(__unused struct sysctl_oid *o,__unused void *a,int b,struct sysctl_req *req){
    static const char *const paths[]={"/System/Library/Frameworks","/System/Library/PrivateFrameworks","/usr/lib"};
    if(req->newptr || b<0 || b>=3)return EINVAL;
    vfs_context_t ctx=vfs_context_kernel();
    vnode_t vp=NULL;
    thread_t expect=NULL,self=current_thread();
    if(!__atomic_compare_exchange_n(&p1525_probe_thread,&expect,self,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))return EBUSY;
    int error=vnode_lookup(paths[b],0,&vp,ctx);
    uint64_t hash=0xcbf29ce484222325ULL,bytes=0,readdir_ticks=0;
    unsigned calls=0,entries=0;
    int eof=0;
    off_t off=0;
    if(!error){
        __atomic_store_n(&p1525_probe_vp,vp,__ATOMIC_RELEASE);
        if(!vnode_isdir(vp) || !(vfs_flags(vnode_mount(vp))&MNT_RDONLY) ||
           strcmp(vfs_statfs(vnode_mount(vp))->f_fstypename,"apfs"))error=ENOTSUP;
        else for(;!eof && calls<256;){
            uint8_t buf[1024]={0};
            uio_t uio=uio_create(1,off,UIO_SYSSPACE,UIO_READ);
            if(!uio){error=ENOMEM;break;}
            error=uio_addiov(uio,(user_addr_t)(uintptr_t)buf,sizeof(buf));
            int n=0;
            if(!error){
                uint64_t began=mach_absolute_time();
                calls++;error=VNOP_READDIR(vp,uio,0,&eof,&n,ctx);
                readdir_ticks+=mach_absolute_time()-began;
            }
            user_ssize_t resid=uio_resid(uio);
            off_t next=uio_offset(uio);
            uio_free(uio);
            if(error)break;
            if(resid<0 || resid>(user_ssize_t)sizeof(buf) || n<0 || next<off){error=EIO;break;}
            unsigned got=(unsigned)(sizeof(buf)-resid);
            if(!eof && (!got || next==off)){error=EIO;break;}
            for(unsigned i=0;i<got;i++){hash^=buf[i];hash*=1099511628211ULL;}
            hash^=(uint64_t)next;hash*=1099511628211ULL;
            bytes+=got;entries+=(unsigned)n;off=next;
        }
        /* The probe owns an iocount until cursor cleanup. No unsealed
         * cache survives the probe, even on error or EOF. */
        if(vnode_isdir(vp) && !strcmp(vfs_statfs(vnode_mount(vp))->f_fstypename,"apfs")){
            struct apfs_node *an=APFS_VP(vp);
            if(an){apfs_lock(an->an_mount);p1523_apfs_cursor_free(an);apfs_unlock(an->an_mount);}
        }
        __atomic_store_n(&p1525_probe_vp,NULL,__ATOMIC_RELEASE);
        vnode_put(vp);
    }
    __atomic_store_n(&p1525_probe_thread,NULL,__ATOMIC_RELEASE);
    if(!error && !eof)error=EAGAIN;
    uint64_t ns=0;absolutetime_to_nanoseconds(readdir_ticks,&ns);
    char out[224];snprintf(out,sizeof(out),"version=1 error=%d eof=%u calls=%u entries=%u bytes=%llu offset=%llu hash=%016llx readdir_us=%llu",
        error,(unsigned)(eof!=0),calls,entries,(unsigned long long)bytes,(unsigned long long)off,(unsigned long long)hash,(unsigned long long)(ns/1000u));
    return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1524_apfs_dir_probe,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1524_apfs_dir_probe,"A","Fixed RO Frameworks directory fingerprint; bounded 256 calls");
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1527_apfs_dir_private,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,1,p1524_apfs_dir_probe,"A","Fixed RO PrivateFrameworks probe");
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1527_apfs_dir_lib,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,2,p1524_apfs_dir_probe,"A","Fixed RO usr/lib probe");
struct apfs_rd_ctx {`);
rep('apfs_vnops.c',`\t\tif (an->an_id < APFS_SYNTH_BASE) {
\t\t\terror = apfs_readdir(&am->am_vol, an->an_id, apfs_readdir_cb, &rc);
\t\t}`,`\t\tif (an->an_id < APFS_SYNTH_BASE) {
            if(os_atomic_load(&p1523_apfs_cursor_opt,acquire)){
                os_atomic_inc(&p1524_apfs_calls,relaxed);
                if(!(vfs_flags(am->am_mp)&MNT_RDONLY))os_atomic_inc(&p1524_apfs_writable,relaxed);
                else if(!am->am_vol.integrity_meta_oid)os_atomic_inc(&p1524_apfs_unsealed,relaxed);
            }
            if(p1523_apfs_eligible(am,an)){
                struct apfs_cursor cursor={0};
                struct p1523_apfs_cursor *old=an->an_p1523_cursor;
                uint64_t root=am->am_vol.tree.root,xid=am->am_nx.xid,integrity=am->am_vol.integrity_meta_oid;
                uint64_t policy_gen=os_atomic_load(&p1525_policy_gen,acquire);
                bool reuse=old && old->policy_gen==policy_gen && old->cursor.tree==&am->am_vol.tree &&
                    old->offset==rc.rd_start && old->offset>=rc.rd_pos &&
                    old->root==root && old->xid==xid && old->integrity==integrity;
                if(reuse){
                    cursor=old->cursor;rc.rd_pos=rc.rd_start;
                    os_atomic_inc(&p1523_apfs_hits,relaxed);
                }else os_atomic_inc(&p1523_apfs_misses,relaxed);
                /* Local copy: apfs_lib may release am_lock during device I/O. */
                error=apfs_readdir_resume(&am->am_vol,an->an_id,apfs_readdir_cb,&rc,&cursor,reuse);
                if(error==EEXIST && rc.rd_full && !rc.rd_error &&
                   cursor.tree==&am->am_vol.tree && p1523_apfs_eligible(am,an) &&
                   policy_gen==os_atomic_load(&p1525_policy_gen,acquire) &&
                   root==am->am_vol.tree.root && xid==am->am_nx.xid &&
                   integrity==am->am_vol.integrity_meta_oid){
                    if(!an->an_p1523_cursor){
                        unsigned n=os_atomic_inc_orig(&p1523_apfs_cursor_live,relaxed);
                        if(n<128u)an->an_p1523_cursor=kalloc_data(sizeof(*an->an_p1523_cursor),Z_NOWAIT);
                        if(!an->an_p1523_cursor)os_atomic_dec(&p1523_apfs_cursor_live,relaxed);
                    }
                    if(an->an_p1523_cursor){
                        *an->an_p1523_cursor=(struct p1523_apfs_cursor){.cursor=cursor,.root=root,
                            .xid=xid,.integrity=integrity,.policy_gen=policy_gen,.offset=rc.rd_pos};
                        os_atomic_inc(&p1523_apfs_saves,relaxed);
                    }
                }else p1523_apfs_cursor_free(an);
            }else{
                p1523_apfs_cursor_free(an);
                error=apfs_readdir(&am->am_vol,an->an_id,apfs_readdir_cb,&rc);
            }
\t\t}`);
rep('apfs_vnops.c','\t\tapfs_cfile_fini(&an->an_cf);\n\t\tapfs_unlock(an->an_mount);','\t\tapfs_cfile_fini(&an->an_cf);\n        p1523_apfs_cursor_free(an);\n\t\tapfs_unlock(an->an_mount);');
for(const f of files)fs.writeFileSync(path.join(base,f),src[f]);
console.log('P1525 APFS RO readdir resume overlay applied (native qualification required)');
