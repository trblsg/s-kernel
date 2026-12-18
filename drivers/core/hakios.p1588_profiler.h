/* Included only by the pinned ARM64 systemcalls.c overlay. Fixed storage, no per-call log or arguments.
 * CPU/elapsed sampling is 1/64 of normal BSD calls. User frame walks use
 * XNU's faultable-context backtrace_user only, with a separate hard budget. */
#include <sys/sysent.h>
#include <kern/clock.h>
#include <kern/thread.h>
#include <kern/recount.h>
#include <kern/backtrace.h>
#include <machine/machine_routines.h>
#include <sys/sysctl.h>
#define P1588_CODES 640u
#define P1589_EVENTS 4u
#define P1589_PHASES (2u+P1589_EVENTS)
#define P1589_PATH_CLASSES 52u
extern uint64_t hakios_p1589_task_identity(void);
#define P1588_IPC 128u
#define P1588_STACKS 32u
#define P1588_FRAMES 10u
extern const char *syscallnames[];
static const char *const p1588_names[]={"locationd","SpringBoard","backboardd","runningboardd","PosterBoard","CollectionsPoster","PridePosterExtension","EmojiPosterExtension","GradientPosterExtension","WeatherPoster","UnityPosterExtension","ExtragalacticPoster","cfprefsd","aggregated","mediaserverd","launchd"};
#define P1588_TARGETS (sizeof(p1588_names)/sizeof(*p1588_names))
struct p1588_sys_row {uint64_t calls,returned,continuation,errors,enoent,eagain,esrch,timed,wall,cpu,cpu_invalid;unsigned stack_claims[2];};
struct p1588_ipc_row {uint64_t key,count,errors;};
struct p1588_stack_row {unsigned valid,code,pid,n,flags;int error;uint64_t at,tid,identity,overhead;uintptr_t frames[P1588_FRAMES];};
struct p1588_cohort {
    unsigned pid,mixed,stack_reserved,stack_reserved_late;
    uint64_t identity_first,sys_drop,ipc_drop,recv_drop,stack_skip,stack_ticks;
    uint64_t path_classes[P1589_PATH_CLASSES];
    struct p1588_sys_row sys[P1588_CODES];
    struct p1588_ipc_row ipc[P1588_IPC],recv[P1588_IPC];
    struct p1588_stack_row stack[P1588_STACKS];
};
static struct p1588_cohort p1588_cohorts[P1589_PHASES][P1588_TARGETS];
/* Error subtype evidence for PosterBoard only, 6*640*4*4 bytes.
 * No extra syscall or copyin. No data protection behavior changes. */
struct p1593_fs_err {uint32_t denied,unsupported,invalid,io;};
static struct p1593_fs_err p1593_fs_errors[P1589_PHASES][P1588_CODES];
/* Fixed aggregate bins; no pathname, fd, pointer, xattr value or user
 * buffer is retained. Keys are public command/mask values or fixed xattr
 * classes. A busy/colliding slot never blocks a filesystem operation. */
#define P1594_KINDS 10u
#define P1594_BINS 16u
struct p1594_bin {
    unsigned state,key[6],calls,errors,unsupported,invalid,noattr,noent,notty,denied,other;
};
static struct p1594_bin p1594_bins[P1589_PHASES][P1594_KINDS][P1594_BINS];
static unsigned p1594_drops[P1589_PHASES][P1594_KINDS];
/* P1604: bounded, sampled path equivalence, NOT inode identity. Raw paths
 * and fingerprints never leave the kernel. No cache or lookup bypass. */
#define P1604_PATH_BINS 64u
#define P1604_PATH_LIMIT 2048u
struct p1604_path_bin {unsigned state,cls,count;uint64_t key;};
static struct p1604_path_bin p1604_paths[P1589_PHASES][P1604_PATH_BINS];
static unsigned p1604_path_seen[P1589_PHASES],p1604_path_sampled[P1589_PHASES],p1604_path_dropped[P1589_PHASES];
static unsigned p1604_errno[P1589_PHASES][P1588_CODES][4]; /* noattr,noent,other,restart */
struct p1604_xattr_bin {unsigned state,vid,cls,count,noattr,errors;uintptr_t object;uint64_t key;};
static struct p1604_xattr_bin p1604_xattrs[P1589_PHASES][P1604_PATH_BINS];
static unsigned p1604_xattr_seen[P1589_PHASES],p1604_xattr_sampled[P1589_PHASES],p1604_xattr_dropped[P1589_PHASES];
void hakios_p1604_xattr(unsigned,uintptr_t,unsigned,unsigned,const char *,int);
void hakios_p1604_xattr(unsigned phase,uintptr_t object,unsigned vid,unsigned cls,const char *name,int error){
    if((phase!=1&&phase!=5&&phase!=6)||!object||!name)return;
    unsigned p=phase-1,old=__atomic_fetch_add(&p1604_xattr_seen[p],1,__ATOMIC_RELAXED);
    if(old>=P1604_PATH_LIMIT*16u||(old&15u))return;
    __atomic_fetch_add(&p1604_xattr_sampled[p],1,__ATOMIC_RELAXED);
    uint64_t key=14695981039346656037ull;unsigned n=0;
    for(;n<128u&&name[n];n++)key=(key^(unsigned char)name[n])*1099511628211ull;
    if(n==128u)goto drop;
    for(unsigned j=0;j<P1604_PATH_BINS;j++){
        struct p1604_xattr_bin *b=&p1604_xattrs[p][((key^(object>>4)^vid)+j)&(P1604_PATH_BINS-1u)];
        unsigned state=__atomic_load_n(&b->state,__ATOMIC_ACQUIRE);
        if(!state&&__atomic_compare_exchange_n(&b->state,&state,1,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)){
            b->object=object;b->vid=vid;b->cls=cls;b->key=key;__atomic_store_n(&b->state,2,__ATOMIC_RELEASE);state=2;
        }
        if(state==1)break;
        if(state==2&&b->object==object&&b->vid==vid&&b->cls==cls&&b->key==key){
            __atomic_fetch_add(&b->count,1,__ATOMIC_RELAXED);
            if(error)__atomic_fetch_add(&b->errors,1,__ATOMIC_RELAXED);
            if(error==ENOATTR)__atomic_fetch_add(&b->noattr,1,__ATOMIC_RELAXED);
            return;
        }
    }
drop:
    __atomic_fetch_add(&p1604_xattr_dropped[p],1,__ATOMIC_RELAXED);
}
static void p1604_path_note(unsigned phase,unsigned cls,const char *path,size_t n){
    if((phase!=1&&phase!=5&&phase!=6)||cls<46u||cls>51u||!path||!n||n>1024||path[n-1]||path[0]!='/')return;
    unsigned p=phase-1;
    unsigned old=__atomic_fetch_add(&p1604_path_seen[p],1,__ATOMIC_RELAXED);
    if(old>=P1604_PATH_LIMIT*16u||(old&15u))return;
    __atomic_fetch_add(&p1604_path_sampled[p],1,__ATOMIC_RELAXED);
    uint64_t key=14695981039346656037ull;
    for(size_t i=0;i<n;i++)key=(key^(unsigned char)path[i])*1099511628211ull;
    for(unsigned j=0;j<P1604_PATH_BINS;j++){
        struct p1604_path_bin *b=&p1604_paths[p][(key+j)&(P1604_PATH_BINS-1u)];
        unsigned state=__atomic_load_n(&b->state,__ATOMIC_ACQUIRE);
        if(!state&&__atomic_compare_exchange_n(&b->state,&state,1,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)){
            b->key=key;b->cls=cls;__atomic_store_n(&b->state,2,__ATOMIC_RELEASE);state=2;
        }
        if(state==1)break;
        if(state==2&&b->key==key&&b->cls==cls){__atomic_fetch_add(&b->count,1,__ATOMIC_RELAXED);return;}
    }
    __atomic_fetch_add(&p1604_path_dropped[p],1,__ATOMIC_RELAXED);
}
static unsigned p1588_phase,p1588_event;
static uint64_t p1596_generic_calls[2][P1588_TARGETS];
unsigned hakios_p1596_generic_pick(unsigned event,unsigned excluded);
unsigned hakios_p1596_generic_pick(unsigned event,unsigned excluded){
    if(event<1||event>2)return P1588_TARGETS;
    unsigned best=P1588_TARGETS;uint64_t top=0;
    for(unsigned i=0;i<P1588_TARGETS;i++){
        uint64_t n=__atomic_load_n(&p1596_generic_calls[event-1][i],__ATOMIC_RELAXED);
        if(!(excluded&(1u<<i))&&n>top){best=i;top=n;}
    }
    return best;
}
static uint64_t p1591_poster_work;
uint64_t hakios_p1591_poster_work(void);
uint64_t hakios_p1591_poster_work(void){return __atomic_load_n(&p1591_poster_work,__ATOMIC_RELAXED);}
unsigned hakios_p1588_phase(void);
unsigned hakios_p1588_phase(void){return __atomic_load_n(&p1588_phase,__ATOMIC_RELAXED);}
void hakios_p1588_set_phase(unsigned p);
void hakios_p1588_set_phase(unsigned p){
    if(p!=2)__atomic_store_n(&p1588_event,0,__ATOMIC_RELEASE);
    __atomic_store_n(&p1588_phase,p,__ATOMIC_RELEASE);
}
void hakios_p1588_set_event(unsigned v);
void hakios_p1588_set_event(unsigned v){__atomic_store_n(&p1588_event,v<=P1589_EVENTS?v:0,__ATOMIC_RELEASE);}
unsigned hakios_p1588_sys_phase(void);
unsigned hakios_p1588_sys_phase(void){
    unsigned phase=hakios_p1588_phase();
    unsigned event=__atomic_load_n(&p1588_event,__ATOMIC_RELAXED);
    return phase==2 && event && event<=P1589_EVENTS?2u+event:phase;
}
SYSCTL_DECL(_kern_hakios);
static int p1588_task_identity(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(req->newptr)return EPERM;
    uint64_t id=hakios_p1589_task_identity();
    return SYSCTL_OUT(req,&id,sizeof(id));
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1588_task_identity,CTLTYPE_QUAD|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1588_task_identity,"Q","P1588 current task identity only");
/* Exact old MAXCOMLEN matching, but do not scan all 16 names for every
 * syscall (including the many untracked processes). No PID/task cache. */
