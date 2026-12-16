import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
import {apply} from '../../xnu/p1594-prb-fs.mjs';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8').replace(/\r\n/g,'\n');
const src=read('userland/src/init.c'),build=read('userland/build.sh'),prof=read('drivers/core/hakios.p1588_profiler.h');
assert(!build.includes('src/inject_locationd.c src/p1593_backend_observer.c'));
assert(build.includes('-o obj/libhakios.locationd.dylib src/inject_locationd.c'));
assert(read('xnu/fork.sh').includes('p1594-prb-fs.mjs'));
assert(read('xnu/p1588-profiler.mjs').includes('p1594_scalar(p1588_slot,p1594_kind,syscode,p1594_command,p1594_arg,error)'));
assert(prof.includes('if(state==1)break')&&prof.includes('P1594_BINS 16u')&&prof.includes('error==ENOATTR'));
const early=src.slice(src.indexOf('static void p1594_early_store('),src.indexOf('static void\nmount_writable(void)'));
assert(early.includes('O_RDONLY|O_DIRECTORY|0x100')&&early.includes('mini_syscall(92,fd,63')&&early.includes('mini_syscall(228,fd'));
for(const bad of ['O_CREAT','O_WRONLY','chmod(','chown(','unlink(','rename(','F_SETPROTECTIONCLASS','setattrlist('])assert(!early.includes(bad),bad);
assert(src.includes('rev94==1594')&&src.indexOf('p1594_early_store(1,store93)')<src.indexOf('p1593-skeleton:'));
if(process.argv[3]){
 const t=process.argv[3],a=path.join(t,'bsd/vfs/vfs_attrlist.c'),x=path.join(t,'bsd/vfs/vfs_syscalls.c');
 const aa=fs.readFileSync(a,'utf8'),xx=fs.readFileSync(x,'utf8');
 apply(t);
 const pa=fs.readFileSync(a,'utf8'),px=fs.readFileSync(x,'utf8');
 for(const [before,after] of [[aa,pa],[xx,px]])for(const op of ['copyin(','copyinstr(','copyout('])assert.equal(after.split(op).length,before.split(op).length,op);
 assert(pa.indexOf('extern unsigned hakios_p1594_phase')<pa.indexOf('unsigned p1594_phase=hakios_p1594_phase();'));
 assert(pa.includes('p1594_attr(p1594_phase,3,&p1594_al,error);')&&pa.includes('p1594_attr(p1594_phase,4,&p1594_al,error);')&&pa.includes('p1594_attr(p1594_phase,5,&p1594_al,error);')&&pa.includes('p1594_attr(p1594_phase,7,&p1594_al,error);'));
 assert(pa.includes('vap->va_active & ~vap->va_supported')&&pa.includes('p1594_record(p1594_phase,10,p1594_class,221'));
 assert(px.includes('p1594_xattr_class(attrname)')&&!px.includes('p1594_record(p1594_phase,6,attrname'));
 console.log('PASS P1594 exact VFS sources, existing copy count, return witnesses and declaration order');
}
const fixture=`
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <assert.h>
#include <errno.h>
#define S_IFMT 0170000
#define S_IFDIR 0040000
#define S_IFLNK 0120000
#define O_RDONLY 0
#define O_DIRECTORY 0x100000
struct stat {unsigned st_mode,st_uid,st_gid;uint64_t st_ino;int st_dev;};
static unsigned scenario,opens,closes,calls;
static char line[512];
static int lstat(const char *p,struct stat *s){assert(p&&*p);if(scenario==1){errno=ENOENT;return -1;}*s=(struct stat){scenario==2?S_IFLNK|0700:S_IFDIR|0700,501,501,42,7};return 0;}
static int open(const char *p,int flags,int mode){assert(p&&flags==(O_RDONLY|O_DIRECTORY|0x100)&&mode==0);opens++;return 9;}
static int close(int fd){assert(fd==9);closes++;return 0;}
static int fstat(int fd,struct stat *s){assert(fd==9);*s=(struct stat){S_IFDIR|0700,501,501,scenario==3?43:42,7};return 0;}
static long mini_syscall(long code,intptr_t a,intptr_t b,intptr_t c,intptr_t d,intptr_t e,intptr_t f){
 assert(a==9&&e==0&&f==0);calls++;
 if(code==92){assert(b==63&&c==0&&d==0);if(scenario==4){errno=ENOTSUP;return -1;}return 4;}
 assert(code==228);uint32_t req[6],out[7]={0};memcpy(req,(const void *)(uintptr_t)b,sizeof(req));
 assert((req[0]&0xffffu)==5u);
 if(req[1]==0x40000000u){
    assert(d==8);if(scenario==4){errno=EINVAL;return -1;}out[0]=scenario==5?4:8;out[1]=4;memcpy((void *)(uintptr_t)c,out,8);return 0;
 }
 assert(req[1]==0xc0000000u&&d==28);
 out[0]=scenario==4?24:28;out[1]=scenario==4?0x80000000u:0xc0000000u;out[6]=4;memcpy((void *)(uintptr_t)c,out,28);return 0;
}
static int report(const char *fmt,...){va_list v;va_start(v,fmt);int n=vsnprintf(line,sizeof(line),fmt,v);va_end(v);assert(n>0&&(size_t)n<sizeof(line));return n;}
#define printf report
`+early.replaceAll('(long)&','(intptr_t)&')+`
#undef printf
int main(void){
 scenario=0;p1594_early_store(1,"fixed");assert(opens==1&&closes==1&&calls==3&&strstr(line,"protect_errno=0 protect=4 attr_errno=0 attr=4")&&strstr(line,"returned_valid=1 returned_class=4"));
 scenario=1;p1594_early_store(1,"fixed");assert(opens==1&&calls==3&&strstr(line,"exists=0"));
 scenario=2;p1594_early_store(1,"fixed");assert(opens==1&&calls==3&&strstr(line,"errno=20"));
 scenario=3;p1594_early_store(1,"fixed");assert(opens==2&&closes==2&&calls==3&&strstr(line,"open_errno=70"));
 scenario=4;p1594_early_store(1,"fixed");assert(opens==3&&closes==3&&calls==6&&strstr(line,"protect=-1")&&strstr(line,"returned_valid=0 returned_class=0"));
 scenario=5;p1594_early_store(1,"fixed");assert(opens==4&&closes==4&&calls==9&&strstr(line,"attr_errno=5 attr=0"));
 puts("PASS P1594 exact early read-only store syscall ABI and result validation");return 0;
}
`;
if(process.argv[2])fs.writeFileSync(process.argv[2],fixture);
console.log('PASS P1594 source contract and early store fixture');
