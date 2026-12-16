import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
import {apply} from '../../xnu/p1595-class-d.mjs';
import {apply as vfs} from '../../xnu/p1594-prb-fs.mjs';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8').replace(/\r\n/g,'\n');
const ov=read('xnu/p1595-class-d.mjs'),init=read('userland/src/init.c'),fork=read('xnu/fork.sh');
assert(fork.includes('p1595-class-d.mjs')&&fork.includes('p1594-prb-fs.mjs" . --retire-xattr'));
assert(ov.includes('kHFSContentProtectionMask')&&ov.includes('vfs_flags(mp)&MNT_CPROTECT')&&ov.includes('PROTECTION_CLASS_D'));
assert(!ov.includes('va_dataprotect_class, PROTECTION_CLASS_A'));
const scratch=init.slice(init.indexOf('static void p1595_scratch('),init.indexOf('/* Before launchd, only the kept'));
assert(scratch.includes('else if(mkdir(dir,0700)!=0)mkdirerr=errno;')&&scratch.includes('if(gateerr||gateclass!=4)')&&scratch.includes('O_RDWR|O_CREAT|O_EXCL|0x100')&&scratch.includes('mini_syscall(461'));
assert(!scratch.includes('PRBPosterExtensionDataStore')&&!scratch.includes('empty_tree('));
const gov=read('drivers/power/exynos/hakios.exynos_cpufreq.c'),gpu=read('drivers/gpu/mali/hakios.mali.c');
assert(gpu.includes('__atomic_store_n(&p1595_last_wake,job_end,__ATOMIC_RELEASE)'));
assert(gov.indexOf('if(clusters[1].temp_mc>=68000 || clusters[0].temp_mc>=66000)return;')<gov.indexOf('uint64_t wake95=hakios_p1595_wake_at();'));
assert(gov.includes('wake_budget95=4')&&gov.includes('!burst_stage && now-wake95<=2600000ull'));
if(process.argv[3]){
 const t=process.argv[3];apply(t);
 const p=path.join(t,'bsd/hfs');
 const a=fs.readFileSync(path.join(p,'hfs_vnops.c'),'utf8'),b=fs.readFileSync(path.join(p,'hfs_attrlist.c'),'utf8');
 assert(a.includes('VATTR_RETURN(vap, va_dataprotect_class, PROTECTION_CLASS_D)')&&b.includes('VATTR_RETURN(vap, va_dataprotect_class, PROTECTION_CLASS_D)'));
 assert(a.indexOf('int p1595_err=p1595_request(VTOHFS(dvp)')<a.indexOf('/* set the cnode pointer only after successfully acquiring lock */',a.indexOf('int p1595_err=p1595_request(VTOHFS(dvp)')));
 const x=path.join(t,'bsd/vfs/vfs_syscalls.c'),old=fs.readFileSync(x,'utf8').replace(/\r\n/g,'\n');
 vfs(t,true);assert.equal(fs.readFileSync(x,'utf8'),old);
 console.log('PASS P1595 actual pinned HFS + VFS overlay; xattr source unchanged');
}
const start=ov.indexOf('static inline bool p1595_profile(void)'),end=ov.indexOf('\n#endif\n#endif\n',start);
assert(start>=0&&end>start);
const policy=ov.slice(start,end);
const fixture=`
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#include <assert.h>
#include <errno.h>
#define MNT_CPROTECT 0x80
#define MNT_RDONLY 1
#define HFS_READ_ONLY 1
#define kHFSContentProtectionMask 0x40000000u
#define PROTECTION_CLASS_D 4
enum vtype {VNON,VREG,VDIR,VLNK,VCHR};
struct vfsstatfs {char f_mntonname[64],f_mntfromname[64];};
struct mount {unsigned flags;struct vfsstatfs stat;};
typedef struct mount *mount_t;
struct hfsmount {unsigned vcbAtrb,hfs_flags;mount_t hfs_mp;};
#define HFSTOVFS(h) ((h)->hfs_mp)
static unsigned flag=1,parses=0;
static int PE_parse_boot_argn(const char *k,void *p,size_t n){assert(!strcmp(k,"c68")&&n==sizeof(unsigned));*(unsigned *)p=flag;parses++;return 1;}
static unsigned vfs_flags(mount_t m){return m->flags;}
static struct vfsstatfs *vfs_statfs(mount_t m){return &m->stat;}
`+policy+`

/* Device scratch test with mocked syscall results. Only the new empty
 * fixture directory may be removed; EEXIST must do no further work. */
#include <stdarg.h>
#define O_RDONLY 0
#define O_RDWR 2
#define O_CREAT 0x200
#define O_EXCL 0x800
#define O_DIRECTORY 0x100000
static unsigned scenario,created,opens,closed,removed,rmdirs,syscalls;
static char audit[512];
static int mkdir(const char *p,int mode){assert(!strcmp(p,"/private/var/.hakios-p1595-test")&&mode==0700);if(scenario){errno=EEXIST;return -1;}created++;return 0;}
static int open(const char *p,int flags,int mode){assert(mode==0);opens++;if(!strcmp(p,"/private/var")){assert(flags==(O_RDONLY|O_DIRECTORY|0x100));return 12;}if(strstr(p,"/d")){assert(flags==0x100);return 10;}assert(flags==(O_RDONLY|O_DIRECTORY|0x100));return 11;}
static int close(int fd){assert(fd==9||fd==10||fd==11||fd==12);closed++;return 0;}
static int fixture_unlink(const char *p){assert(!strcmp(p,"/private/var/.hakios-p1595-test/d"));removed++;return 0;}
static int rmdir(const char *p){assert(!strcmp(p,"/private/var/.hakios-p1595-test"));rmdirs++;return 0;}
static long mini_syscall(long code,intptr_t a,intptr_t b,intptr_t c,intptr_t d,intptr_t e,intptr_t f){
 syscalls++;assert(f==0);
 if(code==216){assert(b==(O_RDWR|O_CREAT|O_EXCL|0x100)&&d==0&&e==0600);
    if(c==1){assert(strstr((char *)a,"/a"));errno=ENOTSUP;return -1;}
    assert(c==4&&strstr((char *)a,"/d"));return 9;}
 if(code==92){
    if(b==64){assert(a==9&&c==1);errno=ENOTSUP;return -1;}
    assert(b==63&&(a==10||a==11||a==12));if(a==12&&scenario==2){errno=ENOTSUP;return -1;}return 4;}
 uint32_t req[6],out[64]={0};memcpy(req,(void *)b,sizeof(req));
 assert((req[0]&0xffffu)==5);
 if(code==228){assert(a==10);if(req[1]==0x40000000u){assert(d==8);out[0]=8;out[1]=4;}else{assert(req[1]==0xc0000000u&&d==28);out[0]=28;out[1]=0xc0000000u;out[6]=4;}
    memcpy((void *)c,out,(size_t)d);return 0;}
 assert(code==461&&a==11&&req[1]==0xc0000001u&&d==256);out[0]=40;out[1]=0xc0000001u;out[8]=4;memcpy((void *)c,out,(size_t)d);return 1;
}
static int report(const char *fmt,...){va_list v;va_start(v,fmt);int n=vsnprintf(audit,sizeof(audit),fmt,v);va_end(v);assert(n>0&&(size_t)n<sizeof(audit));return n;}
#define printf report
#define unlink fixture_unlink
`+scratch.replaceAll('(long)','(intptr_t)')+`
#undef printf
int main(void){
 struct mount m={0,{"/private/var","/dev/ufs_USERDATA_data"}};
 struct hfsmount h={0,0,&m};
 assert(p1595_read(&h,VREG)&&p1595_read(&h,VDIR)&&!p1595_read(&h,VLNK)&&!p1595_read(&h,VCHR)&&parses==1);
 assert(!p1595_request(&h,VREG,4)&&p1595_request(&h,VREG,1)==ENOTSUP&&p1595_request(&h,VDIR,3)==ENOTSUP&&p1595_request(&h,VLNK,4)==ENOTSUP);
 h.vcbAtrb=kHFSContentProtectionMask;assert(!p1595_read(&h,VREG)&&!p1595_request(&h,VREG,1));h.vcbAtrb=0;
 m.flags=MNT_CPROTECT;assert(!p1595_read(&h,VREG));m.flags=MNT_RDONLY;assert(p1595_read(&h,VREG)&&p1595_request(&h,VREG,4)==EROFS);
 m.flags=0;h.hfs_flags=HFS_READ_ONLY;assert(p1595_request(&h,VDIR,4)==EROFS);h.hfs_flags=0;
 strcpy(m.stat.f_mntfromname,"/dev/other");assert(!p1595_read(&h,VREG));strcpy(m.stat.f_mntfromname,"/dev/ufs_USERDATA_data");
 strcpy(m.stat.f_mntonname,"/else");assert(!p1595_read(&h,VDIR));assert(!p1595_scope(NULL));h.hfs_mp=NULL;assert(!p1595_scope(&h));
 p1595_scratch();assert(created==1&&opens==3&&closed==4&&removed==1&&rmdirs==1&&syscalls==9);
 assert(strstr(audit,"class=4 dirclass=4 strict_errno=0 returned_errno=0 bulk_errno=0")&&strstr(audit,"cleanup=0"));
 scenario=1;p1595_scratch();assert(created==1&&opens==4&&closed==5&&removed==1&&rmdirs==1&&syscalls==10);
 scenario=2;p1595_scratch();assert(created==1&&opens==5&&closed==6&&removed==1&&rmdirs==1&&syscalls==11&&strstr(audit,"gateclass=-1"));
 puts("PASS P1595 actual class D policy, protected volume refusal, mount identity, type, readonly, cached boot gate and scratch isolation");return 0;
}
`;
if(process.argv[2])fs.writeFileSync(process.argv[2],fixture);
console.log('PASS P1595 source contract, scratch isolation and bounded existing wake ring');
