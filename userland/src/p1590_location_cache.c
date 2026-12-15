/* P1590: experimental, boot-only, narrow getpwuid interpose. No bypass of
 * authentication/authorization: only the exact observed CFCopyUserName
 * return PC in the pinned 20F66 CoreFoundation UUID may reuse a real result.
 * All other calls and all failures follow the original libc path. */
#include "p1590_user_cache.h"
#include <pwd.h>
#include <errno.h>
#include <unistd.h>
#include <pthread.h>
#include <dlfcn.h>
#include <mach-o/loader.h>
#include <mach/mach_time.h>
#include <sys/sysctl.h>
#include <stdio.h>
#include <stdlib.h>

extern const struct mach_header_64 *_NSGetMachExecuteHeader(void);
static const unsigned char loc_uuid[16]={0x9d,0x82,0xfa,0x3b,0xf3,0xc7,0x35,0x5c,0xb6,0x96,0xe2,0x35,0x71,0x8b,0xea,0x1c};
static const unsigned char cf_uuid[16]={0x14,0xb7,0x35,0x72,0xa1,0xbc,0x3c,0x77,0xa5,0x8a,0xa6,0x4a,0x28,0x66,0x3d,0x46};
typedef int (*ugid_fn)(uid_t *,gid_t *);
static ugid_fn get_override;
static uintptr_t admitted_pc;
static unsigned enabled,refused,ended;
static uint64_t all,eligible,hit,miss,shadow,mismatch,bypass;
struct local_cache {
    struct p1590_policy policy;
    struct passwd value;
    char name[128],passwd[8],class_name[128],gecos[512],dir[512],shell[512];
};
static _Thread_local struct local_cache cache;
static bool uuid_matches(const struct mach_header_64 *h,const unsigned char expected[16],unsigned filetype){
    if(!h||h->magic!=MH_MAGIC_64||h->filetype!=filetype||h->ncmds>1024||h->sizeofcmds>1024*1024)return false;
    const unsigned char *p=(const unsigned char *)(h+1),*end=p+h->sizeofcmds;
    for(unsigned i=0;i<h->ncmds && (size_t)(end-p)>=sizeof(struct load_command);i++){
        const struct load_command *c=(const struct load_command *)p;
        if(c->cmdsize<sizeof(*c)||c->cmdsize>(size_t)(end-p))return false;
        if(c->cmd==LC_UUID&&c->cmdsize>=sizeof(struct uuid_command))
            return !memcmp(((const struct uuid_command *)c)->uuid,expected,16);
        p+=c->cmdsize;
    }
    return false;
}
static void report(const char *reason){
    char line[300];int saved=errno;
    int n=snprintf(line,sizeof(line),"p1590-user-cache: pid=%d at=%llu enabled=%u calls=%llu eligible=%llu hit=%llu miss=%llu shadow=%llu mismatch=%llu bypass=%llu reason=%s\n",
        getpid(),(unsigned long long)mach_absolute_time(),__atomic_load_n(&enabled,__ATOMIC_RELAXED),
        (unsigned long long)__atomic_load_n(&all,__ATOMIC_RELAXED),(unsigned long long)__atomic_load_n(&eligible,__ATOMIC_RELAXED),
        (unsigned long long)__atomic_load_n(&hit,__ATOMIC_RELAXED),(unsigned long long)__atomic_load_n(&miss,__ATOMIC_RELAXED),
        (unsigned long long)__atomic_load_n(&shadow,__ATOMIC_RELAXED),(unsigned long long)__atomic_load_n(&mismatch,__ATOMIC_RELAXED),
        (unsigned long long)__atomic_load_n(&bypass,__ATOMIC_RELAXED),reason);
    if(n>0&&(size_t)n<sizeof(line))(void)write(2,line,(size_t)n);
    errno=saved;
}
static bool boot_enabled(void){
    int rev=0;size_t n=sizeof(rev);
    if(sysctlbyname("kern.hakios.p1590_revision",&rev,&n,NULL,0)||n!=sizeof(rev)||rev!=1590)return false;
    char args[4096]={0};n=sizeof(args)-1;
    if(sysctlbyname("kern.bootargs",args,&n,NULL,0)||n>=sizeof(args))return false;
    args[n]=0;
    const char *p=args;
    while((p=strstr(p,"c68=1"))){
        if((p==args||p[-1]==' ')&&(p[5]==0||p[5]==' '))return true;
        p++;
    }
    return false;
}
/* Verify the actual executable and CF image UUID, the exported function
 * address and the ARM64 call instruction preceding the witnessed return PC.
 * An interposer not reached from this exact site is a measured no-op. */