static unsigned p1593_target(const char *name){
    if(!name)return P1588_TARGETS;
#define P1593_MATCH(i) if(!strncmp(name,p1588_names[i],MAXCOMLEN))return i
    switch(name[0]){
        case 'l': P1593_MATCH(0);P1593_MATCH(15);break;
        case 'S': P1593_MATCH(1);break;
        case 'b': P1593_MATCH(2);break;
        case 'r': P1593_MATCH(3);break;
        case 'P': P1593_MATCH(4);P1593_MATCH(6);break;
        case 'C': P1593_MATCH(5);break;
        case 'E': P1593_MATCH(7);P1593_MATCH(11);break;
        case 'G': P1593_MATCH(8);break;
        case 'W': P1593_MATCH(9);break;
        case 'U': P1593_MATCH(10);break;
        case 'c': P1593_MATCH(12);break;
        case 'a': P1593_MATCH(13);break;
        case 'm': P1593_MATCH(14);break;
        default:break;
    }
#undef P1593_MATCH
    return P1588_TARGETS;
}
/* VFS callers capture phase before the operation and submit the copied
 * request and result after it. No additional identity publication. */
unsigned hakios_p1594_phase(void);
unsigned hakios_p1594_phase(void){
    unsigned phase=hakios_p1588_sys_phase();
    if(!phase||phase>P1589_PHASES)return 0;
    struct proc *p=current_proc();
    return p&&p1593_target(p->p_comm)==4?phase:0;
}
void hakios_p1594_record(unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,int);
void hakios_p1594_record(unsigned phase,unsigned kind,unsigned a,unsigned b,unsigned c,unsigned d,unsigned e,unsigned f,int error){
    if(!phase||phase>P1589_PHASES||!kind||kind>P1594_KINDS)return;
    unsigned key[6]={a,b,c,d,e,f},hash=2166136261u;
    for(unsigned i=0;i<6;i++)hash=(hash^key[i])*16777619u;
    struct p1594_bin *bins=p1594_bins[phase-1][kind-1];
    for(unsigned probe=0;probe<P1594_BINS;probe++){
        struct p1594_bin *r=&bins[(hash+probe)&(P1594_BINS-1)];
        unsigned state=__atomic_load_n(&r->state,__ATOMIC_ACQUIRE);
        if(!state){
            if(__atomic_compare_exchange_n(&r->state,&state,1,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)){
                memcpy(r->key,key,sizeof(key));
                __atomic_store_n(&r->state,2,__ATOMIC_RELEASE);
                state=2;
            }
        }
        if(state==1)break; /* no wait or duplicate publication on a busy key */
        if(state!=2||memcmp(r->key,key,sizeof(key)))continue;
        __atomic_fetch_add(&r->calls,1,__ATOMIC_RELAXED);
        if(error){
            __atomic_fetch_add(&r->errors,1,__ATOMIC_RELAXED);
            unsigned *bucket=error==ENOTSUP||error==EOPNOTSUPP?&r->unsupported:
                error==EINVAL?&r->invalid:error==ENOATTR?&r->noattr:error==ENOENT?&r->noent:
                error==ENOTTY?&r->notty:error==EACCES||error==EPERM?&r->denied:&r->other;
            __atomic_fetch_add(bucket,1,__ATOMIC_RELAXED);
        }
        return;
    }
    __atomic_fetch_add(&p1594_drops[phase-1][kind-1],1,__ATOMIC_RELAXED);
}
/* fcntl(92/406), fsctl(242/245), from the pinned syscalls.master.
 * ARM64 syscall arguments already copied to uu_arg; no user memory access. */
static unsigned p1594_scalar_kind(unsigned slot,unsigned code){
    if(!slot||(slot-1)%P1588_TARGETS!=4)return 0;
    if(code==92||code==406)return 1;
    if(code==242||code==245)return 2;
    if(code==216)return 10; /* open_dprotected_np: scalar class, not pathname */
    return 0;
}
static void p1594_scalar(unsigned slot,unsigned kind,unsigned code,uint64_t command,uint64_t arg,int error){
    if(!kind)return;
    /* Only the public class values 0..6, not arbitrary scalar/pointer
     * arguments. 7 means other/invalid class. */
    unsigned cls=(unsigned)arg<=6?(unsigned)arg:7;
    if(kind==10){hakios_p1594_record((slot-1)/P1588_TARGETS+1,kind,cls,216,0,0,0,0,error);return;}
    hakios_p1594_record((slot-1)/P1588_TARGETS+1,kind,(unsigned)command,code,kind==2?(unsigned)(command>>32):0,kind==1&&(unsigned)command==64?cls+1:0,0,0,error);
}
static unsigned p1588_find(struct proc *proc,unsigned phase){
    if(!proc || phase<1 || phase>P1589_PHASES)return 0;
    unsigned i=p1593_target(proc->p_comm);
    if(i<P1588_TARGETS && (phase<5 || i<=11)){
        struct p1588_cohort *c=&p1588_cohorts[phase-1][i];
        /* Once first identity is published, never issue another CAS on
         * the shared cohort for every syscall. Preserve mixed detection,
         * including concurrent first writers and later task reuse. */
        unsigned pid=(unsigned)proc_getpid(proc);
        unsigned first=__atomic_load_n(&c->pid,__ATOMIC_RELAXED);
        if(!first && __atomic_compare_exchange_n(&c->pid,&first,pid,false,__ATOMIC_RELAXED,__ATOMIC_RELAXED))first=pid;
        uint64_t id=hakios_p1589_task_identity();
        uint64_t first_id=__atomic_load_n(&c->identity_first,__ATOMIC_RELAXED);
        if(!first_id && __atomic_compare_exchange_n(&c->identity_first,&first_id,id,false,__ATOMIC_RELAXED,__ATOMIC_RELAXED))first_id=id;
        if((first!=pid || first_id!=id)&&!__atomic_load_n(&c->mixed,__ATOMIC_RELAXED))
            __atomic_store_n(&c->mixed,1,__ATOMIC_RELAXED);
        return (phase-1)*P1588_TARGETS+i+1;
    }
    return 0;
}
static struct p1588_cohort *p1588_cohort(unsigned slot){
    return slot && slot<=P1589_PHASES*P1588_TARGETS?&p1588_cohorts[(slot-1)/P1588_TARGETS][(slot-1)%P1588_TARGETS]:NULL;
}
/* Only fixed, public filesystem classes, never retain the path itself.
 * namei already copied the user's string and checked the result. */
