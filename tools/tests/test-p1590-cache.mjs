import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8').replace(/\r\n/g,'\n');
const src=read('userland/src/p1590_location_cache.c');
assert(src.includes('caller!=admitted_pc')&&src.includes('uuid_matches(_NSGetMachExecuteHeader(),loc_uuid,MH_EXECUTE)'));
assert(src.includes('real->pw_uid==uid')&&src.includes('errno!=ESRCH'));
assert(src.includes('cache.policy.confirmed=compare')&&src.includes('shadow_mismatch_disabled'));
assert(src.includes('section("__DATA,__interpose")')&&src.includes('getpwuid(uid)'));
assert(read('userland/src/inject_profiler.c').includes('p1590-cache-map:'));
assert(!read('userland/build.sh').includes('src/inject_locationd.c src/p1590_location_cache.c')); // historical fixture only: P1591 removes this adapter
const policy=read('userland/src/p1590_user_cache.h');
const local=src.slice(src.indexOf('struct local_cache {'),src.indexOf('static bool uuid_matches('));
let adapter=src.slice(src.indexOf('static bool copy_string('),src.indexOf('__attribute__((used,section("__DATA,__interpose")))'));
adapter=adapter.replace('p1590_getpwuid(uid_t uid)','p1590_getpwuid(uid_t uid,uintptr_t caller)').replace('    uintptr_t caller=(uintptr_t)__builtin_extract_return_addr(__builtin_return_address(0));\n','');
const fixture=`
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
typedef uint32_t uid_t,gid_t;
struct passwd {char *pw_name,*pw_passwd;uid_t pw_uid;gid_t pw_gid;long pw_change;char *pw_class,*pw_gecos,*pw_dir,*pw_shell;long pw_expire;};
static struct passwd account={"mobile","*",501,501,0,"","Mobile","/var/mobile","/bin/sh",0};
static unsigned enabled=1,refused,ended,real_calls,override_on,not_found,changed_errno;
static uint64_t all,eligible,hit,miss,shadow,mismatch,bypass;
static uintptr_t admitted_pc=0x1234;
static uid_t effective=501;static gid_t group=501;
static uint64_t now=25ull*26000000ull;
static uint64_t mach_absolute_time(void){return now;}
static uid_t geteuid(void){return effective;}
static gid_t getegid(void){return group;}
static int get_override(uid_t *u,gid_t *g){*u=501;*g=501;if(override_on)return 0;errno=ESRCH;return -1;}
static struct passwd *getpwuid(uid_t uid){real_calls++;if(changed_errno)errno=EIO;if(not_found||uid!=account.pw_uid)return NULL;return &account;}
static void report(const char *reason){(void)reason;}
static size_t mock_strnlen(const char *s,size_t n){size_t i=0;while(i<n&&s[i])i++;return i;}
#define strnlen mock_strnlen
`+policy+'\n'+local+'\n'+adapter+`
static void reset(void){
 memset(&cache,0,sizeof(cache));enabled=1;refused=ended=real_calls=override_on=not_found=changed_errno=0;
 all=eligible=hit=miss=shadow=mismatch=bypass=0;effective=group=501;now=25ull*26000000ull;
 account.pw_name="mobile";account.pw_passwd="*";errno=0;
}
int main(void){
 reset();
 assert(p1590_getpwuid(501,0x9999)==&account&&hit==0&&bypass==1);
 assert(p1590_getpwuid(501,admitted_pc)==&account&&!cache.policy.confirmed);
 assert(p1590_getpwuid(501,admitted_pc)==&account&&cache.policy.confirmed&&shadow==1);
 unsigned calls=real_calls;
 for(unsigned i=0;i<P1590_REFRESH;i++){struct passwd *p=p1590_getpwuid(501,admitted_pc);assert(p!=&account&&!strcmp(p->pw_name,"mobile")&&p->pw_uid==501);}
 assert(real_calls==calls&&hit==P1590_REFRESH);
 assert(p1590_getpwuid(501,admitted_pc)==&account&&real_calls==calls+1);
 now+=P1590_TTL_TICKS;assert(p1590_getpwuid(501,admitted_pc)==&account);
 account.pw_name="changed";now+=P1590_TTL_TICKS;assert(p1590_getpwuid(501,admitted_pc)==&account&&!enabled&&mismatch==1);
 reset();override_on=1;assert(p1590_getpwuid(501,admitted_pc)==&account&&eligible==0);
 reset();effective=502;assert(p1590_getpwuid(501,admitted_pc)==&account&&eligible==0);
 reset();not_found=1;assert(!p1590_getpwuid(501,admitted_pc)&&!cache.policy.valid);
 reset();account.pw_passwd="not-a-placeholder";assert(p1590_getpwuid(501,admitted_pc)==&account&&!cache.policy.valid);
 reset();changed_errno=1;assert(p1590_getpwuid(501,admitted_pc)==&account&&errno==EIO&&!cache.policy.valid);
 reset();now=50ull*26000000ull;assert(p1590_getpwuid(501,admitted_pc)==&account&&ended==1&&eligible==0);
 puts("PASS P1590 actual adapter mock: two positive matches, TTL, refresh, mismatch, caller, override and failure gates");
 return 0;
}
`;
if(process.argv[2])fs.writeFileSync(process.argv[2],fixture);
console.log('PASS P1590 cache/source contract');
