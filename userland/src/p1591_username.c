/* P1591 replaces the failed P1590 passwd-cache adapter, not the GNSS shim.
 * Old CF source documents the Copy ownership and possible USER fallback.
 * Require actual positive getpwuid witness during original CFCopyUserName,
 * same result twice, exact 20F66 UUID/callsite and stable nonoverride identity.
 * No credential fields other than uid and username are read, no passwd
 * result is altered, and no text/GOT patch is attempted. */
#include "p1591_username_policy.h"
#include <CoreFoundation/CoreFoundation.h>
#include <pwd.h>
#include <errno.h>
#include <unistd.h>
#include <pthread.h>
#include <dlfcn.h>
#include <mach-o/loader.h>
#include <mach/mach_time.h>
#include <sys/sysctl.h>
#include <stdio.h>
#include <string.h>

extern const struct mach_header_64 *_NSGetMachExecuteHeader(void);
extern CFStringRef CFCopyUserName(void) __attribute__((weak_import));
static const unsigned char loc_uuid[16]={0x9d,0x82,0xfa,0x3b,0xf3,0xc7,0x35,0x5c,0xb6,0x96,0xe2,0x35,0x71,0x8b,0xea,0x1c};
static const unsigned char cf_uuid[16]={0x14,0xb7,0x35,0x72,0xa1,0xbc,0x3c,0x77,0xa5,0x8a,0xa6,0x4a,0x28,0x66,0x3d,0x46};
typedef int (*ugid_fn)(uid_t *,gid_t *);
static ugid_fn get_override;
static uintptr_t cf_base,sites[3];
static unsigned enabled,closed,observer_only;
static uint64_t calls,eligible,hits,misses,confirmed,refused,low_uid,other_uid,observer_calls,contended;
static pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER;
static struct p1591_policy policy;
static CFStringRef saved;
static int saved_errno;
static bool inflight;
struct probe {uid_t uid;unsigned count;bool positive;char name[128];};
static _Thread_local struct probe *active;
static bool uuid_matches(const struct mach_header_64 *h,const unsigned char expected[16],unsigned filetype){
 if(!h||h->magic!=MH_MAGIC_64||h->filetype!=filetype||h->ncmds>1024||h->sizeofcmds>1024*1024)return false;
 const unsigned char *p=(const unsigned char *)(h+1),*end=p+h->sizeofcmds;
 for(unsigned i=0;i<h->ncmds&&(size_t)(end-p)>=sizeof(struct load_command);i++){
  const struct load_command *c=(const struct load_command *)p;
  if(c->cmdsize<sizeof(*c)||c->cmdsize>(size_t)(end-p))return false;
  if(c->cmd==LC_UUID&&c->cmdsize>=sizeof(struct uuid_command))return !memcmp(((const struct uuid_command *)c)->uuid,expected,16);
  p+=c->cmdsize;
 }
 return false;
}
#define GET(v) __atomic_load_n(&(v),__ATOMIC_RELAXED)
#define ADD(v) __atomic_add_fetch(&(v),1,__ATOMIC_RELAXED)
static void report(const char *reason){
 int err=errno;char line[380];
 int n=snprintf(line,sizeof(line),"p1591-username: at=%llu pid=%d enabled=%u calls=%llu eligible=%llu hit=%llu miss=%llu confirmed=%llu refused=%llu observer=%llu low_uid=%llu other_uid=%llu contention=%llu reason=%s\n",
 (unsigned long long)mach_absolute_time(),getpid(),GET(enabled),(unsigned long long)GET(calls),(unsigned long long)GET(eligible),(unsigned long long)GET(hits),(unsigned long long)GET(misses),(unsigned long long)GET(confirmed),(unsigned long long)GET(refused),(unsigned long long)GET(observer_calls),(unsigned long long)GET(low_uid),(unsigned long long)GET(other_uid),(unsigned long long)GET(contended),reason);
 if(n>0&&(size_t)n<sizeof(line))(void)write(2,line,(size_t)n);
 errno=err;
}
static bool boot_enabled(void){
 int rev=0;size_t n=sizeof(rev);
 if(sysctlbyname("kern.hakios.p1591_revision",&rev,&n,NULL,0)||n!=sizeof(rev)||rev!=1591)return false;
 char args[4096]={0};n=sizeof(args)-1;
 if(sysctlbyname("kern.bootargs",args,&n,NULL,0)||n>=sizeof(args))return false;
 args[n]=0;const char *p=args;
 while((p=strstr(p,"c68=1"))){if((p==args||p[-1]==' ')&&(p[5]==0||p[5]==' '))return true;p++;}
 return false;
}
static bool verified_call(uintptr_t pc,uintptr_t fn){
 uint32_t word;memcpy(&word,(const void *)(pc-4),4);
 if((word&0xfc000000u)==0x94000000u){
  int32_t delta=(int32_t)((word&0x03ffffffu)<<6)>>4;
  return pc-4+(intptr_t)delta==fn;
 }
 /* Indirect call is admitted only at the already observed exact return PC. */
 return (word&0xfffffc1fu)==0xd63f0000u;
}
__attribute__((constructor)) static void p1591_init(void){
 if(!boot_enabled()||!uuid_matches(_NSGetMachExecuteHeader(),loc_uuid,MH_EXECUTE))return;
 void *fn=dlsym(RTLD_DEFAULT,"CFCopyUserName");Dl_info info={0};
 get_override=(ugid_fn)dlsym(RTLD_DEFAULT,"pthread_getugid_np");
 if(!fn||!CFCopyUserName||!get_override||!dladdr(fn,&info)||!uuid_matches(info.dli_fbase,cf_uuid,MH_DYLIB)||
    (uintptr_t)fn-(uintptr_t)info.dli_fbase!=0xbb8acu){report("uuid_abi_refused");return;}
 cf_base=(uintptr_t)info.dli_fbase;
 const unsigned offsets[3]={0x710a8,0x7e4cc,0x94084};unsigned admitted=0;
 for(unsigned i=0;i<3;i++)if(verified_call(cf_base+offsets[i],(uintptr_t)fn)){sites[i]=cf_base+offsets[i];admitted++;}
 if(!admitted){report("callsite_refused");return;}
 __atomic_store_n(&enabled,1,__ATOMIC_RELEASE);report("admitted_cf_copy");
}
/* No new syscalls in the getpwuid path; observe only the original return
 * during a qualified CF call. When CF internal binding bypasses us, emit
 * one aggregate witness and retain the unmodified libc result. */