static unsigned p1589_path_class(const char *p,size_t n){
    if(!p||!n||p[n-1]!=0)return 0;
    if(p[0]!='/')return 1;
    /* Fixed public path categories only. No name, hash or user identifiers.
     * Normalise the system's /private alias before matching. */
    if(!strncmp(p,"/private/etc/",sizeof("/private/etc/")-1)||
       !strncmp(p,"/private/var/",sizeof("/private/var/")-1))p+=sizeof("/private")-1;
    if(!strcmp(p,"/etc/master.passwd"))return 13;
    if(!strcmp(p,"/etc/pwd.db")||!strcmp(p,"/etc/spwd.db"))return 14;
    if(!strcmp(p,"/etc/hosts"))return 15;
    if(!strcmp(p,"/etc/services")||!strcmp(p,"/etc/protocols")||!strcmp(p,"/etc/networks"))return 16;
    if(!strcmp(p,"/etc/nsswitch.conf")||!strcmp(p,"/etc/resolv.conf"))return 17;
    if(!strncmp(p,"/var/mobile/Library/Application Support/",sizeof("/var/mobile/Library/Application Support/")-1)){
        const char *sub=p+sizeof("/var/mobile/Library/Application Support/")-1;
        /* Exact public store name from this repository's iOS27 work.
         * Hypothesis for 20F66: distinguish root, suffixes and other store
         * paths without retaining any child name or object identifier. */
        static const char prb[]="PRBPosterExtensionDataStore";
        if(!strncmp(sub,prb,sizeof(prb)-1)){
            const char *tail=sub+sizeof(prb)-1;
            if(!*tail || (tail[0]=='/'&&!tail[1]))return 46;
            if(tail[0]=='/'){
                const char *dot=strrchr(tail,'.');
                if(dot){
                    if(!strcmp(dot,".plist"))return 48;
                    if(!strcmp(dot,".sqlite")||!strcmp(dot,".sqlite3")||!strcmp(dot,".db")||!strcmp(dot,".sqlite-wal")||!strcmp(dot,".sqlite-shm"))return 49;
                    if(!strcmp(dot,".jpg")||!strcmp(dot,".jpeg")||!strcmp(dot,".png")||!strcmp(dot,".heic")||!strcmp(dot,".heif"))return 50;
                    if(!strcmp(dot,".json")||!strcmp(dot,".archive"))return 51;
                }
                return 47;
            }
        }
        /* Fixed directory names only; unknown children classified by file
         * suffix, never retain path components or hashes. */
        static const struct {const char *name;unsigned cls;} known[]={
            {"PosterBoard",35},{"com.apple.PosterBoard",35},{"Wallpaper",36},{"Wallpapers",36},{"com.apple.wallpaper",36},
            {"SpringBoard",37},{"com.apple.springboard",37},{"MobileAsset",38},{"com.apple.MobileAsset",38},
            {"PaperBoard",39},{"com.apple.PaperBoard",39},{"PosterKit",40},{"com.apple.PosterKit",40},
            {"Photos",41},{"com.apple.Photos",41}
        };
        for(unsigned i=0;i<sizeof(known)/sizeof(known[0]);i++){
            size_t len=strlen(known[i].name);
            if(!strncmp(sub,known[i].name,len)&&(sub[len]=='/'||sub[len]==0))return known[i].cls;
        }
        const char *dot=strrchr(sub,'.');
        if(dot){
            if(!strcmp(dot,".plist"))return 42;
            if(!strcmp(dot,".sqlite")||!strcmp(dot,".sqlite3")||!strcmp(dot,".db")||!strcmp(dot,".sqlite-wal")||!strcmp(dot,".sqlite-shm"))return 43;
            if(!strcmp(dot,".jpg")||!strcmp(dot,".jpeg")||!strcmp(dot,".png")||!strcmp(dot,".heic")||!strcmp(dot,".heif"))return 44;
            if(!strcmp(dot,".json")||!strcmp(dot,".archive"))return 45;
        }
        return 26;
    }
    if(!strncmp(p,"/var/mobile/Library/com.apple.PosterBoard/",sizeof("/var/mobile/Library/com.apple.PosterBoard/")-1))return 27;
    if(!strncmp(p,"/var/mobile/Library/Photos/",sizeof("/var/mobile/Library/Photos/")-1))return 28;
    if(!strncmp(p,"/var/mobile/Library/BulletinBoard/",sizeof("/var/mobile/Library/BulletinBoard/")-1))return 29;
    if(!strncmp(p,"/var/mobile/Library/CoreDuet/",sizeof("/var/mobile/Library/CoreDuet/")-1))return 30;
    if(!strncmp(p,"/var/mobile/Library/Biome/",sizeof("/var/mobile/Library/Biome/")-1))return 31;
    if(!strncmp(p,"/var/mobile/Library/Trial/",sizeof("/var/mobile/Library/Trial/")-1))return 32;
    if(!strncmp(p,"/var/mobile/Library/Logs/",sizeof("/var/mobile/Library/Logs/")-1))return 33;
    if(!strncmp(p,"/var/mobile/Library/com.apple.wallpaper/",sizeof("/var/mobile/Library/com.apple.wallpaper/")-1))return 34;
    if(!strncmp(p,"/var/mobile/Library/PosterBoard/",sizeof("/var/mobile/Library/PosterBoard/")-1)||
       !strcmp(p,"/var/mobile/Library/PosterBoard"))return 18;
    if(!strncmp(p,"/var/mobile/Library/Wallpaper/",sizeof("/var/mobile/Library/Wallpaper/")-1)||
       !strncmp(p,"/var/mobile/Library/Wallpapers/",sizeof("/var/mobile/Library/Wallpapers/")-1))return 19;
    if(!strncmp(p,"/var/mobile/Containers/Data/",sizeof("/var/mobile/Containers/Data/")-1))return 20;
    if(!strncmp(p,"/var/mobile/Containers/Shared/",sizeof("/var/mobile/Containers/Shared/")-1))return 21;
    if(!strncmp(p,"/var/mobile/Library/SpringBoard/",sizeof("/var/mobile/Library/SpringBoard/")-1))return 22;
    if(!strncmp(p,"/var/mobile/Library/FrontBoard/",sizeof("/var/mobile/Library/FrontBoard/")-1))return 23;
    if(!strncmp(p,"/var/root/Library/",sizeof("/var/root/Library/")-1))return 24;
    if(!strncmp(p,"/var/mobile/Library/",sizeof("/var/mobile/Library/")-1)&&
       strncmp(p,"/var/mobile/Library/Preferences/",sizeof("/var/mobile/Library/Preferences/")-1)&&
       strncmp(p,"/var/mobile/Library/Caches/",sizeof("/var/mobile/Library/Caches/")-1))return 25;
    if(!strcmp(p,"/etc/passwd")||!strcmp(p,"/etc/group"))return 2;
    if(!strncmp(p,"/var/db/dslocal/",16)||!strncmp(p,"/private/var/db/dslocal/",24))return 3;
    if(!strncmp(p,"/var/db/",8)||!strncmp(p,"/private/var/db/",16))return 4;
    if(!strncmp(p,"/var/mobile/Library/Preferences/",32)||!strncmp(p,"/private/var/mobile/Library/Preferences/",40))return 5;
    if(!strncmp(p,"/var/mobile/Library/Caches/",27)||!strncmp(p,"/private/var/mobile/Library/Caches/",35))return 6;
    if(!strncmp(p,"/System/Library/",16))return 7;
    if(!strncmp(p,"/usr/",5))return 8;
    if(!strncmp(p,"/etc/",5)||!strncmp(p,"/private/etc/",13))return 9;
    if(!strncmp(p,"/dev/",5))return 10;
    if(!strncmp(p,"/var/",5)||!strncmp(p,"/private/var/",13))return 11;
    return 12;
}
void hakios_p1589_namei(const char *,size_t);
void hakios_p1589_namei(const char *path,size_t n){
    unsigned phase=hakios_p1588_sys_phase();
    if(!phase || !n || n>1024)return;
    struct proc *proc=current_proc();
    if(!proc || (strcmp(proc->p_comm,"locationd") && strcmp(proc->p_comm,"PosterBoard")))return;
    struct p1588_cohort *c=p1588_cohort(p1588_find(proc,phase));
    if(c){unsigned cls=p1589_path_class(path,n);__atomic_fetch_add(&c->path_classes[cls],1,__ATOMIC_RELAXED);
        if(p1593_target(proc->p_comm)==4)p1604_path_note(phase,cls,path,n);
    }
}
/* Exact pinned recount_current_thread_time_mach requires IRQ masked.
 * No other operation takes place in the short masked region. */
