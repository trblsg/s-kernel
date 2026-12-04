// Exact 16.5 APFS source overlay; retain byte offsets and legacy wrapper.
// A resume cursor contains block addresses/indices, never cache data pointers.
import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
const root=process.argv[2]||'.';
const base=path.join(root,'bsd/miscfs/apfs');
const files=['apfs.h','apfs_lib.h','apfs_lib.c','apfs_vnops.c'];
const src=Object.fromEntries(files.map(f=>[f,fs.readFileSync(path.join(base,f),'utf8').replace(/\r\n/g,'\n')]));
function rep(f,a,b){assert.equal(src[f].split(a).length,2,f+': anchor '+a.slice(0,90));src[f]=src[f].replace(a,b);}
if(src['apfs_vnops.c'].includes('p1523_apfs_cursor_sysctl')){
  assert(src['apfs_lib.c'].includes('apfs_readdir_resume(')&&src['apfs.h'].includes('an_p1523_cursor')&&src['apfs_lib.h'].includes('apfs_readdir_resume('));
  console.log('P1523 APFS cursor overlay already applied');process.exit(0);
}
rep('apfs.h','struct apfs_node {',`struct p1523_apfs_cursor {
    struct apfs_cursor cursor;
    uint64_t root,xid,integrity;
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
rep('apfs_vnops.c','#include <sys/errno.h>','#include <sys/errno.h>\n#include <sys/sysctl.h>');
rep('apfs_vnops.c','struct apfs_rd_ctx {',`/* Runtime opt-in, sealed immutable volume only. Preserve old byte cookies.
 * No shared/exclusive lock conversion, no cache pointer surviving a call. */
static unsigned p1523_apfs_cursor_opt,p1523_apfs_cursor_live;
static uint64_t p1523_apfs_hits,p1523_apfs_misses,p1523_apfs_saves;
SYSCTL_DECL(_kern_hakios);
static int p1523_apfs_cursor_sysctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    int v=(int)os_atomic_load(&p1523_apfs_cursor_opt,acquire);
    int e=sysctl_io_number(req,v,sizeof(v),&v,NULL);
    if(e || !req->newptr)return e;
    if(v!=0 && v!=1)return EINVAL;
    os_atomic_store(&p1523_apfs_cursor_opt,(unsigned)v,release);return 0;
}
static int p1523_apfs_cursor_stats(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    char out[180];
    snprintf(out,sizeof(out),"version=1 enabled=%u live=%u hits=%llu misses=%llu saves=%llu sealed_only=1",
        os_atomic_load(&p1523_apfs_cursor_opt,acquire),os_atomic_load(&p1523_apfs_cursor_live,relaxed),
        (unsigned long long)os_atomic_load(&p1523_apfs_hits,relaxed),
        (unsigned long long)os_atomic_load(&p1523_apfs_misses,relaxed),
        (unsigned long long)os_atomic_load(&p1523_apfs_saves,relaxed));
    return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1523_apfs_cursor,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1523_apfs_cursor_sysctl,"I","Sealed RO readdir resume opt-in");
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1523_apfs_cursor_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1523_apfs_cursor_stats,"A","Bounded RO directory cursor cache");
static bool p1523_apfs_eligible(struct apfs_mount *am){
    return os_atomic_load(&p1523_apfs_cursor_opt,acquire) &&
        (vfs_flags(am->am_mp)&MNT_RDONLY) && am->am_vol.integrity_meta_oid!=0;
}
static void p1523_apfs_cursor_free(struct apfs_node *an){
    if(an->an_p1523_cursor){
        kfree_data(an->an_p1523_cursor,sizeof(*an->an_p1523_cursor));
        an->an_p1523_cursor=NULL;
        os_atomic_dec(&p1523_apfs_cursor_live,relaxed);
    }
}
struct apfs_rd_ctx {`);
rep('apfs_vnops.c',`\t\tif (an->an_id < APFS_SYNTH_BASE) {
\t\t\terror = apfs_readdir(&am->am_vol, an->an_id, apfs_readdir_cb, &rc);
\t\t}`,`\t\tif (an->an_id < APFS_SYNTH_BASE) {
            if(p1523_apfs_eligible(am)){
                struct apfs_cursor cursor={0};
                struct p1523_apfs_cursor *old=an->an_p1523_cursor;
                uint64_t root=am->am_vol.tree.root,xid=am->am_nx.xid,integrity=am->am_vol.integrity_meta_oid;
                bool reuse=old && old->cursor.tree==&am->am_vol.tree &&
                    old->offset==rc.rd_start && old->offset>=rc.rd_pos &&
                    old->root==root && old->xid==xid && old->integrity==integrity;
                if(reuse){
                    cursor=old->cursor;rc.rd_pos=rc.rd_start;
                    os_atomic_inc(&p1523_apfs_hits,relaxed);
                }else os_atomic_inc(&p1523_apfs_misses,relaxed);
                /* Local copy: apfs_lib may release am_lock during device I/O. */
                error=apfs_readdir_resume(&am->am_vol,an->an_id,apfs_readdir_cb,&rc,&cursor,reuse);
                if(error==EEXIST && rc.rd_full && !rc.rd_error &&
                   cursor.tree==&am->am_vol.tree && p1523_apfs_eligible(am) &&
                   root==am->am_vol.tree.root && xid==am->am_nx.xid &&
                   integrity==am->am_vol.integrity_meta_oid){
                    if(!an->an_p1523_cursor){
                        unsigned n=os_atomic_inc_orig(&p1523_apfs_cursor_live,relaxed);
                        if(n<128u)an->an_p1523_cursor=kalloc_data(sizeof(*an->an_p1523_cursor),Z_NOWAIT);
                        if(!an->an_p1523_cursor)os_atomic_dec(&p1523_apfs_cursor_live,relaxed);
                    }
                    if(an->an_p1523_cursor){
                        *an->an_p1523_cursor=(struct p1523_apfs_cursor){.cursor=cursor,.root=root,
                            .xid=xid,.integrity=integrity,.offset=rc.rd_pos};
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
console.log('P1523 APFS sealed RO readdir resume overlay applied (native qualification required)');