static struct passwd *p1591_getpwuid(uid_t uid){
 struct passwd *r=getpwuid(uid);int err=errno;
 if(!GET(enabled)){errno=err;return r;}
 uintptr_t pc=(uintptr_t)__builtin_extract_return_addr(__builtin_return_address(0));
 if(pc!=cf_base+0xbb8e8u){errno=err;return r;}
 if(mach_absolute_time()>=50ull*26000000ull&&!active){
  if(!GET(calls)&&!__atomic_exchange_n(&closed,1,__ATOMIC_RELAXED)){
   __atomic_store_n(&enabled,0,__ATOMIC_RELEASE);report("observer_window_closed");
  }
  errno=err;return r;
 }
 if(uid<501)ADD(low_uid);else ADD(other_uid);
 uint64_t observed=ADD(observer_calls);
 struct probe *p=active;
 if(p){
  if(++p->count==1&&uid==p->uid&&r&&r->pw_uid==uid&&r->pw_name&&r->pw_name[0]){
   size_t n=strnlen(r->pw_name,sizeof(p->name));
   if(n<sizeof(p->name)){memcpy(p->name,r->pw_name,n+1);p->positive=true;}
  }else p->positive=false;
 }else if(!GET(calls)&&(!__atomic_exchange_n(&observer_only,1,__ATOMIC_RELAXED)||!(observed&(observed-1))))report("original_cf_not_interposed_yet");
 errno=err;return r;
}
static bool key_now(struct p1591_key *k){
 uid_t u=0;gid_t g=0;errno=0;
 if(get_override(&u,&g)!=-1||errno!=ESRCH)return false;
 uid_t eu=geteuid();gid_t eg=getegid();
 if(getuid()!=eu||getgid()!=eg)return false;
 *k=(struct p1591_key){eu,eg,(uintptr_t)pthread_self(),0};return true;
}
static CFStringRef p1591_copy(void){
 int incoming=errno;uintptr_t pc=(uintptr_t)__builtin_extract_return_addr(__builtin_return_address(0));
 if(!__atomic_load_n(&enabled,__ATOMIC_ACQUIRE)||active){errno=incoming;return CFCopyUserName();}
 uint64_t now=mach_absolute_time();
 if(now>=50ull*26000000ull){
  if(!__atomic_exchange_n(&closed,1,__ATOMIC_RELAXED)){
   __atomic_store_n(&enabled,0,__ATOMIC_RELEASE);report("window_closed");
   if(!pthread_mutex_trylock(&lock)){CFStringRef old=saved;saved=NULL;policy.disabled=true;pthread_mutex_unlock(&lock);if(old)CFRelease(old);}
  }
  errno=incoming;return CFCopyUserName();
 }
 if(now<24ull*26000000ull||!pc||(pc!=sites[0]&&pc!=sites[1]&&pc!=sites[2])){errno=incoming;return CFCopyUserName();}
 ADD(calls);
 /* One serialized pilot. Contenders run the real API without any extra
  * credential checks. Never hold the lock across the actual CF lookup. */
 if(pthread_mutex_trylock(&lock)){ADD(contended);errno=incoming;return CFCopyUserName();}
 if(policy.disabled||inflight||!GET(enabled)){pthread_mutex_unlock(&lock);errno=incoming;return CFCopyUserName();}
 if(policy.streak>=P1591_MAX_MISSES){
  policy.disabled=true;CFStringRef stale=saved;saved=NULL;
  __atomic_store_n(&enabled,0,__ATOMIC_RELEASE);pthread_mutex_unlock(&lock);
  if(stale){CFRelease(stale);}
  report("circuit_breaker");errno=incoming;return CFCopyUserName();
 }
 inflight=true;pthread_mutex_unlock(&lock);
 struct p1591_key key={0},after={0};
 bool stable=key_now(&key);key.incoming=incoming;
 CFStringRef old=NULL,out=NULL;
 pthread_mutex_lock(&lock);
 now=mach_absolute_time();
 if(stable&&GET(enabled)&&now<50ull*26000000ull&&p1591_reuse(&policy,key,now)&&saved){
  out=(CFStringRef)CFRetain(saved);int cached_errno=saved_errno;p1591_hit(&policy);inflight=false;
  uint64_t n=ADD(hits);ADD(eligible);pthread_mutex_unlock(&lock);
  if(n==1||!(n&(n-1)))report("hit");
  errno=cached_errno;return out;
 }
 bool trial=GET(enabled)&&now<50ull*26000000ull&&p1591_miss(&policy);
 if(!trial){
  policy.disabled=true;old=saved;saved=NULL;inflight=false;
  __atomic_store_n(&enabled,0,__ATOMIC_RELEASE);pthread_mutex_unlock(&lock);
  if(old){CFRelease(old);}
  report(now>=50ull*26000000ull?"window_closed":"circuit_breaker");errno=incoming;return CFCopyUserName();
 }
 ADD(eligible);uint64_t n=ADD(misses);pthread_mutex_unlock(&lock);
 struct probe probe={.uid=key.uid};
 if(stable)active=&probe;
 errno=incoming;CFStringRef real=CFCopyUserName();int result_errno=errno;active=NULL;
 char value[128];
 bool positive=stable&&probe.count==1&&probe.positive&&real&&CFGetTypeID(real)==CFStringGetTypeID()&&
   CFStringGetCString(real,value,sizeof(value),kCFStringEncodingUTF8)&&!strcmp(value,probe.name)&&
   (result_errno==incoming||result_errno==ESRCH)&&key_now(&after);
 after.incoming=incoming;positive=positive&&p1591_same(key,after);
 CFStringRef copy=positive?CFStringCreateCopy(kCFAllocatorDefault,real):NULL;
 pthread_mutex_lock(&lock);
 bool comparable=saved&&policy.valid&&p1591_same(policy.key,key);
 bool equal=comparable&&copy&&saved_errno==result_errno&&CFEqual(saved,copy);
 if(comparable&&!equal){
  policy.disabled=true;__atomic_store_n(&enabled,0,__ATOMIC_RELEASE);
 }
 old=saved;saved=NULL;policy.valid=false;
 if(copy&&!policy.disabled&&GET(enabled)&&mach_absolute_time()<50ull*26000000ull){
  saved=copy;copy=NULL;saved_errno=result_errno;p1591_fill(&policy,key,mach_absolute_time(),equal);if(equal)ADD(confirmed);
 }else ADD(refused);
 inflight=false;bool disabled=policy.disabled;pthread_mutex_unlock(&lock);
 if(old){CFRelease(old);}
 if(copy){CFRelease(copy);}
 if(disabled||n==1||!(n&(n-1)))report(disabled?"shadow_mismatch_disabled":positive?"positive_refresh":"witness_refused");
 errno=result_errno;return real;
}
__attribute__((used,section("__DATA,__interpose"))) static const struct {const void *replacement,*original;} p1591_interpose[]={
 {(const void *)p1591_copy,(const void *)CFCopyUserName},
 {(const void *)p1591_getpwuid,(const void *)getpwuid}
};