static uint64_t p1588_cpu_stamp(void){
    boolean_t enabled=ml_set_interrupts_enabled(FALSE);
    uint64_t ticks=recount_current_thread_time_mach();
    ml_set_interrupts_enabled(enabled);
    return ticks;
}
static void p1588_stack(struct p1588_cohort *c,struct proc *proc,unsigned code){
    if(!ml_get_interrupts_enabled()){__atomic_fetch_add(&c->stack_skip,1,__ATOMIC_RELAXED);return;}
    /* Reserve half the locationd boot stacks for its observed 27–50s
     * CPU peak. A noisy syscall may not monopolize either half. */
    bool loc_split=c==&p1588_cohorts[0][0];
    /* Reserve half of each late Poster cohort for file-related entry
     * stacks. Other noisy syscalls cannot consume that half. Same total
     * stack budget; no additional user memory access or path identifiers. */
    bool poster_split=c==&p1588_cohorts[4][4]||c==&p1588_cohorts[5][4];
    bool split=loc_split||poster_split;
    unsigned late=poster_split?(code==3||code==5||code==10||code==92||code==128||code==216||code==220):
        (loc_split && mach_absolute_time()>=27ull*26000000ull);
    unsigned limit=split?P1588_STACKS/2:P1588_STACKS;
    if(__atomic_fetch_add(&c->sys[code].stack_claims[late],1,__ATOMIC_RELAXED)>=4){
        __atomic_fetch_add(&c->stack_skip,1,__ATOMIC_RELAXED);return;
    }
    unsigned *reserved=late?&c->stack_reserved_late:&c->stack_reserved;
    unsigned index=__atomic_fetch_add(reserved,1,__ATOMIC_RELAXED);
    if(index>=limit){__atomic_fetch_add(&c->stack_skip,1,__ATOMIC_RELAXED);return;}
    if(late)index+=P1588_STACKS/2;
    struct p1588_stack_row *r=&c->stack[index];
    r->pid=(unsigned)proc_getpid(proc);r->code=code;r->tid=thread_tid(current_thread());r->identity=hakios_p1589_task_identity();
    r->at=mach_absolute_time();
    struct backtrace_user_info info=BTUINFO_INIT;
    unsigned n=backtrace_user(r->frames,P1588_FRAMES,NULL,&info);
    r->n=n>P1588_FRAMES?P1588_FRAMES:n;
    r->flags=(unsigned)info.btui_info;r->error=info.btui_error;
    r->overhead=mach_absolute_time()-r->at;
    __atomic_fetch_add(&c->stack_ticks,r->overhead,__ATOMIC_RELAXED);
    __atomic_store_n(&r->valid,1,__ATOMIC_RELEASE);
}
unsigned hakios_p1588_sys_begin(struct proc *,unsigned,unsigned long long *,unsigned long long *);
unsigned hakios_p1588_sys_begin(struct proc *proc,unsigned code,unsigned long long *stamp,unsigned long long *cpu){
    *stamp=0;*cpu=0;
    unsigned phase=hakios_p1588_sys_phase();
    unsigned slot=p1588_find(proc,phase);
    struct p1588_cohort *c=p1588_cohort(slot);
    if(!c)return 0;
    if(code>=P1588_CODES){__atomic_fetch_add(&c->sys_drop,1,__ATOMIC_RELAXED);return 0;}
    unsigned target=(slot-1)%P1588_TARGETS;
    if(phase>=2&&target>=4&&target<=11)__atomic_fetch_add(&p1591_poster_work,1,__ATOMIC_RELAXED);
    uint64_t old=__atomic_fetch_add(&c->sys[code].calls,1,__ATOMIC_RELAXED);
    if(phase==3||phase==4)__atomic_fetch_add(&p1596_generic_calls[phase-3][target],1,__ATOMIC_RELAXED);
    /* Sparse, bounded actual stacks for repeated syscalls, not an IRQ walk.
     * Stack observation is excluded from the following syscall timing. */
    if(old==127 || old==511 || old==2047 || (old&4095u)==4095u ||
        (slot>2*P1588_TARGETS && (old==7 || old==31)))p1588_stack(c,proc,code);
    if((old&63u)==0){*stamp=mach_absolute_time();*cpu=p1588_cpu_stamp();}
    return slot;
}
static void p1588_error(struct p1588_sys_row *r,int error){
    if(error && error!=ERESTART && error!=EJUSTRETURN){
        __atomic_fetch_add(&r->errors,1,__ATOMIC_RELAXED);
        if(error==ENOENT)__atomic_fetch_add(&r->enoent,1,__ATOMIC_RELAXED);
        if(error==EAGAIN)__atomic_fetch_add(&r->eagain,1,__ATOMIC_RELAXED);
        if(error==ESRCH)__atomic_fetch_add(&r->esrch,1,__ATOMIC_RELAXED);
    }
}
static void p1593_fs_error(unsigned slot,unsigned code,int error){
    if(!slot||code>=P1588_CODES||(slot-1)%P1588_TARGETS!=4||!error)return;
    unsigned phase=(slot-1)/P1588_TARGETS;
    if(phase>=P1589_PHASES)return;
    struct p1593_fs_err *r=&p1593_fs_errors[phase][code];
    unsigned b=error==ENOATTR?0u:error==ENOENT?1u:(error==ERESTART||error==EJUSTRETURN)?3u:2u;
    __atomic_fetch_add(&p1604_errno[phase][code][b],1,__ATOMIC_RELAXED);
    if(error==EACCES||error==EPERM)__atomic_fetch_add(&r->denied,1,__ATOMIC_RELAXED);
    else if(error==ENOTSUP||error==EOPNOTSUPP)__atomic_fetch_add(&r->unsupported,1,__ATOMIC_RELAXED);
    else if(error==EINVAL)__atomic_fetch_add(&r->invalid,1,__ATOMIC_RELAXED);
    else if(error==EIO)__atomic_fetch_add(&r->io,1,__ATOMIC_RELAXED);
}
void hakios_p1588_sys_end(unsigned,unsigned,int,unsigned long long,unsigned long long);
void hakios_p1588_sys_end(unsigned slot,unsigned code,int error,unsigned long long stamp,unsigned long long cpu){
    struct p1588_cohort *c=p1588_cohort(slot);
    if(!c || code>=P1588_CODES)return;
    struct p1588_sys_row *r=&c->sys[code];
    if(stamp){
        uint64_t endcpu=p1588_cpu_stamp(),wall=mach_absolute_time()-stamp;
        __atomic_fetch_add(&r->wall,wall,__ATOMIC_RELAXED);__atomic_fetch_add(&r->timed,1,__ATOMIC_RELAXED);
        if(endcpu>=cpu && endcpu-cpu<=wall)__atomic_fetch_add(&r->cpu,endcpu-cpu,__ATOMIC_RELAXED);
        else __atomic_fetch_add(&r->cpu_invalid,1,__ATOMIC_RELAXED);
    }
    __atomic_fetch_add(&r->returned,1,__ATOMIC_RELAXED);p1588_error(r,error);if(error)p1593_fs_error(slot,code,error);
}
void hakios_p1588_sys_cont(struct proc *,unsigned,int);
void hakios_p1588_sys_cont(struct proc *proc,unsigned code,int error){
    unsigned slot=p1588_find(proc,hakios_p1588_sys_phase());
    struct p1588_cohort *c=p1588_cohort(slot);
    if(!c || code>=P1588_CODES)return;
    __atomic_fetch_add(&c->sys[code].continuation,1,__ATOMIC_RELAXED);p1588_error(&c->sys[code],error);if(error)p1593_fs_error(slot,code,error);
}
static void p1588_ipc_count(struct p1588_ipc_row *rows,uint64_t *drop,uint64_t key,unsigned result){
    if(!key){__atomic_fetch_add(drop,1,__ATOMIC_RELAXED);return;}
    unsigned slot=(unsigned)((key^(key>>32))*2654435761u)>>(32-7);
    for(unsigned i=0;i<8;i++,slot=(slot+1)&(P1588_IPC-1)){
        struct p1588_ipc_row *r=&rows[slot];
        uint64_t k=__atomic_load_n(&r->key,__ATOMIC_RELAXED);
        if(!k){uint64_t z=0;__atomic_compare_exchange_n(&r->key,&z,key,false,__ATOMIC_RELAXED,__ATOMIC_RELAXED);k=__atomic_load_n(&r->key,__ATOMIC_RELAXED);}
        if(k==key){__atomic_fetch_add(&r->count,1,__ATOMIC_RELAXED);if(result)__atomic_fetch_add(&r->errors,1,__ATOMIC_RELAXED);return;}
    }
    __atomic_fetch_add(drop,1,__ATOMIC_RELAXED);
}
void hakios_p1588_ipc(int,unsigned);
void hakios_p1588_ipc(int id,unsigned result){
    unsigned phase=hakios_p1588_sys_phase();if(!phase)return;
    struct p1588_cohort *c=p1588_cohort(p1588_find(current_proc(),phase));
    if(c)p1588_ipc_count(c->ipc,&c->ipc_drop,(uint64_t)(uint32_t)id+1,result);
}
/* Small bounded, nonblocking receive-edge ring: only successful receives
 * by PosterBoard/RBS. No payload or user memory reads. */
