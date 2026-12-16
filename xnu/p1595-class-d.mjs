// Exact HFS port overlay: report only actual absence of Apple content protection.
import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
import {fileURLToPath} from 'node:url';
const sha=s=>crypto.createHash('sha256').update(s).digest('hex');
const read=f=>fs.readFileSync(f,'utf8').replace(/\r\n/g,'\n');
function one(s,a,b){if(s.split(a).length!==2)throw Error('P1595 anchor '+a.slice(0,100));return s.replace(a,b);}
const helper=`/* P1595: class D means NSFileProtectionNone, not encryption.
 * This HFS port has CONFIG_PROTECT=0; require both mount and on-disk
 * volume witnesses to exclude protected media. Never set MNT_CPROTECT.
 * Exact data mount and device; no pathname walk or credential override. */
#ifndef HAKIOS_P1595_CLASS_D_H
#define HAKIOS_P1595_CLASS_D_H
#include <sys/content_protection.h>
#include <pexpert/pexpert.h>
#if !CONFIG_PROTECT
static inline bool p1595_profile(void){
    static unsigned cached;
    unsigned v=__atomic_load_n(&cached,__ATOMIC_ACQUIRE);
    if(!v){unsigned arg=0;v=PE_parse_boot_argn("c68",&arg,sizeof(arg))&&arg==1?2u:1u;
        __atomic_store_n(&cached,v,__ATOMIC_RELEASE);}
    return v==2;
}
static inline bool p1595_scope(struct hfsmount *hfsmp){
    if(!hfsmp||!p1595_profile()||(hfsmp->vcbAtrb&kHFSContentProtectionMask))return false;
    mount_t mp=HFSTOVFS(hfsmp);
    if(!mp||(vfs_flags(mp)&MNT_CPROTECT))return false;
    struct vfsstatfs *s=vfs_statfs(mp);
    return s&&!strcmp(s->f_mntonname,"/private/var")&&!strcmp(s->f_mntfromname,"/dev/ufs_USERDATA_data");
}
static inline bool p1595_type(enum vtype type){return type==VREG||type==VDIR;}
static inline bool p1595_read(struct hfsmount *hfsmp,enum vtype type){
    return p1595_type(type)&&p1595_scope(hfsmp);
}
/* Unsupported classes cannot be promised. D needs no metadata write.
 * Preserve VFS authorization and native metadata operations. */
static inline int p1595_request(struct hfsmount *hfsmp,enum vtype type,unsigned cls){
    if(!p1595_scope(hfsmp))return 0; // no change to other mounts
    if(!p1595_type(type)||cls!=PROTECTION_CLASS_D)return ENOTSUP;
    if((hfsmp->hfs_flags&HFS_READ_ONLY)||(vfs_flags(HFSTOVFS(hfsmp))&MNT_RDONLY))return EROFS;
    return 0;
}
#endif
#endif
`;
function vn(s){
 s=one(s,'#include "hfs_cprotect.h"','#include "hfs_cprotect.h"\n#include "hakios_p1595_class_d.h"');
 const end='\t} \t\n#endif\n\tif (VATTR_IS_ACTIVE(vap, va_write_gencount))';
 s=one(s,end,'\t} \t\n#else\n\tif (VATTR_IS_ACTIVE(vap, va_dataprotect_class) && !VNODE_IS_RSRC(vp) &&\n\t    p1595_read(hfsmp,v_type)) {\n\t\tVATTR_RETURN(vap, va_dataprotect_class, PROTECTION_CLASS_D);\n\t}\n#endif\n\tif (VATTR_IS_ACTIVE(vap, va_write_gencount))');
 // Refuse explicit unsupported classes before any metadata operation.
 s=one(s,'\ttime_t orig_ctime;\n\n\torig_ctime = VTOC(vp)->c_ctime;\n\t\n#if HFS_COMPRESSION\n\tint decmpfs_reset_state', '\ttime_t orig_ctime;\n#if !CONFIG_PROTECT\n\tif (VATTR_IS_ACTIVE(vap, va_dataprotect_class)) {\n\t\tint p1595_err=p1595_request(VTOHFS(vp),VNODE_IS_RSRC(vp)?VNON:vnode_vtype(vp),vap->va_dataprotect_class);\n\t\tif(p1595_err)return p1595_err;\n\t}\n#endif\n\n\torig_ctime = VTOC(vp)->c_ctime;\n\t\n#if HFS_COMPRESSION\n\tint decmpfs_reset_state');
 const set='\t\terror = cp_vnode_setclass(vp, vap->va_dataprotect_class);\n#endif';
 s=one(s,set,'\t\terror = cp_vnode_setclass(vp, vap->va_dataprotect_class);\n#else\n\tif (!error && VATTR_IS_ACTIVE(vap, va_dataprotect_class) &&\n\t    vap->va_dataprotect_class==PROTECTION_CLASS_D && !VNODE_IS_RSRC(vp) &&\n\t    p1595_read(hfsmp,vnode_vtype(vp))) {\n\t\tVATTR_SET_SUPPORTED(vap, va_dataprotect_class);\n\t}\n#endif');
 s=one(s,'\tvnode_t old_doc_vp = NULL;\n\n#if CONFIG_PROTECT','\tvnode_t old_doc_vp = NULL;\n#if !CONFIG_PROTECT\n\tif(VATTR_IS_ACTIVE(vap, va_dataprotect_class)){\n\t\tint p1595_err=p1595_request(VTOHFS(dvp),vap->va_type,vap->va_dataprotect_class);\n\t\tif(p1595_err)return p1595_err;\n\t}\n#endif\n\n#if CONFIG_PROTECT');
 return s;
}
function bulk(s){
 s=one(s,'#include "hfs_cprotect.h"','#include "hfs_cprotect.h"\n#include "hakios_p1595_class_d.h"');
 return one(s,'\t\t\t}\n#endif\n\t\t\terror = vfs_attr_pack(vp, uio, alist, options, vap,','\t\t\t}\n#else\n\t\t\t/* Catalog mode suffices; no extra vnode lookup or xattr. */\n\t\t\tif ((alist->commonattr & ATTR_CMN_DATA_PROTECT_FLAGS) &&\n\t\t\t    (S_ISREG(cattrp->ca_mode)||S_ISDIR(cattrp->ca_mode)) &&\n\t\t\t    (!vp||!VNODE_IS_RSRC(vp)) && p1595_scope(hfsmp)) {\n\t\t\t\tVATTR_RETURN(vap, va_dataprotect_class, PROTECTION_CLASS_D);\n\t\t\t}\n#endif\n\t\t\terror = vfs_attr_pack(vp, uio, alist, options, vap,');
}
export function apply(root){
 const dir=path.join(root,'bsd/hfs');
 for(const [n,pin] of [['kext-config.h','956c5f6dadadd95e78d0dbf4db17dbd1eff5a6dcc05ce06e8330def599658ac3'],['hfs_builtin.c','f13af79ab1e79b1a10a844c6e7b261423d6cdd588d8966393931271ac9f1a1d9']]){
  if(sha(read(path.join(dir,n)))!==pin)throw Error('P1595 unverified protection configuration '+n);
 }
 const specs=[['hfs_vnops.c','5ed71427a7a9cd7a6bfc3b0040a3b1e3fc847325138b15a348d1d75cea932edd',vn],['hfs_attrlist.c','7b235015840726cf9e8ae9f964cde5c440f50ace9f2c4f959368f68bfc1f7781',bulk]];
 const files=specs.map(([n,pin,fn])=>{
  const f=path.join(dir,n),s=read(f);
  if(sha(s)!==pin)throw Error('P1595 source mismatch '+n+' '+sha(s));
  return [f,fn(s)];
 });
 for(const [f,s] of files)fs.writeFileSync(f,s);
 fs.writeFileSync(path.join(dir,'hakios_p1595_class_d.h'),helper);
 console.log('P1595 exact HFS class D overlay installed (no crypto or mount flag change)');
}
if(process.argv[1]&&path.resolve(process.argv[1])===fileURLToPath(import.meta.url))apply(process.argv[2]);