__attribute__((constructor)) static void p1590_cache_init(void){
    if(!boot_enabled()||!uuid_matches(_NSGetMachExecuteHeader(),loc_uuid,MH_EXECUTE))return;
    void *fn=dlsym(RTLD_DEFAULT,"CFCopyUserName");
    Dl_info info={0};
    get_override=(ugid_fn)dlsym(RTLD_DEFAULT,"pthread_getugid_np");
    if(!fn||!get_override||!dladdr(fn,&info)||!uuid_matches(info.dli_fbase,cf_uuid,MH_DYLIB)||
        (uintptr_t)fn-(uintptr_t)info.dli_fbase!=0xbb8acu){
        report("identity_refused");return;
    }
    uintptr_t pc=(uintptr_t)info.dli_fbase+0xbb8e8u;
    uint32_t call=0;memcpy(&call,(const void *)(pc-4),sizeof(call));
    if((call&0xfc000000u)!=0x94000000u && (call&0xfffffc1fu)!=0xd63f0000u){
        report("callsite_refused");return;
    }
    admitted_pc=pc;
    __atomic_store_n(&enabled,1,__ATOMIC_RELEASE);
    report("admitted_exact_uuid_pc");
}
static bool copy_string(char *to,size_t cap,const char *from,char **out){
    if(!from){*out=NULL;return true;}
    size_t n=strnlen(from,cap);if(n>=cap)return false;
    memcpy(to,from,n+1);*out=to;return true;
}
static bool save_positive(struct local_cache *c,const struct passwd *v){
    if(!v||!v->pw_name||!v->pw_name[0])return false;
    /* Never retain a non-placeholder password field. */
    if(v->pw_passwd && strcmp(v->pw_passwd,"") && strcmp(v->pw_passwd,"*") && strcmp(v->pw_passwd,"x"))return false;
    c->value=*v;
    return copy_string(c->name,sizeof(c->name),v->pw_name,&c->value.pw_name)&&
        copy_string(c->passwd,sizeof(c->passwd),v->pw_passwd,&c->value.pw_passwd)&&
        copy_string(c->class_name,sizeof(c->class_name),v->pw_class,&c->value.pw_class)&&
        copy_string(c->gecos,sizeof(c->gecos),v->pw_gecos,&c->value.pw_gecos)&&
        copy_string(c->dir,sizeof(c->dir),v->pw_dir,&c->value.pw_dir)&&
        copy_string(c->shell,sizeof(c->shell),v->pw_shell,&c->value.pw_shell);
}
static bool same_string(const char *a,const char *b){return a&&b?!strcmp(a,b):a==b;}
static bool same_positive(const struct passwd *a,const struct passwd *b){
    return a&&b&&a->pw_uid==b->pw_uid&&a->pw_gid==b->pw_gid&&
        a->pw_change==b->pw_change&&a->pw_expire==b->pw_expire&&
        same_string(a->pw_name,b->pw_name)&&same_string(a->pw_passwd,b->pw_passwd)&&
        same_string(a->pw_class,b->pw_class)&&same_string(a->pw_gecos,b->pw_gecos)&&
        same_string(a->pw_dir,b->pw_dir)&&same_string(a->pw_shell,b->pw_shell);
}
static bool stable_key(uid_t uid,struct p1590_key *key){
    uid_t u=0;gid_t g=0;
    errno=0;
    int rc=get_override(&u,&g);
    if(rc!=-1||errno!=ESRCH)return false; /* no thread override */
    uid_t euid=geteuid();gid_t egid=getegid();
    if(uid!=euid)return false;
    *key=(struct p1590_key){uid,euid,egid};return true;
}
static struct passwd *p1590_getpwuid(uid_t uid){
    int incoming=errno;
    uint64_t count=__atomic_add_fetch(&all,1,__ATOMIC_RELAXED);
    uintptr_t caller=(uintptr_t)__builtin_extract_return_addr(__builtin_return_address(0));
    uint64_t now=mach_absolute_time();
    if(!__atomic_load_n(&enabled,__ATOMIC_ACQUIRE)||__atomic_load_n(&refused,__ATOMIC_RELAXED)){errno=incoming;return getpwuid(uid);}
    if(
       caller!=admitted_pc||now<24000ull*26000ull||now>=50000ull*26000ull){
        cache.policy.valid=false;
        __atomic_fetch_add(&bypass,1,__ATOMIC_RELAXED);
        if(now>=50000ull*26000ull){if(!__atomic_exchange_n(&ended,1,__ATOMIC_ACQ_REL))report("window_closed");}
        else if(count==1||(count&(count-1))==0)report("bypass");
        errno=incoming;return getpwuid(uid);
    }
    struct p1590_key key={0};
    if(!stable_key(uid,&key)){
        cache.policy.valid=false;__atomic_fetch_add(&bypass,1,__ATOMIC_RELAXED);
        if(count==1||(count&(count-1))==0)report("identity_bypass");
        errno=incoming;return getpwuid(uid);
    }
    uint64_t n=__atomic_add_fetch(&eligible,1,__ATOMIC_RELAXED);
    if(p1590_reuse(&cache.policy,key,now,true)){
        cache.policy.hits++;
        uint64_t hits=__atomic_add_fetch(&hit,1,__ATOMIC_RELAXED);
        if(hits==1||(n&(n-1))==0)report("hit");
        errno=incoming;return &cache.value;
    }
    /* Refresh at expiry or after 16 hits; mismatch permanently disables
     * reuse, including negative results. Never extend a hit's lifetime. */
    bool compare=cache.policy.valid&&p1590_same_key(cache.policy.key,key);
    cache.policy.valid=false;__atomic_fetch_add(&miss,1,__ATOMIC_RELAXED);
    errno=incoming;struct passwd *real=getpwuid(uid);int real_errno=errno;
    if(compare){
        __atomic_fetch_add(&shadow,1,__ATOMIC_RELAXED);
        if(!same_positive(&cache.value,real)){
            __atomic_fetch_add(&mismatch,1,__ATOMIC_RELAXED);
            __atomic_store_n(&refused,1,__ATOMIC_RELEASE);
            __atomic_store_n(&enabled,0,__ATOMIC_RELEASE);
            report("shadow_mismatch_disabled");errno=real_errno;return real;
        }
    }
    struct p1590_key after={0};
    bool stable=real&&real->pw_uid==uid&&real_errno==incoming&&stable_key(uid,&after)&&p1590_same_key(key,after);
    if(stable&&save_positive(&cache,real)){
        p1590_fill(&cache.policy,key,mach_absolute_time());
        cache.policy.confirmed=compare;
    }
    if(n==1||(n&(n-1))==0)report("refresh");
    errno=real_errno;return real;
}
__attribute__((used,section("__DATA,__interpose"))) static const struct {const void *replacement,*original;} p1590_interpose[]={
    {(const void *)p1590_getpwuid,(const void *)getpwuid}
};