#define P1589_EDGES 256u
#define P1604_EDGE_PRE_TICKS 13000000ull
enum { P1604_EDGE_RB=3, P1604_EDGE_PB=4 };
struct p1589_edge {uint64_t seq,at,identity;unsigned pid,sender;int id;unsigned role;};
static struct p1589_edge p1589_edges[P1589_EDGES];
static uint64_t p1589_edge_head,p1589_edge_drop;
static void p1589_edge_record(unsigned pid,unsigned sender,int id,unsigned role){
    uint64_t ticket=__atomic_fetch_add(&p1589_edge_head,1,__ATOMIC_RELAXED)+1;
    struct p1589_edge *r=&p1589_edges[(ticket-1)%P1589_EDGES];
    uint64_t old=__atomic_load_n(&r->seq,__ATOMIC_SEQ_CST);
    if((old&1u)||old>=ticket*2||!__atomic_compare_exchange_n(&r->seq,&old,ticket*2-1,false,__ATOMIC_SEQ_CST,__ATOMIC_SEQ_CST)){
        __atomic_fetch_add(&p1589_edge_drop,1,__ATOMIC_RELAXED);return;
    }
    __atomic_store_n(&r->at,mach_absolute_time(),__ATOMIC_SEQ_CST);
    __atomic_store_n(&r->identity,hakios_p1589_task_identity(),__ATOMIC_SEQ_CST);
    __atomic_store_n(&r->pid,pid,__ATOMIC_SEQ_CST);
    __atomic_store_n(&r->sender,sender,__ATOMIC_SEQ_CST);
    __atomic_store_n(&r->id,id,__ATOMIC_SEQ_CST);
    __atomic_store_n(&r->role,role,__ATOMIC_SEQ_CST);
    __atomic_store_n(&r->seq,ticket*2,__ATOMIC_SEQ_CST);
}
struct p1604_edge_sample {uint64_t ticket,at,identity;unsigned pid,sender;int id;};
struct p1604_edge_pick {
    struct p1604_edge_sample pre[2],first,last;
    unsigned before,after;
};
/* Ticket breaks clock ties; timestamps may be out of ticket order across CPUs. */
static bool p1604_edge_newer(const struct p1604_edge_sample *a,const struct p1604_edge_sample *b){
    return a->at>b->at || (a->at==b->at && a->ticket>b->ticket);
}
static void p1604_edge_keep(struct p1604_edge_pick *p,struct p1604_edge_sample r,bool pre){
    if(pre){
        p->before++;
        if(!p->pre[0].ticket || p1604_edge_newer(&r,&p->pre[0])){
            p->pre[1]=p->pre[0];p->pre[0]=r;
        }else if(!p->pre[1].ticket || p1604_edge_newer(&r,&p->pre[1]))p->pre[1]=r;
    }else{
        p->after++;
        if(!p->first.ticket || p1604_edge_newer(&p->first,&r))p->first=r;
        if(!p->last.ticket || p1604_edge_newer(&r,&p->last))p->last=r;
    }
}
static void p1604_edge_emit(unsigned event,const struct p1604_edge_sample *r,unsigned pre,const char *cohort,int (*emit)(const char *,...)){
    emit("p1589-edge: event=%u at=%llu receiver=%u identity=%llu sender=%u id=%d pre=%u cohort=%s scope=dequeued_receive_not_activation\n",
        event,(unsigned long long)r->at,r->pid,(unsigned long long)r->identity,r->sender,r->id,pre,cohort);
}
void hakios_p1589_dump_edges(unsigned,uint64_t,uint64_t,int (*)(const char *,...));
void hakios_p1589_dump_edges(unsigned event,uint64_t crossing,uint64_t now,int (*emit)(const char *,...)){
    uint64_t head=__atomic_load_n(&p1589_edge_head,__ATOMIC_ACQUIRE);
    unsigned before=0,after=0,printed_before=0,printed_after=0,unstable=0;
    const unsigned scanned=head<P1589_EDGES?(unsigned)head:P1589_EDGES;
    const bool poster=event==3u || event==4u;
    uint64_t oldest=0;
    bool oldest_valid=false;
    struct p1604_edge_pick pick[2]={0}; /* PB then RB; total still capped at eight exact edges. */
    /* Bounded aggregate of the existing receive ring; no additional hook
     * or scan of IPC payload. Group sender/receiver per time side. */
    struct {unsigned sender,receiver,pre,count;} groups[32]={0};
    unsigned ng=0,group_drop=0;
    for(unsigned n=0;n<scanned;n++){
        uint64_t ticket=head-n;
        struct p1589_edge *r=&p1589_edges[(ticket-1)%P1589_EDGES];
        if(__atomic_load_n(&r->seq,__ATOMIC_SEQ_CST)!=ticket*2){unstable++;continue;}
        uint64_t at=__atomic_load_n(&r->at,__ATOMIC_SEQ_CST),identity=__atomic_load_n(&r->identity,__ATOMIC_SEQ_CST);
        unsigned pid=__atomic_load_n(&r->pid,__ATOMIC_SEQ_CST),sender=__atomic_load_n(&r->sender,__ATOMIC_SEQ_CST);
        int id=__atomic_load_n(&r->id,__ATOMIC_SEQ_CST);
        unsigned role=poster?__atomic_load_n(&r->role,__ATOMIC_SEQ_CST):0;
        if(__atomic_load_n(&r->seq,__ATOMIC_SEQ_CST)!=ticket*2){unstable++;continue;}
        if(at>now)continue;
        if(poster && (!oldest_valid || at<oldest)){oldest=at;oldest_valid=true;}
        if(at<crossing && crossing-at>P1604_EDGE_PRE_TICKS)continue;
        unsigned pre=at<crossing;
        if(pre)before++;else after++;
        unsigned g;
        for(g=0;g<ng;g++)if(groups[g].sender==sender&&groups[g].receiver==pid&&groups[g].pre==pre)break;
        if(g<ng)groups[g].count++;
        else if(ng<32){groups[ng].sender=sender;groups[ng].receiver=pid;groups[ng].pre=pre;groups[ng].count=1;ng++;}
        else group_drop++;
        if(poster){
            struct p1604_edge_sample sample={ticket,at,identity,pid,sender,id};
            if(role==P1604_EDGE_PB)p1604_edge_keep(&pick[0],sample,pre);
            else if(role==P1604_EDGE_RB)p1604_edge_keep(&pick[1],sample,pre);
            continue;
        }
        if(pre?printed_before>=4:printed_after>=4)continue;
        if(pre)printed_before++;else printed_after++;
        emit("p1589-edge: event=%u at=%llu receiver=%u identity=%llu sender=%u id=%d pre=%u scope=dequeued_receive_not_activation\n",event,(unsigned long long)at,pid,(unsigned long long)identity,sender,id,pre);
    }
    unsigned long long dropped=__atomic_load_n(&p1589_edge_drop,__ATOMIC_RELAXED);
    if(poster){
        unsigned npre[2]={0},npost[2]={0};
        for(unsigned i=0;i<2u;i++){
            const struct p1604_edge_pick *p=&pick[i];
            const char *cohort=i==0?"posterboard":"runningboardd";
            for(unsigned j=0;j<2u;j++)if(p->pre[j].ticket){
                p1604_edge_emit(event,&p->pre[j],1,cohort,emit);npre[i]++;
            }
            if(p->first.ticket){
                p1604_edge_emit(event,&p->first,0,cohort,emit);npost[i]++;
                if(p->last.ticket!=p->first.ticket){
                    p1604_edge_emit(event,&p->last,0,cohort,emit);npost[i]++;
                }
            }
        }
        unsigned wrapped=head>P1589_EDGES;
        uint64_t floor=crossing>P1604_EDGE_PRE_TICKS?crossing-P1604_EDGE_PRE_TICKS:0;
        /* A retained floor does not rule out rejected writes or unstable slots. */
        unsigned retained=!wrapped || (oldest_valid && oldest<=floor);
        emit("p1604-ipc-window: event=%u crossing=%llu at=%llu scanned=%u oldest=%llu ring_wrapped=%u pre_floor_retained=%u unstable=%u dropped=%llu pb_pre=%u pb_post=%u pb_printed_pre=%u pb_printed_post=%u rb_pre=%u rb_post=%u rb_printed_pre=%u rb_printed_post=%u scope=retained_dequeues_not_activation\n",
            event,(unsigned long long)crossing,(unsigned long long)now,scanned,(unsigned long long)oldest,wrapped,retained,unstable,dropped,
            pick[0].before,pick[0].after,npre[0],npost[0],pick[1].before,pick[1].after,npre[1],npost[1]);
    }
    for(unsigned pre=0;pre<2;pre++){
        for(unsigned rank=0;rank<3;rank++){
            unsigned best=ng;
            for(unsigned i=0;i<ng;i++)if(groups[i].pre==pre && groups[i].count && (best==ng||groups[i].count>groups[best].count))best=i;
            if(best==ng)break;
            emit("p1590-edge-group: event=%u crossing=%llu receiver=%u sender=%u pre=%u count=%u dropped=%u scope=bounded_receive_not_cause\n",event,(unsigned long long)crossing,groups[best].receiver,groups[best].sender,pre,groups[best].count,group_drop);
            groups[best].count=0;
        }
    }
    emit("p1589-edge-summary: event=%u crossing=%llu before=%u after=%u unstable=%u dropped=%llu scope=bounded_recent_receives\n",event,(unsigned long long)crossing,before,after,unstable,dropped);
}
void hakios_p1588_ipc_recv(int,unsigned,unsigned,unsigned);
void hakios_p1588_ipc_recv(int id,unsigned sender,unsigned result,unsigned phase){
    struct proc *proc=current_proc();
    unsigned slot=p1588_find(proc,phase);
    struct p1588_cohort *c=p1588_cohort(slot);
    if(c){
        p1588_ipc_count(c->recv,&c->recv_drop,(((uint64_t)sender<<32)|(uint32_t)id)+1,result);
        unsigned target=(slot-1)%P1588_TARGETS;
        if(phase>=2 && !result && target>=4&&target<=11)__atomic_fetch_add(&p1591_poster_work,1,__ATOMIC_RELAXED);
        if(phase>=2 && !result && (target==P1604_EDGE_RB || target==P1604_EDGE_PB))p1589_edge_record((unsigned)proc_getpid(proc),sender,id,target);
    }
}
#define P1588_GET(x) __atomic_load_n(&(x),__ATOMIC_RELAXED)
static const char *p1588_sys_name(unsigned code){
    const char *name=code<nsysent?syscallnames[code]:NULL;return name?name:"unknown";
}
/* Worker-only compact emission, one cohort per call. Atomic counts are
 * relaxed snapshots, and a blocking call may return after the window. */
