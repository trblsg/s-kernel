import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8').replace(/\r\n/g,'\n');
const src=read('userland/src/p1593_backend_observer.c'),init=read('userland/src/init.c'),cpu=read('userland/src/cputop.c');
const build=read('userland/build.sh');
assert(!build.includes('src/inject_locationd.c src/p1593_backend_observer.c')); // P1594 retires the observer; keep its fixture
assert(!build.includes('src/inject_locationd.c src/p1591_username.c')&&!build.includes('src/inject_locationd.c src/p1590_location_cache.c'));
for(const name of ['pw_passwd','pw_gecos','pw_name','pw_uid','getegid(','geteuid(','pthread_getugid_np','CFString','vm_protect'])assert(!src.includes(name),name);
const uuid=src.match(/cf_uuid\[16\]=\{([^}]+)\}/)[1].match(/0x[0-9a-f]+/g).map(x=>Number(x).toString(16).padStart(2,'0')).join('');
assert.equal(uuid,'14b73572a1bc3c77a58aa64a28663d46');
assert(src.includes('errno=result_errno;return real;')&&src.includes('rev!=1593')&&src.includes('0xbb8e8u'));
assert(init.includes('paired93 && existing93 && lstat(f[4],&st)==0 && p1593_dir_same')&&init.includes('p1593-skeleton:'));
assert(init.includes('int created93=mkdir(f[4],mode)==0;')&&init.includes('int existing93=!created93 && var_kept && errno==17')&&init.includes('ok = (created93 || existing93) && chmod(f[4], mode) == 0'));
const audit=cpu.slice(cpu.indexOf('static void p1593_store('),cpu.indexOf('/* Poll-observed lifetime'));
assert(audit.includes('O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC')&&audit.includes('F_GETPROTECTIONCLASS')&&audit.includes('ATTR_CMN_DATA_PROTECT_FLAGS'));
for(const f of ['F_SETPROTECTIONCLASS','setattrlist(','chmod(','chown(','rename(','unlink(','O_CREAT','opendir(','readdir('])assert(!audit.includes(f),f);
assert(cpu.includes('if(p1593_on&&span>0&&(double)all/span<=0.30)')&&cpu.includes('mc93>=1000&&mc93<64000'));
const helper=init.slice(init.indexOf('static int p1593_dir_same'),init.indexOf('/* Two fixed directory metadata reads'));
let impl=src.slice(src.indexOf('static unsigned p1593_uid_class('),src.indexOf('__attribute__((used,section("__DATA,__interpose")))'));
impl=impl.replace('p1593_getpwuid(uid_t uid)','p1593_getpwuid(uid_t uid,uintptr_t caller)').replace('    uintptr_t caller=(uintptr_t)__builtin_extract_return_addr(__builtin_return_address(0));\n','');
const fixture=`
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
typedef unsigned uid_t;
#define S_IFMT 0170000
#define S_IFDIR 0040000
#define S_IFLNK 0120000
#ifdef P1593_DARWIN_MODE\nstruct stat {uint16_t st_mode;unsigned st_uid,st_gid;};\n#else\nstruct stat {unsigned st_mode,st_uid,st_gid;};\n#endif
`+helper+`
static uintptr_t admitted_pc=100;
static unsigned enabled,claimed,done,uid_bins[4],nulls,esrch,othererr,closed;
#define P1593_READ(x) __atomic_load_n(&(x),__ATOMIC_RELAXED)
static uint64_t now=25ull*26000000ull;
static uint64_t mach_absolute_time(void){return now;}
static unsigned logs,real_calls,fail;
static int original_errno,expected_incoming;
struct passwd {int unused;};
static struct passwd original;
static struct passwd *getpwuid(uid_t uid){(void)uid;assert(errno==expected_incoming);real_calls++;errno=original_errno;return fail?NULL:&original;}
static void report(const char *reason){assert(reason&&*reason);logs++;errno=EIO;}
`+impl+`
int main(void){
 struct stat st={S_IFDIR|0700,501,501};
 assert(p1593_dir_same(&st,0700,501,501));\n assert(!p1593_dir_same(&st,-1,501,501)&&!p1593_dir_same(&st,0100700,501,501));
 assert(!p1593_dir_same(&st,0755,501,501)&&!p1593_dir_same(&st,0700,0,501)&&!p1593_dir_same(&st,0700,501,0));
 st.st_mode=S_IFLNK|0700;assert(!p1593_dir_same(&st,0700,501,501));
 st.st_mode=S_IFDIR|01700;assert(!p1593_dir_same(&st,01700,501,501));
 enabled=1;expected_incoming=EAGAIN;original_errno=EINTR;errno=expected_incoming;
 assert(p1593_getpwuid(0,99)==&original&&errno==EINTR&&done==0&&real_calls==1);
 now=23ull*26000000ull;errno=expected_incoming;assert(p1593_getpwuid(0,100)==&original&&done==0);
 now=25ull*26000000ull;
 for(unsigned i=0;i<128;i++){
  unsigned uid=i%4==0?0:i%4==1?200:i%4==2?501:502;
  fail=i<2;original_errno=i==0?ESRCH:i==1?EINVAL:EINTR;errno=expected_incoming;
  assert(p1593_getpwuid(uid,100)==(fail?NULL:&original)&&errno==original_errno);
 }
 assert(claimed==128&&done==128&&!enabled&&logs==3&&real_calls==130&&nulls==2&&esrch==1&&othererr==1);
 for(unsigned i=0;i<4;i++)assert(uid_bins[i]==32);
 fail=0;errno=expected_incoming;assert(p1593_getpwuid(0,100)==&original&&done==128&&real_calls==131);
 enabled=1;now=50ull*26000000ull;errno=expected_incoming;
 assert(p1593_getpwuid(0,100)==&original&&!enabled&&closed&&done==128&&logs==4&&errno==original_errno);
 puts("PASS P1593 exact kept-dir equivalence, actual pass-through observer, bounded samples and errno");return 0;
}
`;
if(process.argv[2])fs.writeFileSync(process.argv[2],fixture);
console.log('PASS P1593 read-only store audit, exact UUID and retired-cache contract');
