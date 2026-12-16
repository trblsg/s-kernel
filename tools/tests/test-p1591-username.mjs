import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8').replace(/\r\n/g,'\n');
const src=read('userland/src/p1591_username.c');
assert(!src.includes('pw_passwd')&&!src.includes('pw_gecos')&&src.includes('CFStringCreateCopy'));
assert(src.includes('probe.count==1&&probe.positive')&&src.includes('CFRetain(saved)'));
assert(src.includes('policy.streak>=P1591_MAX_MISSES')&&src.includes('verified_call'));
assert(!read('userland/build.sh').includes('src/inject_locationd.c src/p1591_username.c')); // retired; historical portable fixture only
assert(!read('userland/build.sh').includes('src/inject_locationd.c src/p1590_location_cache.c'));
const gov=read('drivers/power/exynos/hakios.exynos_cpufreq.c');
assert(gov.includes('p1591_event_pick(event_mask,load,work,')&&gov.includes('pick>=3&&active_event<3'));
assert(gov.indexOf('if(clusters[1].temp_mc>=68000 || clusters[0].temp_mc>=66000)return;',gov.indexOf('static void p1588_tick'))<gov.indexOf('p1591_event_pick(event_mask'));
const policy=read('userland/src/p1591_username_policy.h'),events=read('drivers/power/hakios.p1591_events.h');
const globals=src.slice(src.indexOf('static uintptr_t cf_base'),src.indexOf('static bool uuid_matches'));
const macros=src.slice(src.indexOf('#define GET(v)'),src.indexOf('static void report('));
let impl=src.slice(src.indexOf('static struct passwd *p1591_getpwuid('),src.indexOf('__attribute__((used,section("__DATA,__interpose")))'));
impl=impl.replace('p1591_getpwuid(uid_t uid)','p1591_getpwuid(uid_t uid,uintptr_t mockpc)').replace('p1591_copy(void)','p1591_copy(uintptr_t mockpc)').replaceAll('(uintptr_t)__builtin_extract_return_addr(__builtin_return_address(0))','mockpc');
const fixture=`
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
typedef uint32_t uid_t,gid_t;
typedef int pthread_mutex_t;
#define PTHREAD_MUTEX_INITIALIZER 0
static int pthread_mutex_trylock(pthread_mutex_t *l){if(*l)return 1;*l=1;return 0;}
static int pthread_mutex_lock(pthread_mutex_t *l){assert(!*l);*l=1;return 0;}
static int pthread_mutex_unlock(pthread_mutex_t *l){assert(*l);*l=0;return 0;}
static uintptr_t thread=1;
static uintptr_t pthread_self(void){return thread;}
static uint64_t now=25ull*26000000ull;
static uint64_t mach_absolute_time(void){return now;}
static unsigned override_on,not_found,wrong_uid,changed_errno,real_calls,identity_checks;
static uid_t uid=0;static gid_t gid=0;
static uid_t geteuid(void){identity_checks++;return uid;}
static gid_t getegid(void){return gid;}
static uid_t getuid(void){return uid;}
static gid_t getgid(void){return gid;}
static int get_override(uid_t *u,gid_t *g){*u=uid;*g=gid;if(override_on)return 0;errno=ESRCH;return -1;}
struct passwd {uid_t pw_uid;char *pw_name;};
static struct passwd account={0,"root"};
static struct passwd *getpwuid(uid_t u){real_calls++;if(not_found)return NULL;account.pw_uid=wrong_uid?u+1:u;return &account;}
typedef struct cf {unsigned refs;char name[128];} *CFStringRef;
#define kCFAllocatorDefault 0
#define kCFStringEncodingUTF8 0
static CFStringRef make(const char *s){CFStringRef r=calloc(1,sizeof(*r));assert(r);r->refs=1;assert(strlen(s)<128);strcpy(r->name,s);return r;}
static void *CFRetain(CFStringRef r){assert(r&&r->refs);r->refs++;return r;}
static void CFRelease(CFStringRef r){assert(r&&r->refs);if(!--r->refs)free(r);}
static unsigned CFGetTypeID(CFStringRef r){return r?1:0;}
static unsigned CFStringGetTypeID(void){return 1;}
static bool CFStringGetCString(CFStringRef r,char *s,size_t n,int enc){(void)enc;if(strlen(r->name)>=n)return false;strcpy(s,r->name);return true;}
static CFStringRef CFStringCreateCopy(int alloc,CFStringRef r){(void)alloc;return make(r->name);}
static bool CFEqual(CFStringRef a,CFStringRef b){return !strcmp(a->name,b->name);}
static size_t mock_strnlen(const char *s,size_t n){size_t i=0;while(i<n&&s[i])i++;return i;}
#define strnlen mock_strnlen
static void report(const char *why){(void)why;}
static CFStringRef CFCopyUserName(void);
`+policy+'\n'+events+'\n'+globals+'\n'+macros+'\n'+impl+`
static CFStringRef CFCopyUserName(void){
 struct passwd *r=p1591_getpwuid(uid,cf_base+0xbb8e8u);
 if(changed_errno)errno=ESRCH;
 return make(r?r->pw_name:"fallback");
}
static void reset(void){
 if(saved){CFRelease(saved);}
 saved=NULL;memset(&policy,0,sizeof(policy));
 enabled=1;closed=observer_only=0;calls=eligible=hits=misses=confirmed=refused=low_uid=other_uid=observer_calls=contended=0;
 inflight=false;active=NULL;lock=0;cf_base=0x100000;sites[0]=0x1234;sites[1]=sites[2]=0;
 now=25ull*26000000ull;uid=gid=0;thread=1;override_on=not_found=wrong_uid=changed_errno=real_calls=identity_checks=0;account.pw_name="root";errno=0;
}
static void call(void){CFStringRef r=p1591_copy(sites[0]);assert(r);CFRelease(r);}
int main(void){
 reset();call();assert(misses==1&&hits==0&&policy.valid&&!policy.confirmed);
 call();assert(confirmed==1&&policy.confirmed&&real_calls==2);
 for(unsigned i=0;i<P1591_MAX_HITS;i++)call();
 assert(hits==16&&real_calls==2);call();assert(real_calls==3);
 now+=P1591_TTL;call();assert(real_calls==4);
 account.pw_name="changed";now+=P1591_TTL;call();assert(!enabled&&policy.disabled&&saved==NULL);
 reset();not_found=1;for(unsigned i=0;i<33;i++)call();
 assert(misses==32&&!enabled&&hits==0&&confirmed==0&&refused==32&&identity_checks==32);
 unsigned n=identity_checks;for(unsigned i=0;i<50;i++)call();assert(identity_checks==n);
 reset();wrong_uid=1;call();assert(!policy.valid&&refused==1);
 reset();override_on=1;call();assert(!policy.valid&&refused==1);
 reset();changed_errno=1;errno=0;call();assert(errno==ESRCH);errno=0;call();assert(confirmed==1);errno=0;call();assert(hits==1&&errno==ESRCH);
 reset();call();thread=2;call();assert(!hits&&!policy.confirmed);
 reset();CFRelease(p1591_copy(0x999));assert(!identity_checks&&!misses&&real_calls==1);
 reset();p1591_getpwuid(0,cf_base+0xbb8e8u);assert(observer_calls==1&&!calls&&!identity_checks);
 now=50ull*26000000ull;p1591_getpwuid(0,cf_base+0xbb8e8u);assert(!enabled);
 reset();call();call();now=50ull*26000000ull;call();assert(!enabled&&!saved);
 assert(p1591_event_pick(0,500,0,true,true)==1);
 assert(p1591_event_pick(1,500,0,true,true)==2);
 assert(p1591_event_pick(3,693,0,true,true)==0);
 assert(p1591_event_pick(3,50,16,true,true)==3);
 assert(p1591_event_pick(7,400,31,true,true)==0);
 assert(p1591_event_pick(7,50,32,true,true)==4);
 assert(p1591_event_pick(15,900,900,true,true)==0);
 assert(p1591_event_pick(3,900,900,true,false)==0);
 puts("PASS P1591 actual adapter mock, ownership, positive witness, errno, TTL, breaker, observer-only and reserved events");
 return 0;
}
`;
if(process.argv[2])fs.writeFileSync(process.argv[2],fixture);
console.log('PASS P1591 username and event source contract');
