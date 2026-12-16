/* P1589 address provenance: no hook, thread, task suspend, or payload.
 * Existing dyld callback reports bounded non-cache images, by LC_ID_DYLIB.
 * Backboardd embeds this code and invokes it after sensor service startup. */
#include <mach-o/dyld.h>
#include <mach-o/loader.h>
#include <sys/sysctl.h>
#include <mach/mach_time.h>
#include <mach/vm_prot.h>
#include <dlfcn.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static bool enabled(void){
    int rev=0;size_t n=sizeof(rev);
    if(sysctlbyname("kern.hakios.p1592_revision",&rev,&n,NULL,0)||n!=sizeof(rev)||rev!=1592)return false;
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
extern const struct mach_header_64 *_NSGetMachExecuteHeader(void);
struct provenance {uint64_t base,size,unslid;unsigned char uuid[16];char name[96];};
static bool image_info(const struct mach_header_64 *mh,intptr_t slide,struct provenance *m){
    if(!mh||mh->magic!=MH_MAGIC_64||mh->ncmds>1024||mh->sizeofcmds>1024*1024)return false;
    const unsigned char *p=(const unsigned char *)(mh+1),*end=p+mh->sizeofcmds;
    bool uuid=false;
    for(uint32_t i=0;i<mh->ncmds && (size_t)(end-p)>=sizeof(struct load_command);i++){
        const struct load_command *lc=(const struct load_command *)p;
        if(lc->cmdsize<sizeof(*lc)||lc->cmdsize>(size_t)(end-p))return false;
        if(lc->cmd==LC_UUID && lc->cmdsize>=sizeof(struct uuid_command)){
            memcpy(m->uuid,((const struct uuid_command *)lc)->uuid,16);uuid=true;
        }
        if(lc->cmd==LC_SEGMENT_64 && lc->cmdsize>=sizeof(struct segment_command_64)){
            const struct segment_command_64 *s=(const struct segment_command_64 *)lc;
            if(!strncmp(s->segname,"__TEXT",16)){if(mh->filetype==MH_EXECUTE && s->fileoff!=0)return false;m->unslid=s->vmaddr;m->base=s->vmaddr+(uint64_t)slide;m->size=s->vmsize;}
        }
        if(lc->cmd==LC_ID_DYLIB && lc->cmdsize>=sizeof(struct dylib_command)){
            unsigned off=((const struct dylib_command *)lc)->dylib.name.offset;
            if(off<lc->cmdsize){
                const char *str=(const char *)p+off;
                const char *term=memchr(str,0,lc->cmdsize-off);
                if(term){
                    const char *b=str;
                    for(const char *q=str;q<term;q++)if(*q=='/')b=q+1;
                    size_t n=(size_t)(term-b);if(n>=sizeof(m->name))n=sizeof(m->name)-1;
                    for(size_t j=0;j<n;j++){unsigned char c=b[j];m->name[j]=(c>32&&c<127&&c!='='&&c!=';')?c:'_';}
                    m->name[n]=0;
                }
            }
        }
        p+=lc->cmdsize;
    }
    return uuid && m->base && m->size;
}
/* Native Libinfo cache policy witness, once in exact locationd only.
 * No function interposition, cache mutation, lookup, or notification
 * registration. A hidden/non-data export is explicitly unavailable. */
