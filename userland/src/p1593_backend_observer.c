/* P1593: at most 128 actual returns at the verified CF caller.
 * No cache, retry, credentials syscall, account content, pointer retention,
 * alternate lookup or mutation of the original result/errno. */
#include <pwd.h>
#include <errno.h>
#include <unistd.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <dlfcn.h>
#include <mach-o/loader.h>
#include <mach/mach_time.h>
#include <sys/sysctl.h>
extern const struct mach_header_64 *_NSGetMachExecuteHeader(void);
static const unsigned char loc_uuid[16]={0x9d,0x82,0xfa,0x3b,0xf3,0xc7,0x35,0x5c,0xb6,0x96,0xe2,0x35,0x71,0x8b,0xea,0x1c};
static const unsigned char cf_uuid[16]={0x14,0xb7,0x35,0x72,0xa1,0xbc,0x3c,0x77,0xa5,0x8a,0xa6,0x4a,0x28,0x66,0x3d,0x46};
static uintptr_t admitted_pc;
static unsigned enabled,claimed,done,uid_bins[4],nulls,esrch,othererr,closed;
static bool uuid_matches(const struct mach_header_64 *h,const unsigned char expected[16],unsigned type){
    if(!h||h->magic!=MH_MAGIC_64||h->filetype!=type||h->ncmds>1024||h->sizeofcmds>1024*1024)return false;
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
#define P1593_READ(x) __atomic_load_n(&(x),__ATOMIC_RELAXED)
static void report(const char *reason){
    char line[300];int saved=errno;
    int n=snprintf(line,sizeof(line),"p1593-backend: pid=%d at=%llu sampled=%u root=%u system=%u mobile=%u other=%u nulls=%u esrch=%u othererr=%u reason=%s scope=exact_cf_return_sample_not_backend_selection\n",
        getpid(),(unsigned long long)mach_absolute_time(),P1593_READ(done),P1593_READ(uid_bins[0]),P1593_READ(uid_bins[1]),P1593_READ(uid_bins[2]),P1593_READ(uid_bins[3]),P1593_READ(nulls),P1593_READ(esrch),P1593_READ(othererr),reason);
    if(n>0&&(size_t)n<sizeof(line))(void)write(2,line,(size_t)n);
    errno=saved;
}
static bool boot_enabled(void){
    int rev=0;size_t n=sizeof(rev);char args[4096]={0};
    if(sysctlbyname("kern.hakios.p1593_revision",&rev,&n,NULL,0)||n!=sizeof(rev)||rev!=1593)return false;
    n=sizeof(args)-1;if(sysctlbyname("kern.bootargs",args,&n,NULL,0)||n>=sizeof(args))return false;
    args[n]=0;const char *p=args;
    while((p=strstr(p,"c68=1"))){if((p==args||p[-1]==' ')&&(p[5]==0||p[5]==' '))return true;p++;}
    return false;
}
__attribute__((constructor)) static void p1593_observer_init(void){
    if(!boot_enabled()||!uuid_matches(_NSGetMachExecuteHeader(),loc_uuid,MH_EXECUTE))return;
    void *fn=dlsym(RTLD_DEFAULT,"CFCopyUserName");Dl_info d={0};
    if(!fn||!dladdr(fn,&d)||!uuid_matches(d.dli_fbase,cf_uuid,MH_DYLIB)||(uintptr_t)fn-(uintptr_t)d.dli_fbase!=0xbb8acu){
        report("image_refused");return;
    }
    uintptr_t pc=(uintptr_t)d.dli_fbase+0xbb8e8u;uint32_t call=0;
    memcpy(&call,(const void *)(pc-4),4);
    if((call&0xfc000000u)!=0x94000000u&&(call&0xfffffc1fu)!=0xd63f0000u){report("callsite_refused");return;}
    admitted_pc=pc;__atomic_store_n(&enabled,1,__ATOMIC_RELEASE);report("admitted");
}
/* This pure accounting helper is also compiled in the host fixture.
 * Do not inspect any passwd fields, even when original returned nonnull. */
static unsigned p1593_uid_class(unsigned uid){return uid==0?0:uid<501?1:uid==501?2:3;}
static bool p1593_ticket(void){
    unsigned n=P1593_READ(claimed);
    while(n<128){
        if(__atomic_compare_exchange_n(&claimed,&n,n+1,false,__ATOMIC_RELAXED,__ATOMIC_RELAXED))return true;
    }
    return false;
}
static unsigned p1593_count(unsigned uid,bool success,int result_errno){
    __atomic_fetch_add(&uid_bins[p1593_uid_class(uid)],1,__ATOMIC_RELAXED);
    if(!success){
        __atomic_fetch_add(&nulls,1,__ATOMIC_RELAXED);
        if(result_errno==ESRCH)__atomic_fetch_add(&esrch,1,__ATOMIC_RELAXED);
        else if(result_errno)__atomic_fetch_add(&othererr,1,__ATOMIC_RELAXED);
    }
    return __atomic_add_fetch(&done,1,__ATOMIC_ACQ_REL);
}
static struct passwd *p1593_getpwuid(uid_t uid){
    int incoming=errno;
    if(!__atomic_load_n(&enabled,__ATOMIC_ACQUIRE)){errno=incoming;return getpwuid(uid);}
    uintptr_t caller=(uintptr_t)__builtin_extract_return_addr(__builtin_return_address(0));
    uint64_t at=mach_absolute_time();
    bool take=caller==admitted_pc&&at>=24ull*26000000ull&&at<50ull*26000000ull&&p1593_ticket();
    if(at>=50ull*26000000ull&&!__atomic_exchange_n(&closed,1,__ATOMIC_ACQ_REL)){
        __atomic_store_n(&enabled,0,__ATOMIC_RELEASE);report("window_closed");
    }
    errno=incoming;struct passwd *real=getpwuid(uid);int result_errno=errno;
    if(take){
        unsigned n=p1593_count((unsigned)uid,real!=NULL,result_errno);
        if(n==128)__atomic_store_n(&enabled,0,__ATOMIC_RELEASE);
        if(n==1||n==32||n==128)report(n==128?"sample_complete":"sample");
    }
    errno=result_errno;return real;
}
__attribute__((used,section("__DATA,__interpose"))) static const struct {const void *replacement,*original;} p1593_interpose[]={
    {(const void *)p1593_getpwuid,(const void *)getpwuid}
};