/* Bounded snapshot from the existing cohort tables. No scan, task lookup,
 * address, path, hardware read or new sampling policy. Counts are relaxed
 * and can differ while a syscall is returning. CPU ticks are sampled. */
void hakios_p1604_burst_work(unsigned,unsigned,uint64_t,uint64_t,int (*)(const char *,...));
void hakios_p1604_burst_work(unsigned event,unsigned stage,uint64_t now,uint64_t start,int (*emit)(const char *,...)){
    if(event<3u || event>4u || (stage<1u || stage>3u) || now<start)return;
    unsigned p=1u+event;
    if(p>=P1589_PHASES || P1588_CODES<=515u)return;
    const struct p1588_cohort *pb=&p1588_cohorts[p][4],*rb=&p1588_cohorts[p][3];
    const struct p1588_sys_row *rd=&pb->sys[3],*rn=&pb->sys[128],*ga=&pb->sys[220],*xa=&pb->sys[234],*ul=&rb->sys[515],*ke=&rb->sys[375];
    emit("p1604-burst-work: at=%llu start=%llu event=%u stage=%u read=%llu rename=%llu getattr=%llu xattr=%llu noattr=%u ulock=%llu kevent=%llu fs_cpu=%llu fs_timed=%llu rb_cpu=%llu rb_timed=%llu rb_kevent_cpu=%llu rb_kevent_timed=%llu pb_mixed=%u rb_mixed=%u scope=relaxed_sampled_not_cause\n",
        (unsigned long long)now,(unsigned long long)start,event,stage,
        (unsigned long long)P1588_GET(rd->calls),(unsigned long long)P1588_GET(rn->calls),
        (unsigned long long)P1588_GET(ga->calls),(unsigned long long)P1588_GET(xa->calls),
        P1588_GET(p1604_errno[p][234][0]),(unsigned long long)P1588_GET(ul->calls),(unsigned long long)P1588_GET(ke->calls),
        (unsigned long long)(P1588_GET(rd->cpu)+P1588_GET(rn->cpu)+P1588_GET(ga->cpu)+P1588_GET(xa->cpu)),
        (unsigned long long)(P1588_GET(rd->timed)+P1588_GET(rn->timed)+P1588_GET(ga->timed)+P1588_GET(xa->timed)),
        /* Compatibility fields rb_cpu/rb_timed describe ulock only. */
        (unsigned long long)P1588_GET(ul->cpu),(unsigned long long)P1588_GET(ul->timed),
        (unsigned long long)P1588_GET(ke->cpu),(unsigned long long)P1588_GET(ke->timed),
        P1588_GET(pb->mixed),P1588_GET(rb->mixed));
}
void hakios_p1588_dump_sys(unsigned,unsigned,unsigned,int (*emit)(const char *,...));
void hakios_p1588_dump_sys(unsigned phase,unsigned i,unsigned compact,int (*emit)(const char *,...)){
    if(phase<1||phase>P1589_PHASES||i>=P1588_TARGETS)return;
    struct p1588_cohort *c=&p1588_cohorts[phase-1][i];
    unsigned long long snapshot=(unsigned long long)mach_absolute_time();
    uint64_t calls=0,returned=0,cont=0,errors=0,ipc=0,recv=0;
    for(unsigned j=0;j<P1588_CODES;j++){calls+=P1588_GET(c->sys[j].calls);returned+=P1588_GET(c->sys[j].returned);cont+=P1588_GET(c->sys[j].continuation);errors+=P1588_GET(c->sys[j].errors);}
    for(unsigned j=0;j<P1588_IPC;j++){ipc+=P1588_GET(c->ipc[j].count);recv+=P1588_GET(c->recv[j].count);}
    if(!calls&&!ipc&&!cont&&!recv)return;
    emit("p1588-sys-total: phase=%u snapshot=%llu proc=%s pid_first=%u identity_first=%llu mixed=%u calls=%llu returned=%llu cont=%llu errors=%llu sys_drop=%llu send=%llu send_drop=%llu recv=%llu recv_drop=%llu\n",phase,snapshot,p1588_names[i],P1588_GET(c->pid),(unsigned long long)P1588_GET(c->identity_first),P1588_GET(c->mixed),(unsigned long long)calls,(unsigned long long)returned,(unsigned long long)cont,(unsigned long long)errors,(unsigned long long)P1588_GET(c->sys_drop),(unsigned long long)ipc,(unsigned long long)P1588_GET(c->ipc_drop),(unsigned long long)recv,(unsigned long long)P1588_GET(c->recv_drop));
    static const char *const classes[P1589_PATH_CLASSES]={"invalid","relative","passwd_group","dslocal","var_db","preferences","caches","system_library","usr","etc","dev","var_other","absolute_other","master_passwd","pwd_db","hosts","network_db","name_config","posterboard_library","wallpaper_library","data_containers","shared_containers","springboard_library","frontboard_library","root_library","mobile_library_other","application_support","posterboard_domain","photos_library","bulletinboard","coreduet","biome","trial","logs","wallpaper_domain","support_posterboard","support_wallpaper","support_springboard","support_mobileasset","support_paperboard","support_posterkit","support_photos","support_plist","support_database","support_image","support_serialized","support_prb_root","support_prb_other","support_prb_plist","support_prb_database","support_prb_image","support_prb_serialized"};
    for(unsigned j=0;j<P1589_PATH_CLASSES;j++){
        uint64_t n=P1588_GET(c->path_classes[j]);
        if(n)emit("p1589-path: phase=%u snapshot=%llu proc=%s class=%s calls=%llu scope=successful_path_copy_not_lookup_result\n",phase,snapshot,p1588_names[i],classes[j],(unsigned long long)n);
    }
    if(i==4){
        unsigned p=phase-1,distinct=0,total=0,top=0,topcls=0;
        for(unsigned n=0;n<P1604_PATH_BINS;n++){
            struct p1604_path_bin *b=&p1604_paths[p][n];
            if(__atomic_load_n(&b->state,__ATOMIC_ACQUIRE)!=2)continue;
            unsigned count=P1588_GET(b->count);if(!count)continue;
            distinct++;total+=count;if(count>top){top=count;topcls=b->cls;}
        }
        unsigned sampled=P1588_GET(p1604_path_sampled[p]);
        if(sampled)emit("p1604-path-repeat: phase=%u snapshot=%llu seen=%u sampled=%u retained=%u distinct=%u top=%u cls=%u dropped=%u scope=sampled_absolute_spelling_not_inode\n",phase,snapshot,P1588_GET(p1604_path_seen[p]),sampled,total,distinct,top,topcls,P1588_GET(p1604_path_dropped[p]));
        unsigned xdistinct=0,xtotal=0,xtop=0,xcls=0,xerr=0,xnoattr=0,xtopnoattr=0;
        for(unsigned n=0;n<P1604_PATH_BINS;n++){
            struct p1604_xattr_bin *b=&p1604_xattrs[p][n];
            if(__atomic_load_n(&b->state,__ATOMIC_ACQUIRE)!=2)continue;
            unsigned count=P1588_GET(b->count);if(!count)continue;
            unsigned noattr=P1588_GET(b->noattr);xdistinct++;xtotal+=count;xerr+=P1588_GET(b->errors);xnoattr+=noattr;
            if(count>xtop){xtop=count;xcls=b->cls;xtopnoattr=noattr;}
        }
        unsigned xsampled=P1588_GET(p1604_xattr_sampled[p]);
        if(xsampled)emit("p1604-xattr-repeat: phase=%u snapshot=%llu seen=%u sampled=%u retained=%u distinct=%u top=%u cls=%u errors=%u noattr=%u top_noattr=%u dropped=%u scope=sampled_vnode_generation_name_not_inode\n",phase,snapshot,P1588_GET(p1604_xattr_seen[p]),xsampled,xtotal,xdistinct,xtop,xcls,xerr,xnoattr,xtopnoattr,P1588_GET(p1604_xattr_dropped[p]));
        for(unsigned kind=1;kind<=P1594_KINDS;kind++){
            struct p1594_bin *bins=p1594_bins[phase-1][kind-1];
            unsigned selected=0,printed=0,total=0,omitted=0;
            for(unsigned n=0;n<P1594_BINS;n++)if(__atomic_load_n(&bins[n].state,__ATOMIC_ACQUIRE)==2)total+=P1588_GET(bins[n].calls);
            for(unsigned rank=0;rank<(compact?2u:4u);rank++){
                unsigned best=P1594_BINS,score=0;
                for(unsigned n=0;n<P1594_BINS;n++){
                    if((selected&(1u<<n))||__atomic_load_n(&bins[n].state,__ATOMIC_ACQUIRE)!=2)continue;
                    unsigned v=rank%2==0?P1588_GET(bins[n].errors):P1588_GET(bins[n].calls);
                    if(v>score){score=v;best=n;}
                }
                if(best==P1594_BINS)continue;
                selected|=1u<<best;printed++;
                struct p1594_bin *r=&bins[best];
                emit("p1594-bin: phase=%u snapshot=%llu category=%u k0=%u k1=%u k2=%u k3=%u k4=%u k5=%u calls=%u errors=%u unsupported=%u invalid=%u noattr=%u noent=%u notty=%u denied=%u other=%u scope=bounded_request_result\n",
                    phase,snapshot,kind,r->key[0],r->key[1],r->key[2],r->key[3],r->key[4],r->key[5],P1588_GET(r->calls),P1588_GET(r->errors),P1588_GET(r->unsupported),P1588_GET(r->invalid),P1588_GET(r->noattr),P1588_GET(r->noent),P1588_GET(r->notty),P1588_GET(r->denied),P1588_GET(r->other));
            }
            for(unsigned n=0;n<P1594_BINS;n++)if(!(selected&(1u<<n))&&__atomic_load_n(&bins[n].state,__ATOMIC_ACQUIRE)==2)omitted+=P1588_GET(bins[n].calls);
            unsigned drops=P1588_GET(p1594_drops[phase-1][kind-1]);
            if(total||drops)emit("p1594-bin-summary: phase=%u snapshot=%llu category=%u calls=%u printed=%u omitted=%u dropped=%u scope=relaxed_aggregate_coverage\n",phase,snapshot,kind,total,printed,omitted,drops);
        }
        static const struct {unsigned code;const char *name;} fs_calls[]={
            {128,"rename"},{3,"read"},{220,"getattrlist"},{234,"getxattr"},
            {221,"setattrlist"},{92,"fcntl"},{461,"getattrlistbulk"},{236,"setxattr"},
            {216,"open_dprotected_np"},{242,"fsctl"},{245,"ffsctl"},{406,"fcntl_nocancel"}
        };
        unsigned limit=compact?4u:(unsigned)(sizeof(fs_calls)/sizeof(fs_calls[0]));
        for(unsigned n=0;n<limit;n++){
            unsigned code=fs_calls[n].code;
            /* Exact pinned syscall numbers with a runtime name witness,
             * replacing the repeated 640-name scan in each dump. */
            if(code>=P1588_CODES||code>=nsysent||strcmp(p1588_sys_name(code),fs_calls[n].name))continue;
            struct p1588_sys_row *s=&c->sys[code];struct p1593_fs_err *f=&p1593_fs_errors[phase-1][code];
            uint64_t count=P1588_GET(s->calls);
            if(count){emit("p1593-fs: phase=%u snapshot=%llu proc=%s code=%u name=%s calls=%llu errors=%llu denied=%u unsupported=%u invalid=%u io=%u scope=actual_syscall_results_not_attr_key\n",phase,snapshot,p1588_names[i],code,fs_calls[n].name,(unsigned long long)count,(unsigned long long)P1588_GET(s->errors),P1588_GET(f->denied),P1588_GET(f->unsupported),P1588_GET(f->invalid),P1588_GET(f->io));
                emit("p1604-fs-result: phase=%u snapshot=%llu code=%u calls=%llu noattr=%u noent=%u other=%u restart=%u scope=syscall_result_not_object_identity\n",phase,snapshot,code,(unsigned long long)count,P1588_GET(p1604_errno[p][code][0]),P1588_GET(p1604_errno[p][code][1]),P1588_GET(p1604_errno[p][code][2]),P1588_GET(p1604_errno[p][code][3]));
            }
        }
    }
    unsigned tops[3][5]={{0}},ntops[3]={0};
    for(unsigned metric=0;metric<3;metric++){
        unsigned limit=compact?1u:metric==0?5u:metric==1?4u:2u;
        for(unsigned rank=0;rank<limit;rank++){
            uint64_t high=0;unsigned best=P1588_CODES;
            for(unsigned j=0;j<P1588_CODES;j++){
                bool skip=false;for(unsigned k=0;k<ntops[metric];k++)if(tops[metric][k]==j)skip=true;
                uint64_t score=metric==0?P1588_GET(c->sys[j].calls):metric==1?P1588_GET(c->sys[j].cpu):P1588_GET(c->sys[j].wall);
                if(!skip&&score>high){high=score;best=j;}
            }
            if(best==P1588_CODES)break;
            tops[metric][ntops[metric]++]=best;
            struct p1588_sys_row *r=&c->sys[best];
            emit("p1588-sys: phase=%u snapshot=%llu proc=%s metric=%u code=%u name=%s calls=%llu ret=%llu cont=%llu err=%llu enoent=%llu eagain=%llu esrch=%llu timed=%llu cpu_ticks=%llu wall_ticks=%llu cpu_bad=%llu\n",phase,snapshot,p1588_names[i],metric,best,p1588_sys_name(best),(unsigned long long)P1588_GET(r->calls),(unsigned long long)P1588_GET(r->returned),(unsigned long long)P1588_GET(r->continuation),(unsigned long long)P1588_GET(r->errors),(unsigned long long)P1588_GET(r->enoent),(unsigned long long)P1588_GET(r->eagain),(unsigned long long)P1588_GET(r->esrch),(unsigned long long)P1588_GET(r->timed),(unsigned long long)P1588_GET(r->cpu),(unsigned long long)P1588_GET(r->wall),(unsigned long long)P1588_GET(r->cpu_invalid));
        }
    }
    for(unsigned kind=0;kind<2;kind++){
        struct p1588_ipc_row *rows=kind?c->recv:c->ipc;
        unsigned used[3],n=0;
        for(unsigned rank=0;rank<(compact?1u:3u);rank++){
            unsigned best=P1588_IPC;uint64_t high=0;
            for(unsigned j=0;j<P1588_IPC;j++){
                bool skip=false;for(unsigned k=0;k<n;k++)if(used[k]==j)skip=true;
                uint64_t score=P1588_GET(rows[j].count);if(!skip&&score>high){high=score;best=j;}
            }
            if(best==P1588_IPC)break;
            used[n++]=best;
            struct p1588_ipc_row *r=&rows[best];uint64_t key=P1588_GET(r->key)-1;
            emit("p1588-ipc: phase=%u snapshot=%llu proc=%s dir=%u id=%d sender=%u count=%llu error=%llu scope=send_or_dequeued_receive_result\n",phase,snapshot,p1588_names[i],kind,(int32_t)key,kind?(unsigned)(key>>32):0u,(unsigned long long)P1588_GET(r->count),(unsigned long long)P1588_GET(r->errors));
        }
    }
    unsigned ready=0;
    for(unsigned j=0;j<P1588_STACKS;j++)if(__atomic_load_n(&c->stack[j].valid,__ATOMIC_ACQUIRE))ready++;
    emit("p1588-stack-summary: phase=%u snapshot=%llu proc=%s ready=%u reserved=%u skip=%llu overhead_ticks=%llu scope=sampled_syscall_entry_not_cpu_flame\n",phase,snapshot,p1588_names[i],ready,P1588_GET(c->stack_reserved)+P1588_GET(c->stack_reserved_late),(unsigned long long)P1588_GET(c->stack_skip),(unsigned long long)P1588_GET(c->stack_ticks));
    /* Prioritize hottest sampled CPU syscalls, then highest call counts.
     * Publish up to 2 distinct stacks per selected code, immutable slots. */
    unsigned selected[P1588_STACKS]={0},printed=0;
    /* A compact late Poster report must publish a filesystem witness
     * independently of its single general stack. Use rename first,
     * then other reserved FS slots; keep at most two extra rows. */
    bool late_poster=compact && (phase==5||phase==6) && i==4;
    unsigned cap=compact?(late_poster?3u:1u):8u;
    for(unsigned pass=0;pass<(late_poster?5u:2u) && printed<cap;pass++){
        bool fs_pass=late_poster && pass<2,wait_pass=late_poster&&pass==2;
        unsigned metric=late_poster?(pass==3?1u:0u):((pass&1u)?0u:1u);
        unsigned limit=fs_pass?pass+1u:wait_pass?printed+1u:cap;
        for(unsigned k=0;k<((fs_pass||wait_pass)?1u:ntops[metric]) && printed<limit;k++){
            unsigned code=fs_pass?128u:wait_pass?515u:tops[metric][k],per=0;
            for(unsigned rank=0;rank<P1588_STACKS && per<2 && printed<limit;rank++){
                unsigned j=phase==1&&i==0?(rank+P1588_STACKS/2)%P1588_STACKS:rank;
                struct p1588_stack_row *r=&c->stack[j];
                if(selected[j]||!__atomic_load_n(&r->valid,__ATOMIC_ACQUIRE)||!r->n)continue;
                if(fs_pass){
                    if(j<P1588_STACKS/2 || (pass==0 && r->code!=128u))continue;
                    code=r->code;
                }else if(r->code!=code)continue;
                unsigned repeats=1;selected[j]=1;
                for(unsigned z=0;z<P1588_STACKS;z++){
                    struct p1588_stack_row *q=&c->stack[z];
                    if(!selected[z]&&__atomic_load_n(&q->valid,__ATOMIC_ACQUIRE)&&q->code==code&&q->pid==r->pid&&q->identity==r->identity&&q->n==r->n&&q->flags==r->flags&&q->error==r->error&&!memcmp(q->frames,r->frames,r->n*sizeof(uintptr_t))){selected[z]=1;repeats++;}
                }
                char frames[200]={0};size_t used=0;
                for(unsigned n=0;n<r->n;n++){
                    int len=snprintf(frames+used,sizeof(frames)-used,"%s%llx",n?",":"",(unsigned long long)r->frames[n]);
                    if(len<0||(size_t)len>=sizeof(frames)-used)break;
                    used+=(size_t)len;
                }
                /* Ten full-width hex addresses fit the bounded worker line. */
                emit("p1588-stack: phase=%u snapshot=%llu proc=%s pid=%u identity=%llu tid=%llu at=%llu code=%u n=%u repeat=%u flags=%x err=%d frames=%s\n",phase,snapshot,p1588_names[i],r->pid,(unsigned long long)r->identity,(unsigned long long)r->tid,(unsigned long long)r->at,code,r->n,repeats,r->flags,r->error,frames);
                per++;printed++;
                if(wait_pass)cap=4u; /* one independent observed ulock entry, not proof of contention */
            }
        }
    }
}
#undef P1588_GET