static void p1592_libinfo(const struct provenance *main,uint64_t id){
    static const unsigned char loc[16]={0x9d,0x82,0xfa,0x3b,0xf3,0xc7,0x35,0x5c,0xb6,0x96,0xe2,0x35,0x71,0x8b,0xea,0x1c};
    static const unsigned char info_uuid[16]={0xec,0x39,0xaf,0xfb,0xa7,0xaf,0x3e,0x14,0xaa,0x20,0xdc,0x09,0x08,0xdf,0x89,0x7e};
    if(memcmp(main->uuid,loc,16))return;
    const char *status="symbol_unavailable";unsigned valid=0,value=0;
    void *sym=dlsym(RTLD_DEFAULT,"gL1CacheEnabled");
    Dl_info d={0};struct provenance m={0};
    if(sym){
        status="image_refused";
        if(dladdr(sym,&d)&&d.dli_fbase&&image_info(d.dli_fbase,0,&m)&&!memcmp(m.uuid,info_uuid,16)&&
           !strcmp(m.name,"libsystem_info.dylib")){
            status="segment_refused";
            const struct mach_header_64 *h=(const struct mach_header_64 *)d.dli_fbase;
            const unsigned char *p=(const unsigned char *)(h+1),*end=p+h->sizeofcmds;
            uint64_t a=(uint64_t)(uintptr_t)sym,slide=(uint64_t)(uintptr_t)h-m.unslid;
            for(unsigned i=0;i<h->ncmds&&(size_t)(end-p)>=sizeof(struct load_command);i++){
                const struct load_command *lc=(const struct load_command *)p;
                if(lc->cmdsize<sizeof(*lc)||lc->cmdsize>(size_t)(end-p))break;
                if(lc->cmd==LC_SEGMENT_64&&lc->cmdsize>=sizeof(struct segment_command_64)){
                    const struct segment_command_64 *s=(const struct segment_command_64 *)lc;
                    uint64_t base=s->vmaddr+slide;
                    if((s->initprot&VM_PROT_READ)&&!(s->initprot&VM_PROT_EXECUTE)&&
                       (!strncmp(s->segname,"__DATA",6)||!strncmp(s->segname,"__AUTH",6))&&
                       s->vmsize>=4&&a>=base&&a-base<=s->vmsize-4&&!(a&3u)){
                        memcpy(&value,sym,4);
                        valid=value<=1;status=valid?"observed":"unexpected_value";break;
                    }
                }
                p+=lc->cmdsize;
            }
        }
    }
    char line[240];int n=snprintf(line,sizeof(line),"p1592-libinfo: pid=%d identity=%llu at=%llu valid=%u l1=%u status=%s scope=readonly_export_not_cache_hit\n",getpid(),(unsigned long long)id,(unsigned long long)mach_absolute_time(),valid,valid?value:0,status);
    if(n>0&&(size_t)n<sizeof(line))(void)write(2,line,(size_t)n);
}
static uint64_t map_id,map_main,map_cache,map_cache_size;
static unsigned map_started,map_rows;
static void p1589_added(const struct mach_header *header,intptr_t slide){
    uintptr_t addr=(uintptr_t)header;
    if(!map_id || addr==map_main || (addr>=map_cache && addr-map_cache<map_cache_size))return;
    if(__atomic_load_n(&map_rows,__ATOMIC_RELAXED)>=32)return;
    struct provenance m={0};
    if(!image_info((const struct mach_header_64 *)header,slide,&m) || m.base==map_main ||
       (m.base>=map_cache && m.base-map_cache<map_cache_size))return;
    if(__atomic_fetch_add(&map_rows,1,__ATOMIC_RELAXED)>=32)return;
    char u[33],line[320];uuid_hex(u,m.uuid);
    int len=snprintf(line,sizeof(line),"p1589-module: pid=%d identity=%llu at=%llu base=%llx size=%llx unslid=%llx uuid=%s module=%s scope=dyld_noncache_add\n",
        getpid(),(unsigned long long)map_id,(unsigned long long)mach_absolute_time(),(unsigned long long)m.base,(unsigned long long)m.size,(unsigned long long)m.unslid,u,m.name[0]?m.name:"unknown");
    if(len>0 && (size_t)len<sizeof(line))(void)write(2,line,(size_t)len);
}
void p1589_image_map(void);
void p1589_image_map(void){
    if(!enabled() || __atomic_exchange_n(&map_started,1,__ATOMIC_ACQ_REL))return;
    uint64_t id=0;size_t n=sizeof(id);
    if(sysctlbyname("kern.hakios.p1588_task_identity",&id,&n,NULL,0)||n!=sizeof(id))id=0;
    struct provenance m={0};
    /* Injected libraries can precede the executable in dyld enumeration.
     * For MH_EXECUTE the Mach header is the start of __TEXT (fileoff 0).
     * Refuse rather than label an injected dylib as the main image. */
    const struct mach_header_64 *mh=_NSGetMachExecuteHeader();
    if(mh && mh->filetype==MH_EXECUTE && image_info(mh,0,&m)){
        m.base=(uintptr_t)mh;
    }else memset(&m,0,sizeof(m));
    unsigned char cache_uuid[16]={0};
    typedef const void *(*range_fn)(size_t *);
    typedef bool (*uuid_fn)(unsigned char *);
    range_fn range=(range_fn)dlsym(RTLD_DEFAULT,"_dyld_get_shared_cache_range");
    uuid_fn getuuid=(uuid_fn)dlsym(RTLD_DEFAULT,"_dyld_get_shared_cache_uuid");
    size_t cache_size=0;const void *cache=range?range(&cache_size):NULL;
    bool cache_ok=cache && cache_size && getuuid && getuuid(cache_uuid);
    /* Split long mapping into two immutable, independently parseable lines.
     * Repeat the cache witness once after existing image callbacks. */
    char u[33],cu[33],line[256],cache_line[256];uuid_hex(u,m.uuid);uuid_hex(cu,cache_uuid);
    const char *name=getprogname();
    unsigned long long at=(unsigned long long)mach_absolute_time();
    int len=snprintf(line,sizeof(line),"p1590-main: pid=%d identity=%llu at=%llu proc=%.48s main=%llx main_size=%llx unslid=%llx uuid=%s scope=exec_header\n",
        getpid(),(unsigned long long)id,at,name?name:"?",(unsigned long long)m.base,(unsigned long long)m.size,(unsigned long long)m.unslid,u);
    int cn=snprintf(cache_line,sizeof(cache_line),"p1590-cache-map: pid=%d identity=%llu at=%llu cache=%llx cache_size=%llx cache_uuid=%s cache_valid=%u scope=shared_cache\n",
        getpid(),(unsigned long long)id,at,(unsigned long long)(uintptr_t)cache,(unsigned long long)cache_size,cu,(unsigned)cache_ok);
    if(len>0 && (size_t)len<sizeof(line))(void)write(2,line,(size_t)len);
    if(cn>0 && (size_t)cn<sizeof(cache_line))(void)write(2,cache_line,(size_t)cn);
    /* Immutable after publication by dyld registration. Do not call dlsym,
     * dlopen, or dyld enumeration from the callback. */
    map_id=id;map_main=m.base;map_cache=(uintptr_t)cache;map_cache_size=cache_size;
    if(id)_dyld_register_func_for_add_image(p1589_added);
    p1592_libinfo(&m,id);
    if(cn>0 && (size_t)cn<sizeof(cache_line))(void)write(2,cache_line,(size_t)cn);
}
#ifndef P1589_EMBEDDED
__attribute__((constructor)) static void p1589_image_init(void){p1589_image_map();}
#endif
