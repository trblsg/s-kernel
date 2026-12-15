/* P1588 one-shot address provenance. No hooks, threads, suspensions,
 * stack reads or changes to any daemon. Exact task ID joins IRQ/stack rows.
 * The extra library is built for starlte only and inert outside c68. */
#include <mach-o/dyld.h>
#include <mach-o/loader.h>
#include <sys/sysctl.h>
#include <mach/mach_time.h>
#include <dlfcn.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static bool enabled(void){
    int rev=0;size_t n=sizeof(rev);
    if(sysctlbyname("kern.hakios.p1588_revision",&rev,&n,NULL,0)||n!=sizeof(rev)||rev!=1588)return false;
    char args[4096]={0};n=sizeof(args)-1;
    if(sysctlbyname("kern.bootargs",args,&n,NULL,0)||n>=sizeof(args))return false;
    args[n]=0;const char *p=args;
    while((p=strstr(p,"c68=1"))!=NULL){
        if((p==args||p[-1]==' ')&&(p[5]==0||p[5]==' '))return true;
        p++;
    }
    return false;
}
static void uuid_hex(char out[33],const unsigned char in[16]){
    static const char h[]="0123456789abcdef";
    for(unsigned i=0;i<16;i++){out[2*i]=h[in[i]>>4];out[2*i+1]=h[in[i]&15];}out[32]=0;
}
__attribute__((constructor)) static void p1588_image_map(void){
    if(!enabled())return;
    uint64_t id=0;size_t n=sizeof(id);
    if(sysctlbyname("kern.hakios.p1588_task_identity",&id,&n,NULL,0)||n!=sizeof(id))id=0;
    const struct mach_header_64 *mh=(const struct mach_header_64 *)_dyld_get_image_header(0);
    uint64_t base=0,size=0,unslid=0;unsigned char uuid[16]={0},cache_uuid[16]={0};
    if(mh && mh->magic==MH_MAGIC_64 && mh->ncmds<=1024 && mh->sizeofcmds<=1024*1024){
        const unsigned char *p=(const unsigned char *)(mh+1),*end=p+mh->sizeofcmds;
        intptr_t slide=_dyld_get_image_vmaddr_slide(0);
        for(uint32_t i=0;i<mh->ncmds && (size_t)(end-p)>=sizeof(struct load_command);i++){
            const struct load_command *lc=(const struct load_command *)p;
            if(lc->cmdsize<sizeof(*lc)||lc->cmdsize>(size_t)(end-p))break;
            if(lc->cmd==LC_UUID && lc->cmdsize>=sizeof(struct uuid_command))memcpy(uuid,((const struct uuid_command *)lc)->uuid,16);
            if(lc->cmd==LC_SEGMENT_64 && lc->cmdsize>=sizeof(struct segment_command_64)){
                const struct segment_command_64 *s=(const struct segment_command_64 *)lc;
                if(!strncmp(s->segname,"__TEXT",16)){unslid=s->vmaddr;base=s->vmaddr+(uint64_t)slide;size=s->vmsize;}
            }
            p+=lc->cmdsize;
        }
    }
    typedef const void *(*range_fn)(size_t *);
    typedef bool (*uuid_fn)(unsigned char *);
    range_fn range=(range_fn)dlsym(RTLD_DEFAULT,"_dyld_get_shared_cache_range");
    uuid_fn getuuid=(uuid_fn)dlsym(RTLD_DEFAULT,"_dyld_get_shared_cache_uuid");
    size_t cache_size=0;const void *cache=range?range(&cache_size):NULL;
    bool cache_ok=cache && cache_size && getuuid && getuuid(cache_uuid);
    char u[33],cu[33],line[420];uuid_hex(u,uuid);uuid_hex(cu,cache_uuid);
    const char *name=getprogname();
    int len=snprintf(line,sizeof(line),"p1588-image: pid=%d identity=%llu at=%llu proc=%.48s main=%llx main_size=%llx unslid=%llx uuid=%s cache=%llx cache_size=%llx cache_uuid=%s cache_valid=%u scope=main_and_cache_only\n",
        getpid(),(unsigned long long)id,(unsigned long long)mach_absolute_time(),name?name:"?",(unsigned long long)base,(unsigned long long)size,(unsigned long long)unslid,u,
        (unsigned long long)(uintptr_t)cache,(unsigned long long)cache_size,cu,(unsigned)cache_ok);
    if(len>0 && (size_t)len<sizeof(line))(void)write(2,line,(size_t)len);
}
