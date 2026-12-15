/*
 * HakiosMali: the Galaxy S9's Mali-G72 for programs to draw with.
 *
 * Where it comes from: HakiOS's RedwoodMali, the same service for the Infinix Hot 20's Mali-G52,
 * kernel/iokit/Kernel/RedwoodMali.cpp of github.com/oosexgang/hakios-mt6768 at commit 93ea250 (Apple Public Source
 * License 2.0, as every file of that repository's kernel/ is), renamed: RedwoodMali to HakiosMali, its user client
 * HakiosMaliUserClient, redwood_mali_* to hakios_mali_*, its own requests' names kRedwood* to kHakiosMali* (their numbers
 * and structures are the same: a program built for RedwoodMali needs only the service's new name). Nothing in it is
 * the X6826B's: it changes with the GPU only in what drivers/gpu/mali/hakios.mali.c answers it.
 *
 * drivers/gpu/mali/hakios.mali.c brings the GPU up (boot-arg mali=N) and, at its last step, once a job has run through the
 * GPU's page tables, starts this service. A program that opens it speaks the interface of Linux's panfrost DRM driver,
 * the one Mesa's panfrost knows: every request is a call of the user client with the request's number as the selector
 * and its structure passed in and back -- as HakiosGPU (hakios.gpu.cpp) does it for the POCO's Adreno and freedreno.
 * What Linux does with mmap() on the device is the client memory of the type that is the buffer's handle.
 *
 * What there is: parameters, buffers (made, entered into the GPU's address space, told their address, mapped, given
 * back), and job chains, queued and run one at a time by a thread of hakios.mali.c's, with a number to wait for. A
 * buffer is wired kernel memory, zero when made and write-combined, so what the program writes goes to memory where the
 * GPU, which does not look into the processors' caches here, reads it. Requests 0x79 to 0x7f are ours: a surface's
 * pixels written by the client's GPU work (its seed changed), a range of a buffer's lines cleaned and invalidated, pages
 * of the program's own as a buffer, an IOSurface's memory as a buffer, the job a surface is drawn by, a wait for a job by
 * its number, and a test's pixels shown. Not here yet: an address space for each program, interrupts, buffers shared between programs as file descriptors.
 *
 * Who may open it: whoever asks, as HakiosGPU. The window server's process, backboardd, does not run as root (PixOS
 * found that out on another phone), so nothing here asks for root.
 *
 * The display waits for a surface's pixels before it shows them (MiniIOSurfaceDrawn(), the display's driver): for one
 * the Mali draws into that is HakiosMaliDrawn() here, which waits for the surface's job (`maliSeq`, MiniIOSurface.h).
 * The original's common tree had that wait in MiniIOSurfaceDrawn() itself; this tree's is the Adreno's
 * (hakios.gpu.cpp), or drivers/core/hakios.stubs.cpp's without it, and both ask this one.
 *
 * Status: written and built into the S9's kernel (CONFIG_HAKIOS_MALI); not yet run on the phone.
 */

#include <IOKit/IOLib.h>
#include <IOKit/IOLocks.h>
#include <IOKit/IOKitKeys.h>
#include <IOKit/IOPlatformExpert.h>
#include <IOKit/IOService.h>
#include <IOKit/IOUserClient.h>
#include <IOKit/IOBufferMemoryDescriptor.h>
#include <IOKit/IOSubMemoryDescriptor.h>
#include <kern/clock.h>
#include <mach/mach_time.h>
#include <mach/vm_param.h>
#include <sys/systm.h>

#include "MiniIOSurface.h"
#include "../../bsd/dev/hakios.p1572_batch.h" // drivers/map places the shared helper here
#include <pexpert/pexpert.h>

extern "C" void hakios_keep(const char * format, ...) __printflike(1, 2);

extern "C" {
/* drivers/gpu/mali/hakios.mali.c (declared in bsd/sys/hakios.input.h, which is not seen from here) */
bool hakios_mali_ready(void);
unsigned hakios_p1547_enabled(void);
unsigned hakios_p1550_enabled(void);
unsigned hakios_p1561_requested(void);
uint64_t HakiosMaliP1547Madvise(void);
uint64_t HakiosMaliP1550Param(void);
uint64_t HakiosMaliP1550Compact(void);
bool hakios_mali_parameter(uint32_t which, uint64_t * value);
uint64_t hakios_mali_address(uint64_t size, bool executable);
bool hakios_mali_map(uint64_t gpu, uint64_t phys);
bool hakios_mali_map_private_batch(uint64_t gpu,uint64_t phys,unsigned pages);
unsigned hakios_p1575_mali_profile(void);
bool hakios_mali_map_read_only(uint64_t gpu, uint64_t phys);
void hakios_mali_mapped(void);
void hakios_mali_unmap(uint64_t gpu, uint64_t size);
void hakios_mali_tag(uint64_t address, uint32_t kind, uint32_t width, uint32_t height, uint32_t row_bytes,
    uint32_t format, uint32_t offset);
uint32_t hakios_mali_submit(uint64_t chain, bool fragment);
uint64_t hakios_mali_enqueue_for(uint64_t chain, bool fragment, uint32_t owner);
void hakios_mali_room(void);
bool hakios_mali_refused(uint32_t owner);
void hakios_mali_forget(uint32_t owner);
bool hakios_mali_wait(uint64_t seq, uint64_t timeout_ns);
void hakios_p1566_waitbo_observe(uint64_t seq,bool success,bool flushed);
bool hakios_p1567_wait(uint64_t seq,uint64_t timeout_ns,unsigned *outcome);
void hakios_p1567_waitbo_detail(unsigned kind,unsigned outcome,bool same);
bool hakios_p1568_private_ready(uint64_t seq);
void hakios_p1569_bo_missing(void);
bool hakios_mali_reclaim_safe(uint64_t seq);
bool hakios_mali_unmap_checked(uint64_t gpu,uint64_t size);
bool hakios_mali_unmap_private_checked(uint64_t gpu,uint64_t size,uint64_t stats[2]);
bool hakios_p1583_try_unmap_private(uint64_t gpu,uint64_t size,uint64_t stats[2],bool *busy);
bool hakios_p1583_reap_due(void);
void HakiosMaliReap(void);
void HakiosMaliP12711Stats(char *out, size_t size);
void HakiosMaliP12712Backing(unsigned page,char *out,size_t size);
void HakiosMaliP1522Wake(char *out,size_t size);
unsigned hakios_p1522_gpu_window(void);
int proc_selfpid(void);
unsigned hakios_p1543_wake_active(void);
void hakios_p1273_identity(uint64_t *tid,uint64_t *task,uint32_t *pid);
bool hakios_p1543_live_name(uint32_t pid,uint64_t identity,char *out,unsigned size);
void HakiosMaliP1543Owners(unsigned page,char *out,size_t size);
void HakiosMaliP1543Surface(char *out,size_t size);

void HakiosMaliStart(void);
void MiniIOMobileFramebufferShow(const uint8_t * pixels, uint32_t width, uint32_t height, uint32_t rowBytes);
void FlushPoC_DcacheRegion(vm_offset_t va, size_t length);      /* osfmk/arm64/caches_asm.s */
vm_offset_t phystokv(uint64_t pa);                              /* osfmk/arm64/pmap: the kernel's alias of RAM */
boolean_t pmap_valid_address(uint64_t addr);                    /* memory the kernel manages */

/* what programs have done with the GPU so far, for drivers/gpu/mali/hakios.mali.c to repeat in the log */
uint32_t gMaliClients, gMaliBuffers, gMaliSubmits, gMaliFailed, gMaliShown;
/* the first buffers ever made, for matching a GPU fault's address to one of them */
struct mali_made { uint64_t address, size; uint32_t asked, flags; };
struct mali_made gMaliMade[32];
}

/* Linux's include/uapi/drm/panfrost_drm.h and drm.h: the requests' numbers and structures. */
enum {
	kDrmGemClose            = 0x09,
	kPanfrostSubmit         = 0x40,
	kPanfrostWaitBO         = 0x41,
	kPanfrostCreateBO       = 0x42,
	kPanfrostMmapBO         = 0x43,
	kPanfrostGetParam       = 0x44,
	kPanfrostGetBOOffset    = 0x45,
	kPanfrostMadvise        = 0x48,
	kHakiosMaliWritten      = 0x79,         /* ours: a surface's pixels written by work the client submitted (struct mali_written) */
	kHakiosMaliSync         = 0x7a,         /* ours: a range of a buffer's lines cleaned and invalidated (struct mali_sync) */
	kHakiosMaliUserMemory   = 0x7b,         /* ours: pages of the caller's own as a buffer, as HakiosGPU's 0x7d (struct mali_user_memory) */
	kHakiosMaliSurfaceSeq   = 0x7c,         /* ours: a surface's last job, or "drawing, not yet sent" (struct mali_surface_seq) */
	kHakiosMaliWait         = 0x7d,         /* ours: wait for a job by its number (struct mali_wait) */
	kHakiosMaliSurface      = 0x7e,         /* ours, as HakiosGPU's: an IOSurface's memory as a buffer */
	kHakiosMaliShow         = 0x7f,         /* ours, as HakiosGPU's: a test's pixels onto the panel */
};

struct mali_surface {
	uint32_t surface;                       /* the IOSurface's ID */
	uint32_t handle;                        /* kMaliDescribe: no buffer is wanted; else, back: the buffer, */
	uint64_t size;                          /* how big it is, */
	uint32_t offset, rowBytes;              /* where the pixels start in it and how long a row of them is, */
	uint32_t width, height, pixelFormat, planes;    /* and what they are */
};
#define kMaliDescribe           0xffffffffu

/* kHakiosMaliUserMemory: as tools/mesa/hakios-drm's hakios_drm_user_memory() passes it (HakiosGPU's struct hakios_user_memory) */
struct mali_user_memory {
	uint64_t address, size;                 /* in the caller, in whole pages */
	uint32_t handle;                        /* back: the buffer */
	uint32_t flags;                         /* back: kMaliUserReadOnly */
};
#define kMaliUserReadOnly       1u              /* pages the client may only read, which the GPU may only read too */
#define kMaliBufferReadOnly     (1u << 31)      /* newBuffer(): mapped for the GPU to read only (not Linux's PANFROST_BO_*) */

/* kHakiosMaliSync: as tools/mesa/hakios-drm's hakios_drm_sync() passes it; bytes offset to offset + size of buffer `handle` */
struct mali_sync {
	uint32_t handle;
	uint32_t flags;                         /* none yet: 0 */
	uint64_t offset, size;
};

/*
 * kHakiosMaliWritten: work the client submitted writes the pixels of the surface of buffer `handle` (tools/mesa/hakios-drm's
 * hakios_drm_surface_written(), which the Metal frontend calls once the work is queued): the surface's seed changes, as at a
 * device's write (MiniIOSurfaceWritten()), so another process that keeps what it made of the pixels makes it again.
 */
struct mali_written {
	uint32_t handle;
	uint32_t surface;                       /* the surface's ID, which the buffer must be of */
};

/*
 * Submissions (kPanfrostSubmit): a handle of bo_handles with kMaliSubmitWritten set names a buffer the job chain writes
 * (tools/mesa/panfrost-written-bos.patch: Mesa's panfrost knows which), and a surface's seed then changes once the chain is
 * queued. A client sees whether the kernel takes the bit as parameter kMaliParamWrittenHandles (1).
 */
#define kMaliSubmitWritten      (1u << 31)
#define kMaliParamWrittenHandles 0x7900u
/*
 * A handle with kMaliSubmitSampled set names a buffer the job chain may only read (PanVK names every IOSurface it imported
 * so: tools/mesa/panvk/panvk-sampled-surfaces.patch): a surface's lines are cleaned before the job by its seed, as for
 * any buffer named, and the buffer is kept until the job is done, but the display does not wait for the job to show the
 * surface (maliSeq is a writer's). Parameter kMaliParamSampledHandles (1) says the kernel takes the bit.
 */
#define kMaliSubmitSampled      (1u << 30)
#define kMaliParamSampledHandles 0x7901u
#define kMaliSubmitFlags        (kMaliSubmitWritten | kMaliSubmitSampled)

/* kHakiosMaliWait: job `seq` (what kPanfrostSubmit gave back in `jc`) done within timeout_ns, or kIOReturnTimeout */
struct mali_wait {
	uint64_t seq;
	int64_t timeout_ns;
};

/* kHakiosMaliSurfaceSeq: the job after which the surface is drawn (HakiosMaliDrawn), or MALI_SEQ_PENDING while the
 * Metal driver's thread has its frame still to send */
struct mali_surface_seq {
	uint32_t surface, pad;
	uint64_t seq;
};
#define MALI_SEQ_PENDING        (~0ull)

struct mali_show {
	uint64_t pixels;
	uint32_t width, height, rowBytes, pad;
};

struct drm_gem_close {
	uint32_t handle, pad;
};

struct drm_panfrost_submit {
	uint64_t jc;
	uint64_t in_syncs;
	uint32_t in_sync_count;
	uint32_t out_sync;
	uint64_t bo_handles;
	uint32_t bo_handle_count;
	uint32_t requirements;
};
#define PANFROST_JD_REQ_FS      (1u << 0)

struct drm_panfrost_wait_bo {
	uint32_t handle, pad;
	int64_t timeout_ns;
};

struct drm_panfrost_create_bo {
	uint32_t size, flags, handle, pad;
	uint64_t offset;
};
/* its flags: NOEXEC, no code is run from it (its addresses may then cross a 16 MB line); HEAP, the tiler's heap, which
 * Linux grows on a fault and which is made whole here (Mesa's is 128 MB). Both taken from Mesa as 1.1 of the interface
 * has them. */
#define PANFROST_BO_NOEXEC      (1u << 0)
#define PANFROST_BO_HEAP        (1u << 1)

struct drm_panfrost_mmap_bo {
	uint32_t handle, flags;
	uint64_t offset;
};

struct drm_panfrost_get_param {
	uint32_t param, pad;
	uint64_t value;
};

struct drm_panfrost_get_bo_offset {
	uint32_t handle, pad;
	uint64_t offset;
};

struct drm_panfrost_madvise {
	uint32_t handle, madv, retained;
};

#define MALI_BUFFERS            4096
#define MALI_BUFFER_MAX         (256ull << 20)

struct mali_buffer {
	IOMemoryDescriptor * memory;            /* made here, or the pixels of an IOSurface (`surface`) */
	MiniIOSurface * surface;
	uint64_t address, size;
	uint64_t last_seq;                      /* the last job given it (kPanfrostSubmit's bo_handles) */
    uint64_t generation;
	bool user;                              /* pages of the client's, wired while the buffer is there (userBuffer) */
    bool closing,p1568_private_wc,p1583_deferred;
    uint64_t deferred_at85;
    struct mali_buffer *deferred_next;
    OSObject *deferred_owner;
};

static uint64_t p1585_age[2][4];
extern "C" uint64_t HakiosMaliP1585Age(unsigned i){return i<8?__atomic_load_n(&p1585_age[i/4][i%4],__ATOMIC_RELAXED):0;}
static void p1585_age_account(bool medium,uint64_t start,uint64_t finished){
    if(!start || finished<start)return;
    uint64_t *v=p1585_age[medium?1:0],age=finished-start;
    // Caller holds gMaliLock; all writers serialized.
    __atomic_fetch_add(&v[0],1,__ATOMIC_RELAXED);
    __atomic_fetch_add(&v[1],age,__ATOMIC_RELAXED);
    if(age>__atomic_load_n(&v[2],__ATOMIC_RELAXED))__atomic_store_n(&v[2],age,__ATOMIC_RELAXED);
    if(age>=26000000ull)__atomic_fetch_add(&v[3],1,__ATOMIC_RELAXED);
}
static IOLock * gMaliLock;
/* Existing lock, no extra job waits. Scope: successful enqueue chains
 * within TMU-published requested-ON window; owner is unique per boot.
 * Does not equate a submit chain with a hardware job descriptor. */
/* Named submitter identities, captured without proc lookup under gMaliLock.
 * Keep the old p1522 ABI. Owner IDs are not process IDs. */
static unsigned p1543_owner_gen,p1543_owner_dropped;
struct p1543_owner_row {uint32_t owner,pid,fragment,other;uint64_t task;};
static struct p1543_owner_row p1543_owners[16];
static void p1543_owner_note(unsigned owner,bool fragment){
    unsigned gen=hakios_p1543_wake_active();if(!gen)return;
    if(gen!=p1543_owner_gen){bzero(p1543_owners,sizeof(p1543_owners));p1543_owner_gen=gen;p1543_owner_dropped=0;}
    uint64_t tid=0,task=0;uint32_t pid=0;hakios_p1273_identity(&tid,&task,&pid);
    for(unsigned i=0;i<16;i++){
        struct p1543_owner_row *r=&p1543_owners[i];
        if(!r->owner){r->owner=owner;r->pid=pid;r->task=task;}
        if(r->owner==owner && r->pid==pid && r->task==task){if(fragment)r->fragment++;else r->other++;return;}
    }
    p1543_owner_dropped++;
}
void HakiosMaliP1543Owners(unsigned page,char *out,size_t size){
    if(!gMaliLock || page>3){snprintf(out,size,"version=1 gen=0 rows=-");return;}
    struct p1543_owner_row rows[4];unsigned gen,dropped;
    IOLockLock(gMaliLock);
    gen=p1543_owner_gen;dropped=p1543_owner_dropped;memcpy(rows,&p1543_owners[page*4],sizeof(rows));
    IOLockUnlock(gMaliLock);
    size_t at=(size_t)snprintf(out,size,"version=1 gen=%u page=%u dropped=%u scope=live_identity_checked rows=",gen,page,dropped);
    bool any=false;
    for(unsigned i=0;i<4 && rows[i].owner && at<size;i++){
        char name[32]="?";
        if(!hakios_p1543_live_name(rows[i].pid,rows[i].task,name,sizeof(name))){name[0]='?';name[1]=0;}
        int n=snprintf(out+at,size-at,"%s%u:%u:%llu:%u:%u:%s",any?",":"",rows[i].owner,rows[i].pid,(unsigned long long)rows[i].task,rows[i].fragment,rows[i].other,name);
        if(n<0 || (size_t)n>=size-at)break;at+=(size_t)n;any=true;
    }
    if(!any && at+1<size){out[at++]='-';out[at]=0;}
}
static unsigned p1522_gpu_gen,p1522_gpu_dropped;
static struct {unsigned owner,pid,fragment,other;} p1522_gpu_rows[16];
static void p1522_gpu_note(unsigned owner,bool fragment){
    unsigned gen=hakios_p1522_gpu_window();
    if(!gen)return;
    if(gen!=p1522_gpu_gen){
        bzero(p1522_gpu_rows,sizeof(p1522_gpu_rows));p1522_gpu_dropped=0;p1522_gpu_gen=gen;
    }
    unsigned pid=(unsigned)proc_selfpid();
    for(unsigned i=0;i<16;i++){
        if(!p1522_gpu_rows[i].owner){
            p1522_gpu_rows[i].owner=owner;p1522_gpu_rows[i].pid=pid;
        }
        if(p1522_gpu_rows[i].owner==owner && p1522_gpu_rows[i].pid==pid){
            if(fragment)p1522_gpu_rows[i].fragment++;else p1522_gpu_rows[i].other++;
            return;
        }
    }
    p1522_gpu_dropped++;
}
void HakiosMaliP1522Wake(char *out,size_t size){
    if(!gMaliLock){snprintf(out,size,"version=1 gen=0 dropped=0 rows=-");return;}
    IOLockLock(gMaliLock);
    size_t at=(size_t)snprintf(out,size,"version=1 gen=%u dropped=%u scope=enqueue_chains rows=",p1522_gpu_gen,p1522_gpu_dropped);
    for(unsigned i=0;i<16 && p1522_gpu_rows[i].owner && at<size-1;i++){
        at+=(size_t)snprintf(out+at,size-at,"%s%u:%u:%u:%u",i?",":"",
            p1522_gpu_rows[i].owner,p1522_gpu_rows[i].pid,p1522_gpu_rows[i].fragment,p1522_gpu_rows[i].other);
    }
    IOLockUnlock(gMaliLock);
}
/* Rev11: the buffer stays in its original handle slot, and holds its
 * user-client alive, until the exact submitted sequence is safe. */
static struct mali_buffer *p11_deferred;
static uint32_t p11_pending,p11_highwater,p11_reclaimed,p11_pressure,p11_fence_timeout;
static uint64_t p11_next_generation;
static uint64_t p11_deferred_bytes;
static uint32_t p11_wrapped,p11_aligned4,p11_aligned16,p11_full_extent,p11_cache_missing,p11_clean_skipped;
/* First eight small and eight large requests, immutable after release publication.
 * No virtual addresses, no lock dependency on MiniIOSurface or BO lifetime. */
struct p12_backing_record {uint64_t alloc,desc,map;uint32_t id,raw,flags,offset,ready;};
static p12_backing_record p12_backing[16];
static uint32_t p12_backing_claim[2];
void HakiosMaliP12712Backing(unsigned page,char *out,size_t size){
    size_t used=(size_t)snprintf(out,size,"version=1 page=%u format=id,raw,flags,alloc,desc,map,offset",page);
    if(page>=4 || used>=size)return;
    for(unsigned i=page*4;i<page*4+4;i++){
        const p12_backing_record &r=p12_backing[i];
        if(!__atomic_load_n(&r.ready,__ATOMIC_ACQUIRE))continue;
        int n=snprintf(out+used,size-used," r%u=%u,%x,%u,%llu,%llu,%llu,%u",i,r.id,r.raw,r.flags,(unsigned long long)r.alloc,(unsigned long long)r.desc,(unsigned long long)r.map,r.offset);
        if(n<0 || (size_t)n>=size-used)return;used+=(size_t)n;
    }
}
#define P11_ZOMBIE_LIMIT 128u
#define P11_ZOMBIE_BYTES (128ull<<20)
// Size bins distinguish different BO populations without a new clock,
 // allocation, log or ownership operation. Successful disposal only.
static uint64_t p1580_close_size[3][5];
extern "C" uint64_t HakiosMaliP1580Close(unsigned bin,unsigned slot){
    return bin<3 && slot<5?__atomic_load_n(&p1580_close_size[bin][slot],__ATOMIC_RELAXED):0;
}
static void p1580_close_account(uint64_t bytes,uint64_t unmap,uint64_t release,uint64_t pages){
    unsigned bin=bytes<65536u?0u:bytes<1048576u?1u:2u;
    uint64_t values[5]={1,bytes,unmap,release,pages};
    for(unsigned i=0;i<5;i++)__atomic_fetch_add(&p1580_close_size[bin][i],values[i],__ATOMIC_RELAXED);
}
static uint64_t p1574_lifetime[18];
extern "C" uint64_t HakiosMaliP1574Lifetime(unsigned i){return i<18?__atomic_load_n(&p1574_lifetime[i],__ATOMIC_RELAXED):0;}
static void p1574_add(unsigned i,uint64_t n){__atomic_fetch_add(&p1574_lifetime[i],n,__ATOMIC_RELAXED);}
static uint64_t p1574_us(uint64_t start){uint64_t ns=0;absolutetime_to_nanoseconds(mach_absolute_time()-start,&ns);return ns/1000;}
static uint64_t p1575_hot[15];
extern "C" uint64_t HakiosMaliP1575Hot(unsigned i){return i<15?__atomic_load_n(&p1575_hot[i],__ATOMIC_RELAXED):0;}
static void p1575_add(unsigned i,uint64_t n){__atomic_fetch_add(&p1575_hot[i],n,__ATOMIC_RELAXED);}
static bool p1575_gate(unsigned slot){
    uint64_t start=mach_absolute_time();
    bool enabled=hakios_p1575_mali_profile()!=0;
    if(enabled){
        uint64_t ns=0;absolutetime_to_nanoseconds(mach_absolute_time()-start,&ns);
        p1575_add(slot,1);p1575_add(slot+1,ns);
    }
    return enabled;
}
static uint64_t p1583_reclaim[4],p1584_reclaim[4];
extern "C" uint64_t HakiosMaliP1584Reclaim(unsigned i){return i<4?__atomic_load_n(&p1584_reclaim[i],__ATOMIC_RELAXED):0;}
extern "C" uint64_t HakiosMaliP1583Reclaim(unsigned i){return i<4?__atomic_load_n(&p1583_reclaim[i],__ATOMIC_RELAXED):0;}
static bool p11_dispose(struct mali_buffer *b,bool *busy83=nullptr){
    bool trace=p1575_gate(4);
    bool priv=trace && b->p1568_private_wc && !b->user && !b->surface;
    uint64_t start=trace?mach_absolute_time():0,stats[2]={0},unmap80=0,release80=0;
    if(busy83)*busy83=false;
    bool ok=priv?(busy83?hakios_p1583_try_unmap_private(b->address,b->size,stats,busy83):
        hakios_mali_unmap_private_checked(b->address,b->size,stats)):hakios_mali_unmap_checked(b->address,b->size);
    if(busy83 && *busy83)return false; // no PTE or backing touched; not an unmap failure
    if(trace){
        unmap80=p1574_us(start);p1574_add(0,1);p1574_add(1,!ok);p1574_add(2,unmap80);
        if(priv){p1574_add(3,ok);p1574_add(4,stats[0]);p1574_add(5,stats[1]);}
        start=mach_absolute_time();
    }
    if(!ok)return false;
    if(b->user)b->memory->complete();
    if(trace){p1574_add(6,p1574_us(start));start=mach_absolute_time();}
    b->memory->release();
    if(trace){release80=p1574_us(start);p1574_add(7,release80);start=mach_absolute_time();}
    if(b->surface)MiniIOSurfaceDrop(b->surface);
    if(trace){p1574_add(8,p1574_us(start));p1574_add(9,1);p1580_close_account(b->size,unmap80,release80,priv?stats[0]:0);}
    bzero(b,sizeof(*b));
    return true;
}
void HakiosMaliReap(void){
    if(!gMaliLock || !__atomic_load_n(&p11_pending,__ATOMIC_ACQUIRE))return;
    IOLockLock(gMaliLock);
    for(;;){
        struct mali_buffer **link=&p11_deferred;
        while(*link && !hakios_mali_reclaim_safe((*link)->last_seq))link=&(*link)->deferred_next;
        if(!*link)break;
        struct mali_buffer *b=*link;
        struct mali_buffer *next=b->deferred_next;
        OSObject *owner=b->deferred_owner;
        uint64_t size=b->size;
        bool deferred83=b->p1583_deferred;
        bool medium84=size>=65536u;
        uint64_t began85=b->deferred_at85;
        if(!p11_dispose(b))break;
        if(deferred83 && began85)p1585_age_account(medium84,began85,mach_absolute_time());
        *link=next;
        __atomic_sub_fetch(&p11_deferred_bytes,size,__ATOMIC_RELAXED);
        __atomic_sub_fetch(&p11_pending,1u,__ATOMIC_RELEASE);
        __atomic_add_fetch(&p11_reclaimed,1u,__ATOMIC_RELAXED);
        if(deferred83){
            if(medium84)__atomic_fetch_add(&p1584_reclaim[3],1,__ATOMIC_RELAXED);
            else __atomic_fetch_add(&p1583_reclaim[3],1,__ATOMIC_RELAXED);
        }
        IOLockUnlock(gMaliLock);
        owner->release(); /* may destroy the user-client, never under its lock */
        IOLockLock(gMaliLock);
    }
    IOLockUnlock(gMaliLock);
}
void HakiosMaliP12711Stats(char *out,size_t size){
    snprintf(out,size,"version=1 wrapped=%u align4=%u align16=%u full_extent=%u cache_missing=%u clean_skipped=%u deferred=%u deferred_bytes=%llu reclaimed=%u highwater=%u pressure=%u fence_timeout=%u ro_live=0",
        __atomic_load_n(&p11_wrapped,__ATOMIC_RELAXED),__atomic_load_n(&p11_aligned4,__ATOMIC_RELAXED),
        __atomic_load_n(&p11_aligned16,__ATOMIC_RELAXED),__atomic_load_n(&p11_full_extent,__ATOMIC_RELAXED),
        __atomic_load_n(&p11_cache_missing,__ATOMIC_RELAXED),__atomic_load_n(&p11_clean_skipped,__ATOMIC_RELAXED),
        __atomic_load_n(&p11_pending,__ATOMIC_ACQUIRE),(unsigned long long)__atomic_load_n(&p11_deferred_bytes,__ATOMIC_RELAXED),
        __atomic_load_n(&p11_reclaimed,__ATOMIC_RELAXED),__atomic_load_n(&p11_highwater,__ATOMIC_RELAXED),
        __atomic_load_n(&p11_pressure,__ATOMIC_RELAXED),__atomic_load_n(&p11_fence_timeout,__ATOMIC_RELAXED));
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/*
 * Whether the Mali is done with a surface's pixels, waiting for at most so many milliseconds: what the display asks
 * before it shows a surface (MiniIOSurfaceDrawn()). The surface's `maliSeq` is the last job that names it (0: none, so
 * nothing to wait for), or MALI_SEQ_PENDING while the program drawing into it has not sent its frame yet: that is waited
 * out first, asking again every 200 us, and then the job.
 */
#define MALI_ASK_AGAIN_US       200

/*
 * The GPU here is not coherent with the processors (COHERENCY_ENABLE = 31, drivers/gpu/mali/hakios.mali.c): it reads and
 * writes memory, never the processors' caches. The buffers this client makes are mapped write-combining and need
 * nothing; an IOSurface's pixels are ordinary cached memory, written by programs (CoreAnimation's layers drawn by the
 * processor, uploads) and read by the processor (the display, which copies them to the panel; a program reading back).
 * So their cache lines are written back and invalidated, to the point of coherency, around the GPU's use of them:
 *   - before a job that names one is queued, where a processor may have written the pixels since they were last
 *     cleaned: IOSurface asks a writer to lock the surface for writing, which changes its seed (MiniIOSurfaceLines(); a
 *     device's writes keep the lines' state). Not under the lock every request takes, and not again at every submission
 *     that names the surface: a framebuffer the GPU draws into frame after frame was cleaned whole at each of them (5 MB,
 *     about 400 us of the submitting thread, docs/metal.md phase 7);
 *   - after a job that wrote one is waited for, by the display (HakiosMaliDrawn()) or by the program (WAIT_BO): what
 *     the GPU wrote is not hidden behind lines the processor fetched before.
 * Through the kernel's own mapping of the pixels (kpixels): the data caches are physically tagged, so that covers every
 * mapping of the same pages. An upstream port on a non-coherent Mali (the Infinix Hot 20's G52) saw some frames drawn
 * wrong and nothing here did this. Boot-arg mali_flush=0: not done (for measuring what it costs); mali_flush=2: before
 * every job that names a surface, whatever its seed (as before the seed was looked at, for comparing).
 */
static uint32_t gMaliFlush = 1;

static bool
flushSurface(MiniIOSurface * s)
{
    if(!gMaliFlush || !s || !s->kpixels || !s->info.allocSize)return false;
    /* Existing scan-out pool is write-combined. No maintenance required. */
    if(s->scanPhys)return true;
    FlushPoC_DcacheRegion((vm_offset_t)s->kpixels,s->info.allocSize);
    return true;
}

/* Cumulative counters only, bracketed by host. Do not change the existing
 * pending-publication or exact sequence wait path. */
static uint64_t p1543_surface_wait,p1543_surface_pending,p1543_surface_timeout,p1543_surface_ok,p1543_surface_ticks,p1543_surface_publish,p1543_surface_written;
void HakiosMaliP1543Surface(char *out,size_t size){
    snprintf(out,size,"version=1 waits=%llu pending=%llu timeout=%llu ok=%llu wait_ticks=%llu publish=%llu written=%llu scope=existing_surface_sequence_not_exact_writer_proof",
        (unsigned long long)__atomic_load_n(&p1543_surface_wait,__ATOMIC_RELAXED),
        (unsigned long long)__atomic_load_n(&p1543_surface_pending,__ATOMIC_RELAXED),
        (unsigned long long)__atomic_load_n(&p1543_surface_timeout,__ATOMIC_RELAXED),
        (unsigned long long)__atomic_load_n(&p1543_surface_ok,__ATOMIC_RELAXED),
        (unsigned long long)__atomic_load_n(&p1543_surface_ticks,__ATOMIC_RELAXED),
        (unsigned long long)__atomic_load_n(&p1543_surface_publish,__ATOMIC_RELAXED),
        (unsigned long long)__atomic_load_n(&p1543_surface_written,__ATOMIC_RELAXED));
}
static bool p1543_surface_result(unsigned gen,uint64_t begin,bool ok){
    if(gen && gen==hakios_p1543_wake_active()){
        __atomic_add_fetch(&p1543_surface_ticks,mach_absolute_time()-begin,__ATOMIC_RELAXED);
        if(ok)__atomic_add_fetch(&p1543_surface_ok,1,__ATOMIC_RELAXED);
        else __atomic_add_fetch(&p1543_surface_timeout,1,__ATOMIC_RELAXED);
    }
    return ok;
}
bool
HakiosMaliDrawn(MiniIOSurface * surface, uint64_t milliseconds)
{
	uint64_t seq = surface->maliSeq, interval, deadline, now, left = 0;

	if (seq == 0 || !hakios_mali_ready()) {
		return true;
	}
    unsigned gen=hakios_p1543_wake_active();uint64_t begin=gen?mach_absolute_time():0;
    if(gen){__atomic_add_fetch(&p1543_surface_wait,1,__ATOMIC_RELAXED);if(seq==MALI_SEQ_PENDING)__atomic_add_fetch(&p1543_surface_pending,1,__ATOMIC_RELAXED);}
	nanoseconds_to_absolutetime(milliseconds * NSEC_PER_MSEC, &interval);
	deadline = mach_absolute_time() + interval;
	while ((seq = surface->maliSeq) == MALI_SEQ_PENDING && mach_absolute_time() < deadline) {
		delay_for_interval(MALI_ASK_AGAIN_US, NSEC_PER_USEC);
	}
	if (seq == MALI_SEQ_PENDING) {
		return p1543_surface_result(gen,begin,false);
	}
	if (seq == 0) {
		return p1543_surface_result(gen,begin,true);
	}
	now = mach_absolute_time();
	if (now < deadline) {
		absolutetime_to_nanoseconds(deadline - now, &left);
	}
	if (!hakios_mali_wait(seq, left)) {
		return p1543_surface_result(gen,begin,false);
	}
	flushSurface(surface);                  /* what the GPU drew, not lines the processor read before it */
	return p1543_surface_result(gen,begin,true);
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

class HakiosMali : public IOService
{
	OSDeclareDefaultStructors(HakiosMali);

public:
	virtual bool start(IOService * provider) APPLE_KEXT_OVERRIDE;
};

OSDefineMetaClassAndStructors(HakiosMali, IOService);

bool
HakiosMali::start(IOService * provider)
{
	if (!IOService::start(provider)) {
		return false;
	}
	setProperty(kIOUserClientClassKey, "HakiosMaliUserClient");
	setName("HakiosMali");
	registerService();
	return true;
}

void
HakiosMaliStart(void)
{
	IOService * provider = IOService::getPlatform();
	HakiosMali * gpu;

	gMaliLock = IOLockAlloc();
	(void)PE_parse_boot_argn("mali_flush", &gMaliFlush, sizeof(gMaliFlush));
	gpu = OSTypeAlloc(HakiosMali);
	if (gpu == NULL || provider == NULL || !gpu->init() || !gpu->attach(provider)) {
		OSSafeReleaseNULL(gpu);
		IOLog("HakiosMali: cannot create the service\n");
		return;
	}
	if (!gpu->start(provider)) {
		gpu->detach(provider);
		IOLog("HakiosMali: the service did not start\n");
	}
	gpu->release();
	IOLog("HakiosMali: the GPU is there for programs to draw with\n");
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

class HakiosMaliUserClient : public IOUserClient
{
	OSDeclareDefaultStructors(HakiosMaliUserClient);

	struct mali_buffer *    fBuffers;               /* handle n is fBuffers[n - 1] */
	uint32_t                fNextBuffer;
	uint32_t                fSubmits, fFailed, fRequests;
	uint32_t                fOwner;                 /* its number among the clients, for the queue (hakios.mali.c) */
	task_t                  fTask;
    bool                    fClosing;

	struct mali_buffer * buffer(uint32_t handle);
	bool freeBuffer(struct mali_buffer * b,bool allow83=false);
	IOReturn createBO(struct drm_panfrost_create_bo * request);
	struct mali_buffer * newBuffer(IOMemoryDescriptor * memory, uint64_t from, uint64_t size, uint32_t * handle,
	    uint32_t flags, bool privateBatch=false, uint64_t *stats=NULL);
	IOReturn surfaceBuffer(struct mali_surface * request);
	IOReturn userBuffer(struct mali_user_memory * request);
	IOReturn syncBuffer(const struct mali_sync * request);
	IOReturn submit(struct drm_panfrost_submit * request);
	IOReturn closeBuffer(uint32_t handle);

public:
	virtual bool initWithTask(task_t owningTask, void * securityID, UInt32 type, OSDictionary * properties) APPLE_KEXT_OVERRIDE;
	virtual bool start(IOService * provider) APPLE_KEXT_OVERRIDE;
	virtual IOReturn clientClose(void) APPLE_KEXT_OVERRIDE;
	virtual void free(void) APPLE_KEXT_OVERRIDE;
	virtual IOReturn clientMemoryForType(UInt32 type, IOOptionBits * options, IOMemoryDescriptor ** memory) APPLE_KEXT_OVERRIDE;
	virtual IOReturn externalMethod(uint32_t selector, IOExternalMethodArguments * args,
	    IOExternalMethodDispatch * dispatch, OSObject * target, void * reference) APPLE_KEXT_OVERRIDE;
};

OSDefineMetaClassAndStructors(HakiosMaliUserClient, IOUserClient);

bool
HakiosMaliUserClient::initWithTask(task_t owningTask, void * securityID, UInt32 type, OSDictionary * properties)
{
	if (!IOUserClient::initWithTask(owningTask, securityID, type, properties)) {
		return false;
	}
	fTask = owningTask;
	return true;
}

bool
HakiosMaliUserClient::start(IOService * provider)
{
	if (!hakios_mali_ready() || !IOUserClient::start(provider)) {
		IOLog("HakiosMali: a client could not be started\n");
		return false;
	}
	IOLog("HakiosMali: a client opened the GPU\n");
	fOwner = (uint32_t) OSIncrementAtomic((SInt32 *) &gMaliClients) + 1;
    fClosing=false;
	fBuffers = IONewZero(struct mali_buffer, MALI_BUFFERS);
	return fBuffers != NULL;
}

struct mali_buffer *
HakiosMaliUserClient::buffer(uint32_t handle)
{
	if (fClosing || handle == 0 || handle > MALI_BUFFERS || fBuffers[handle - 1].memory == NULL || fBuffers[handle - 1].closing) {
		return NULL;
	}
	return &fBuffers[handle - 1];
}

/* With the lock held. */
bool
HakiosMaliUserClient::freeBuffer(struct mali_buffer * b,bool allow83)
{
    if(b->deferred_owner)return false;
    b->closing=true;
    bool trace75=hakios_p1575_mali_profile()!=0;
    uint64_t start75=trace75?mach_absolute_time():0;
    bool safe75=hakios_mali_reclaim_safe(b->last_seq);
    if(trace75){p1575_add(6,1);p1575_add(7,p1574_us(start75));start75=mach_absolute_time();}
    bool busy83=false;
    // P1584 extends the proven small path to 64–256KiB, under the SAME
    // global pending/byte limits. Larger, imported and live BOs are unchanged.
    bool small84=b->size<65536u, medium84=b->size>=65536u && b->size<=262144u;
    bool try83=allow83 && trace75 && safe75 && b->p1568_private_wc && !b->user && !b->surface &&
        (small84 || medium84) && __atomic_load_n(&p11_pending,__ATOMIC_RELAXED)<32u &&
        __atomic_load_n(&p11_deferred_bytes,__ATOMIC_RELAXED)<(2ull<<20)-b->size &&
        hakios_p1583_reap_due();
    uint64_t *reclaim84=medium84?p1584_reclaim:p1583_reclaim;
    if(try83)__atomic_fetch_add(&reclaim84[0],1,__ATOMIC_RELAXED);
    bool disposed75=safe75 && p11_dispose(b,try83?&busy83:nullptr);
    if(try83)__atomic_fetch_add(&reclaim84[busy83?1:2],1,__ATOMIC_RELAXED);
    if(trace75 && safe75){p1575_add(8,1);p1575_add(9,p1574_us(start75));}
    if(disposed75)return false;
    if(trace75)p1575_add(10,1);
    /* Keep the slot reserved and retain the owner even across clientClose.
     * No wait while holding the global lock, no unsafe timeout unmap. */
    retain();
    b->deferred_owner=this;
    b->p1583_deferred=busy83;
    b->deferred_at85=busy83?mach_absolute_time():0;
    b->deferred_next=p11_deferred;p11_deferred=b;
    __atomic_add_fetch(&p11_deferred_bytes,b->size,__ATOMIC_RELAXED);
    uint32_t n=__atomic_add_fetch(&p11_pending,1u,__ATOMIC_RELEASE);
    if(n>__atomic_load_n(&p11_highwater,__ATOMIC_RELAXED))
        __atomic_store_n(&p11_highwater,n,__ATOMIC_RELAXED);
    return busy83;
}

/*
 * A handle and GPU addresses for `size` bytes of `memory` from byte `from` on, every page entered into the GPU's tables.
 * `flags` are Linux's PANFROST_BO_*: without NOEXEC the GPU may run code from it, and its addresses do not cross a 16 MB
 * line (hakios_mali_address()).
 * With the lock held; NULL: no handle, no addresses, or a page that would not go in. The caller sets `memory` (and
 * `surface`) of what comes back.
 */
struct mali_buffer *
HakiosMaliUserClient::newBuffer(IOMemoryDescriptor * memory, uint64_t from, uint64_t size, uint32_t * handle,
    uint32_t flags, bool privateBatch, uint64_t *stats)
{
	struct mali_buffer * b = NULL;
	bool mapped = true;
    if(fClosing || __atomic_load_n(&p11_pending,__ATOMIC_RELAXED)>=P11_ZOMBIE_LIMIT ||
       __atomic_load_n(&p11_deferred_bytes,__ATOMIC_RELAXED)>=P11_ZOMBIE_BYTES){
        __atomic_add_fetch(&p11_pressure,1u,__ATOMIC_RELAXED);return NULL;
    }

	for (uint32_t n = 0; n < MALI_BUFFERS; n++) {
		uint32_t i = (fNextBuffer + n) % MALI_BUFFERS;

		if (fBuffers[i].memory == NULL) {
			b = &fBuffers[i];
			*handle = i + 1;
			fNextBuffer = i + 1;
			break;
		}
	}
	if (b == NULL) {
		IOLog("HakiosMali: no handles left\n");
		return NULL;
	}
    uint64_t stage72=stats?mach_absolute_time():0;
	b->address = hakios_mali_address(size, !(flags & PANFROST_BO_NOEXEC));
    if(stats){absolutetime_to_nanoseconds(mach_absolute_time()-stage72,&stats[0]);stage72=mach_absolute_time();}
    privateBatch=privateBatch && !from && !(flags&kMaliBufferReadOnly);
	/* every 4 KB of it: the GPU's pages, a quarter of the kernel's 16 KB ones */
	for (uint64_t offset = 0; offset < size && mapped && b->address != 0;) {
		IOByteCount length = 0;
		addr64_t phys = memory->getPhysicalSegment(from + offset, &length, kIOMemoryMapperNone);

		/* (hakios_mali_map() takes only memory the kernel manages: pmap_valid_address()) */
        unsigned pages=privateBatch?p1572_segment_pages(phys,length,size-offset):1u;
        if(stats)stats[3]++;
        if(privateBatch){
            mapped=pages && hakios_mali_map_private_batch(b->address+offset,phys,pages);
        }else{
		    mapped = phys != 0 && (phys&4095u)==0 && length>=4096u && ((flags & kMaliBufferReadOnly) ? hakios_mali_map_read_only(b->address + offset, phys) :
		        hakios_mali_map(b->address + offset, phys));
        }
        if(mapped){offset+=(uint64_t)pages*4096u;if(stats)stats[4]+=pages;}
	}
    if(stats){absolutetime_to_nanoseconds(mach_absolute_time()-stage72,&stats[1]);stage72=mach_absolute_time();}
	if (b->address == 0 || !mapped) {
		if (b->address != 0) {
			hakios_mali_unmap(b->address, size);
		}
		bzero(b, sizeof(*b));
		IOLog("HakiosMali: a buffer of %llu bytes cannot be entered into the GPU's address space\n", size);
		return NULL;
	}
	hakios_mali_mapped();
    if(stats)absolutetime_to_nanoseconds(mach_absolute_time()-stage72,&stats[2]);
	if (gMaliBuffers < 32) {
		gMaliMade[gMaliBuffers] = (struct mali_made) { b->address, size, (uint32_t) size, flags };
	}
	OSIncrementAtomic((SInt32 *) &gMaliBuffers);
	b->size = size;
    b->generation=++p11_next_generation;
	return b;
}

/* Monotonic counters survive a lost serial prefix. Read-only relaxed
 * snapshots; no new lock on the GPU or I/O paths. */
static uint64_t p1573_bo[20],p1573_close[7];
static void p1573_add(uint64_t *v,uint64_t n){__atomic_fetch_add(v,n,__ATOMIC_RELAXED);}
extern "C" uint64_t HakiosMaliP1573BO(unsigned i){return i<20?__atomic_load_n(&p1573_bo[i],__ATOMIC_RELAXED):0;}
extern "C" uint64_t HakiosMaliP1573Close(unsigned i){return i<7?__atomic_load_n(&p1573_close[i],__ATOMIC_RELAXED):0;}
static uint64_t p1573_elapsed(uint64_t start){uint64_t ns=0;absolutetime_to_nanoseconds(mach_absolute_time()-start,&ns);return ns/1000;}
/* With the lock held. */
IOReturn
HakiosMaliUserClient::createBO(struct drm_panfrost_create_bo * request)
{
	uint64_t size = round_page_64(request->size);
	IOBufferMemoryDescriptor * memory;
	struct mali_buffer * b;

	if (size == 0 || size > MALI_BUFFER_MAX) {
		return kIOReturnBadArgument;
	}
    uint64_t entire75=mach_absolute_time();
    bool profile73=p1575_gate(0);
    bool batch72=profile73 && !(request->flags&kMaliBufferReadOnly);
    p1573_add(&p1573_bo[0],1);
    p1573_add(&p1573_bo[1],profile73);
    p1573_add(&p1573_bo[2],batch72);
    p1573_add(&p1573_bo[3],size);
    p1573_add(&p1573_bo[size<65536u?4:size<1048576u?5:6],1);
    static unsigned budget72[2],small73[2];
    uint64_t now72=mach_absolute_time(),ns72=0;
    if(profile73)absolutetime_to_nanoseconds(now72,&ns72);
    unsigned late73=ns72>=310000000000ull;
    bool trace72=batch72 && size>=1048576u && __atomic_fetch_add(&budget72[late73],1u,__ATOMIC_RELAXED)<24u;
    bool smallTrace73=profile73 && size<1048576u && __atomic_fetch_add(&small73[late73],1u,__ATOMIC_RELAXED)<4u;
    uint64_t stats72[5]={0},alloc72=0;
    uint64_t start72=profile73?mach_absolute_time():0;
	memory = IOBufferMemoryDescriptor::inTaskWithOptions(kernel_task, kIODirectionInOut | kIOMemoryKernelUserShared |
	    kIOMapWriteCombineCache, (vm_size_t) size, PAGE_SIZE);
	if (memory == NULL) {
        if(profile73){p1575_add(11,1);p1575_add(12,p1574_us(entire75));}
        p1573_add(&p1573_bo[7],1);
		IOLog("HakiosMali: no memory for a buffer of %llu bytes\n", size);
		return kIOReturnNoMemory;
	}
    if(profile73){
        absolutetime_to_nanoseconds(mach_absolute_time()-start72,&alloc72);
        unsigned bin=size<65536u?0u:size<1048576u?1u:2u;
        p1574_add(10+bin,alloc72/1000);
        p1574_add(13+bin,size);
        p1574_add(16,1);
        if(size>=1048576u)p1574_add(17,1);
    }
	b = newBuffer(memory, 0, size, &request->handle, request->flags,batch72,profile73?stats72:NULL);
    if(profile73){
        p1573_add(&p1573_bo[8],b==NULL);
        p1573_add(&p1573_bo[9],b!=NULL);
        p1573_add(&p1573_bo[10],stats72[3]);
        p1573_add(&p1573_bo[11],stats72[4]);
        p1573_add(&p1573_bo[12],alloc72/1000);
        p1573_add(&p1573_bo[13],stats72[0]/1000);
        p1573_add(&p1573_bo[14],stats72[1]/1000);
        p1573_add(&p1573_bo[15],stats72[2]/1000);
        if(batch72 && b){
            p1573_add(&p1573_bo[16],1);
            p1573_add(&p1573_bo[17],stats72[3]);
            p1573_add(&p1573_bo[18],stats72[4]);
        }
    }
    if(smallTrace73){
        p1573_add(&p1573_bo[19],1);
        hakios_keep("p1573-bo: at=%llu bytes=%llu batch=%u seg=%llu pages=%llu alloc_us=%llu map_us=%llu ok=%u",
            (unsigned long long)now72,(unsigned long long)size,(unsigned)batch72,
            (unsigned long long)stats72[3],(unsigned long long)stats72[4],(unsigned long long)(alloc72/1000),
            (unsigned long long)(stats72[1]/1000),(unsigned)(b!=NULL));
    }
    if(trace72)p1573_add(&p1573_bo[19],1);
    if(trace72)hakios_keep("p1572-bo: at=%llu bytes=%llu alloc_us=%llu va_us=%llu map_us=%llu publish_us=%llu batches=%llu pages=%llu ok=%u scope=private_wc_create_only",
        (unsigned long long)now72,(unsigned long long)size,(unsigned long long)(alloc72/1000),
        (unsigned long long)(stats72[0]/1000),(unsigned long long)(stats72[1]/1000),(unsigned long long)(stats72[2]/1000),
        (unsigned long long)stats72[3],(unsigned long long)stats72[4],(unsigned)(b!=NULL));
	if (b == NULL) {
		memory->release();
        if(profile73){p1575_add(11,1);p1575_add(12,p1574_us(entire75));}
		return kIOReturnNoMemory;
	}
	b->memory = memory;
    b->p1568_private_wc=true; // exact createBO allocation, never imported pages
	request->offset = b->address;
	hakios_mali_tag(b->address, 1, 0, 0, 0, 0, 0);
    if(profile73){p1575_add(11,1);p1575_add(12,p1574_us(entire75));}
	return kIOReturnSuccess;
}

/*
 * The pixels of an IOSurface as a buffer, from the page after the surface's shared state on (MiniIOSurface.h): what the
 * window server draws into, and what is shown. The surface is held for as long as the buffer is there; a surface that is
 * a buffer of this client's already is that buffer again. Asked only to describe (kMaliDescribe), no buffer is made. As
 * HakiosGPU's.
 */
/* Bounded failure evidence, not an import-policy override. */
/* Exact backing witness from the rejected request, not a later lookup.
 * Do not expose user addresses. Full descriptor extent is not a seal. */
static void p11_wrapped_reject(struct mali_surface *request, MiniIOSurface *s){
    bool a4=(s->clientAddress&4095u)==0,a16=(s->clientAddress&PAGE_MASK)==0;
    uint64_t extent=s->client->getLength(),map=s->clientMap?s->clientMap->getLength():0;
    uint64_t alloc=s->info.allocSize;
    bool full=a16 && alloc && !(alloc&PAGE_MASK) && extent>=alloc && map>=alloc;
    unsigned group=alloc>=1024u*1024u?1u:0u;
    /* Match the bridge failure to its actual retained surface, before
     * PRIME/format checks. No additional map, retain or address exposure. */
    static unsigned p1561_describe_claim;
    if(group && request->handle==kMaliDescribe && hakios_p1561_requested() &&
       __atomic_fetch_add(&p1561_describe_claim,1u,__ATOMIC_RELAXED)<16u)
        hakios_keep("p1561-drm-deny: at=%llu sid=%u sel=7e raw=%08x alloc=%llu desc=%llu map=%llu tail=%llu full=%u kp=%u reason=wrapped_client",
            (unsigned long long)mach_absolute_time(),request->surface,(unsigned)kIOReturnUnsupported,
            (unsigned long long)alloc,(unsigned long long)extent,(unsigned long long)map,
            (unsigned long long)((0ull-alloc)&PAGE_MASK),(unsigned)full,(unsigned)(s->kpixels!=NULL));
    unsigned at=__atomic_fetch_add(&p12_backing_claim[group],1u,__ATOMIC_RELAXED);
    if(at<8){
        p12_backing_record &r=p12_backing[group*8+at];
        r.id=request->surface;r.raw=(uint32_t)kIOReturnUnsupported;r.alloc=alloc;r.desc=extent;r.map=map;r.offset=s->info.offset;
        r.flags=(a4?1u:0u)|(a16?2u:0u)|(full?4u:0u)|(s->kpixels?8u:0u)|(request->handle==kMaliDescribe?16u:0u);
        __atomic_store_n(&r.ready,1u,__ATOMIC_RELEASE);
    }
    /* Fresh wake-specific backing witness, not a new map. The existing
     * first-boot pages can be exhausted before a wake. */
    static unsigned wake_gen,wake_count;
    unsigned gen=hakios_p1543_wake_active();
    if(gen){
        if(gen!=wake_gen){wake_gen=gen;wake_count=0;}
        if(wake_count++<16)hakios_keep("p1544-import: gen=%u id=%u describe=%u raw=%08x a4=%u a16=%u alloc=%llu desc=%llu map=%llu offset=%u full=%u kp=%u seal=0",
            gen,request->surface,request->handle==kMaliDescribe,(unsigned)kIOReturnUnsupported,a4,a16,
            (unsigned long long)alloc,(unsigned long long)extent,(unsigned long long)map,s->info.offset,full,s->kpixels!=NULL);
    }
    __atomic_add_fetch(&p11_wrapped,1u,__ATOMIC_RELAXED);
    if(a4)__atomic_add_fetch(&p11_aligned4,1u,__ATOMIC_RELAXED);
    if(a16)__atomic_add_fetch(&p11_aligned16,1u,__ATOMIC_RELAXED);
    if(full)__atomic_add_fetch(&p11_full_extent,1u,__ATOMIC_RELAXED);
    if(!s->kpixels || !s->clientMap || map<alloc)__atomic_add_fetch(&p11_cache_missing,1u,__ATOMIC_RELAXED);
    static unsigned small,large;
    unsigned *counter=alloc>=1024u*1024u?&large:&small;
    if((*counter)++<16u)
        hakios_keep("p12711-mali-import: id=%u describe=%u reason=1 raw=%08x a4=%u a16=%u alloc=%llu desc=%llu map=%llu offset=%u full=%u kp=%u seal=0",
            request->surface,request->handle==kMaliDescribe,(unsigned)kIOReturnUnsupported,a4,a16,
            (unsigned long long)alloc,(unsigned long long)extent,(unsigned long long)map,s->info.offset,full,s->kpixels!=NULL);
}
static void p12710SurfaceReject(struct mali_surface *request, MiniIOSurface *s, unsigned reason)
{
	static volatile SInt32 counts[4];
	if (reason >= 4 || counts[reason] >= 16 || OSIncrementAtomic(&counts[reason]) >= 16)
		return;
	if (s != NULL)
		IOLog("p12710-mali-import: id=%u describe=%u reason=%u w=%u h=%u stride=%u format=%08x planes=%u\n", request->surface, request->handle == kMaliDescribe, reason, s->info.width, s->info.height, s->info.bytesPerRow, s->info.pixelFormat, s->info.planeCount);
	else
		IOLog("p12710-mali-import: id=%u describe=%u reason=%u\n", request->surface, request->handle == kMaliDescribe, reason);
}

IOReturn
HakiosMaliUserClient::surfaceBuffer(struct mali_surface * request)
{
	MiniIOSurface * s = MiniIOSurfaceCopy(request->surface);
	struct mali_buffer * b = NULL;
	IOMemoryDescriptor * memory;
	uint64_t size;

	if (s == NULL) {
		p12710SurfaceReject(request, s, 0);
		return kIOReturnNotFound;
	}
	if (s->client != NULL) {                /* a program's own memory with a surface around it: not whole pages */
		p12710SurfaceReject(request, s, 1);
        p11_wrapped_reject(request,s);
		MiniIOSurfaceDrop(s);
		return kIOReturnUnsupported;
	}
	size = round_page_64(s->info.allocSize);
	/* (fb_zc: the pixels are the scan-out pool's, not the pages after the shared state) */
	memory = s->scan != NULL ? IOSubMemoryDescriptor::withSubRange(s->scan, 0, size, kIODirectionInOut) :
	    IOSubMemoryDescriptor::withSubRange(s->memory, PAGE_SIZE, size, kIODirectionInOut);
	if (memory == NULL || size == 0 || size > MALI_BUFFER_MAX) {
		p12710SurfaceReject(request, s, 2);
		OSSafeReleaseNULL(memory);
		MiniIOSurfaceDrop(s);
		return kIOReturnNoMemory;
	}
	request->size = size;
	request->offset = s->info.offset;
	request->rowBytes = s->info.bytesPerRow;
	request->width = s->info.width;
	request->height = s->info.height;
	request->pixelFormat = s->info.pixelFormat;
	request->planes = s->info.planeCount;
	if (request->handle == kMaliDescribe) {
		request->handle = 0;
		memory->release();
		MiniIOSurfaceDrop(s);
		return kIOReturnSuccess;
	}
	for (uint32_t i = 0; i < MALI_BUFFERS; i++) {
		if (fBuffers[i].memory != NULL && fBuffers[i].surface == s) {
            if(fBuffers[i].closing){memory->release();MiniIOSurfaceDrop(s);return kIOReturnBusy;}
			b = &fBuffers[i];
			request->handle = i + 1;
			break;
		}
	}
	if (b != NULL) {
		memory->release();
		MiniIOSurfaceDrop(s);
		return kIOReturnSuccess;
	}
	b = s->scan != NULL ? newBuffer(s->scan, 0, size, &request->handle, PANFROST_BO_NOEXEC) :
	    newBuffer(s->memory, PAGE_SIZE, size, &request->handle, PANFROST_BO_NOEXEC);
	if (b == NULL) {
		p12710SurfaceReject(request, s, 3);
		memory->release();
		MiniIOSurfaceDrop(s);
		return kIOReturnNoMemory;
	}
	b->memory = memory;
	b->surface = s;
	hakios_mali_tag(b->address, 2, s->info.width, s->info.height, s->info.bytesPerRow, s->info.pixelFormat,
	    (uint32_t) s->info.offset);
	return kIOReturnSuccess;
}

/*
 * Pages of the client's own as a buffer, as Linux's userptr and HakiosGPU's request 0x7d: wired for as long as the buffer
 * is there and entered into the GPU's address space. Vulkan's VK_EXT_external_memory_host over it (PanVK,
 * tools/mesa/panvk/panvk-host-memory.patch): Metal's no-copy buffers, which metal2vulkan otherwise copies at every
 * commit. They are ordinary cached memory, which the GPU does not see through the processors' caches: whoever writes them
 * cleans its lines before a job reads them, and invalidates them before it reads what a job wrote (PanVK's
 * vkFlushMappedMemoryRanges and vkInvalidateMappedMemoryRanges over its non-coherent type, which metal2vulkan calls, and
 * which ask this client to do it: kHakiosMaliSync, syncBuffer()).
 *
 * Pages the client may write are wired for writing, and the GPU may write them. Pages it may only read are wired for
 * reading and entered for the GPU to read only (kMaliUserReadOnly back in `flags`): a job that writes one faults, as
 * the processor would. The window server on Metal had 168 of its 353 no-copy buffers refused when only writable pages
 * were taken (docs/metal.md, phase 6), every one of them read only to it: CoreAnimation's images shared from other
 * processes (VM tag 51, shared, mapped by 3 to 40 of them) and read-only copies of its own (tag 7, up to 9 MB), which
 * metal2vulkan then copied in at every commit, 1.2 MB a commit.
 * Called without the lock: wiring may wait for the pages.
 */
IOReturn
HakiosMaliUserClient::userBuffer(struct mali_user_memory * request)
{
	IOMemoryDescriptor * memory;
	struct mali_buffer * b;
	IOReturn prepared;
	bool readOnly = false;

	if ((request->address & PAGE_MASK) || (request->size & PAGE_MASK) || request->size == 0 ||
	    request->size > MALI_BUFFER_MAX || fTask == NULL) {
		return kIOReturnBadArgument;
	}
	memory = IOMemoryDescriptor::withAddressRange(request->address, request->size, kIODirectionInOut, fTask);
	if (memory == NULL) {
		return kIOReturnNoMemory;
	}
	prepared = memory->prepare();
	if (prepared != kIOReturnSuccess) {
		/* not writable by the client: for reading, then */
		memory->release();
		memory = IOMemoryDescriptor::withAddressRange(request->address, request->size, kIODirectionOut, fTask);
		if (memory == NULL) {
			return kIOReturnNoMemory;
		}
		readOnly = true;
		prepared = memory->prepare();
	}
	if (prepared != kIOReturnSuccess) {
		static uint32_t said;

		if (said++ < 8) {
			IOLog("HakiosMali: pages at %#llx (%llu bytes) of the client's cannot be wired: %#x\n",
			    request->address, request->size, prepared);
		}
		memory->release();
		return kIOReturnVMError;
	}
	IOLockLock(gMaliLock);
	b = newBuffer(memory, 0, request->size, &request->handle,
	    PANFROST_BO_NOEXEC | (readOnly ? kMaliBufferReadOnly : 0));
	if (b != NULL) {
		b->memory = memory;
		b->user = true;
		hakios_mali_tag(b->address, 3, 0, 0, 0, 0, 0);
	}
	IOLockUnlock(gMaliLock);
	if (b == NULL) {
		memory->complete();
		memory->release();
		return kIOReturnNoMemory;
	}
	request->flags = readOnly ? kMaliUserReadOnly : 0;
	return kIOReturnSuccess;
}

/*
 * A range of a buffer's lines cleaned and invalidated to the point of coherency (kHakiosMaliSync): what PanVK's
 * vkFlushMappedMemoryRanges and vkInvalidateMappedMemoryRanges ask for the client's own pages (userBuffer), which are
 * cached and which the GPU does not see through the processors' caches. Before a job reads them, what the processors
 * wrote goes out to memory; after a job wrote them, the processors read memory, not lines fetched before.
 *
 * The program cannot do this itself at any speed: with the Exynos M3s up, EL0's cache maintenance by VA traps
 * (SCTLR_EL1.UCI clear, xnu patch 1511) and costs about 0.67 us a line, 44 ms for 4 MB, where here it is the
 * instruction's own cost; and iOS's sys_dcache_flush() is a DSB alone. Done on the kernel's alias of each page, as
 * patch 1511 does (the data caches are physically tagged), so a page the client unmapped meanwhile cannot fault the
 * kernel: the pages stay wired while the buffer is there, and the descriptor is held across the work, done without the
 * lock. An IOSurface's buffer has its pixels' lines done the same way through the kernel's mapping (flushSurface's);
 * a buffer this client made is write-combined, with nothing in a cache.
 */
static void
flushPhysical(uint64_t phys, uint64_t length)
{
	while (length != 0) {
		uint64_t n = PAGE_SIZE - (phys & PAGE_MASK);

		if (n > length) {
			n = length;
		}
		if (pmap_valid_address(phys)) {
			FlushPoC_DcacheRegion(phystokv(phys), (size_t) n);
		}
		phys += n;
		length -= n;
	}
}

IOReturn
HakiosMaliUserClient::syncBuffer(const struct mali_sync * request)
{
	IOMemoryDescriptor * memory = NULL;
	struct mali_buffer * b;
	uint64_t end;

	if (request->flags != 0) {
		return kIOReturnBadArgument;
	}
	IOLockLock(gMaliLock);
	b = buffer(request->handle);
	if (b == NULL || request->offset >= b->size) {
		IOLockUnlock(gMaliLock);
		return b == NULL ? kIOReturnNotFound : kIOReturnBadArgument;
	}
	end = request->size > b->size - request->offset ? b->size : request->offset + request->size;
	if (b->user) {
		memory = b->memory;
		memory->retain();
	} else if (b->surface != NULL && gMaliFlush && b->surface->kpixels != NULL && b->surface->scanPhys == 0 &&
	    request->offset < b->surface->info.allocSize) {
		uint64_t stop = end < b->surface->info.allocSize ? end : b->surface->info.allocSize;

		FlushPoC_DcacheRegion((vm_offset_t) b->surface->kpixels + request->offset, (size_t) (stop - request->offset));
	}
	IOLockUnlock(gMaliLock);
	for (uint64_t at = request->offset; memory != NULL && at < end;) {
		IOByteCount length = 0;
		addr64_t phys = memory->getPhysicalSegment(at, &length, kIOMemoryMapperNone);

		if (phys == 0 || length == 0) {
			break;
		}
		if (length > end - at) {
			length = (IOByteCount) (end - at);
		}
		flushPhysical(phys, length);
		at += length;
	}
	OSSafeReleaseNULL(memory);
	return kIOReturnSuccess;
}

/*
 * A job chain to the queue (kPanfrostSubmit): its number goes back in `jc`, and every buffer it names remembers it
 * (kPanfrostWaitBO, and no buffer is freed under a job that uses it). The client's buffer list is read first, without the
 * lock; the lines processors wrote into the surfaces it names are cleaned without it too; and a full queue is waited
 * out without it (hakios_mali_room()): the lock is every other client's, and the window server's display thread slept
 * here for room in a full queue with every other request held up behind it (docs/metal.md, phase 7). A surface the chain
 * writes (kMaliSubmitWritten) gets a new seed once the chain is queued, so a reader in another process sees that the
 * pixels changed, in the queue's order (a reader that saw the seed submits after this chain). A client whose jobs hung
 * too often is answered with no job (`jc` 0, done) and nothing is run (hakios.mali.c).
 */
IOReturn
HakiosMaliUserClient::submit(struct drm_panfrost_submit * request)
{
	if(request->bo_handle_count>4096)return kIOReturnBadArgument;
	uint32_t count = request->bo_handle_count;
	uint32_t * handles = NULL;
    uint64_t local_generation[64],*generations=local_generation;
	MiniIOSurface * clean[16], * written[16];
	uint32_t seeds[16], cleaned = 0, wrote = 0;
	uint64_t seq = 0;
	struct mali_buffer * b;

	OSIncrementAtomic((SInt32 *) &fSubmits);
	OSIncrementAtomic((SInt32 *) &gMaliSubmits);
	if (request->jc == 0) {
		return kIOReturnSuccess;
	}
	if (hakios_mali_refused(fOwner)) {
		request->jc = 0;
		return kIOReturnSuccess;
	}
	if (count != 0) {
		handles = (uint32_t *) IOMallocData(count * sizeof(uint32_t));
		if (handles == NULL) {
			return kIOReturnNoMemory;
		}
		if (copyin((user_addr_t) request->bo_handles, handles, count * sizeof(uint32_t)) != 0) {
			IOFreeData(handles, count * sizeof(uint32_t));
			return kIOReturnBadArgument;
		}
	}
    if(count>64){
        generations=(uint64_t*)IOMallocData(count*sizeof(uint64_t));
        if(!generations){IOFreeData(handles,count*sizeof(uint32_t));return kIOReturnNoMemory;}
    }
    IOLockLock(gMaliLock);
    bool initial_valid=!fClosing;
    for(uint32_t i=0;initial_valid && i<count;i++){
        b=buffer(handles[i]&~kMaliSubmitFlags);
        initial_valid=b!=NULL;
        if(b)generations[i]=b->generation;
    }
    IOLockUnlock(gMaliLock);
    if(!initial_valid){
        if(generations!=local_generation)IOFreeData(generations,count*sizeof(uint64_t));
        if(handles)IOFreeData(handles,count*sizeof(uint32_t));
        return kIOReturnBadArgument;
    }
	/* first what the processors wrote into the surfaces it names, out to memory (flushSurface), a few at a time */
	for (uint32_t i = 0; gMaliFlush && i < count;) {
		IOLockLock(gMaliLock);
		for (; i < count && cleaned < 16; i++) {
			uint32_t seed = 0;

			b = buffer(handles[i] & ~kMaliSubmitFlags);
			if (b != NULL && b->generation==generations[i] && b->surface != NULL && (MiniIOSurfaceLines(b->surface, &seed) || gMaliFlush == 2) &&
			    (clean[cleaned] = MiniIOSurfaceCopy(b->surface->sid)) != NULL) {
				seeds[cleaned++] = seed;
			}
		}
		IOLockUnlock(gMaliLock);
		for (uint32_t k = 0; k < cleaned; k++) {
			if(flushSurface(clean[k]))MiniIOSurfaceCleaned(clean[k], seeds[k]);
            else __atomic_add_fetch(&p11_clean_skipped,1u,__ATOMIC_RELAXED);
			MiniIOSurfaceDrop(clean[k]);
		}
		cleaned = 0;
	}
	IOLockLock(gMaliLock);
    for(;;){
        /* The close path may have run while cache maintenance or queue
         * admission released the lock. Never enqueue a closing handle. */
        bool valid=!fClosing;
        for(uint32_t i=0;valid && i<count;i++){
            b=buffer(handles[i]&~kMaliSubmitFlags);
            valid=b && b->generation==generations[i];
        }
        if(!valid){
            IOLockUnlock(gMaliLock);
            if(generations!=local_generation)IOFreeData(generations,count*sizeof(uint64_t));
            if(handles)IOFreeData(handles,count*sizeof(uint32_t));
            return kIOReturnBadArgument;
        }
        seq=hakios_mali_enqueue_for(request->jc,request->requirements&PANFROST_JD_REQ_FS,fOwner);
        if(seq){p1522_gpu_note(fOwner,(request->requirements&PANFROST_JD_REQ_FS)!=0);p1543_owner_note(fOwner,(request->requirements&PANFROST_JD_REQ_FS)!=0);break;}
        IOLockUnlock(gMaliLock);
        hakios_mali_room();
        IOLockLock(gMaliLock);
    }
	for (uint32_t i = 0; i < count; i++) {
		b = buffer(handles[i] & ~kMaliSubmitFlags);
		if (b == NULL) {
			continue;
		}
		b->last_seq = seq;
		if (b->surface != NULL && !(handles[i] & kMaliSubmitSampled)) {
			b->surface->maliSeq = seq;      /* (HakiosMaliDrawn) */
            if(hakios_p1543_wake_active()){
                __atomic_add_fetch(&p1543_surface_publish,1,__ATOMIC_RELAXED);
                if(handles[i]&kMaliSubmitWritten)__atomic_add_fetch(&p1543_surface_written,1,__ATOMIC_RELAXED);
            }
			if ((handles[i] & kMaliSubmitWritten) && wrote < 16 && (written[wrote] = MiniIOSurfaceCopy(b->surface->sid)) != NULL) {
				wrote++;
			}
		}
	}
	IOLockUnlock(gMaliLock);
	for (uint32_t k = 0; k < wrote; k++) {
		MiniIOSurfaceWritten(written[k]);
		MiniIOSurfaceDrop(written[k]);
	}
    if(generations!=local_generation)IOFreeData(generations,count*sizeof(uint64_t));
	if (handles != NULL) {
		IOFreeData(handles, count * sizeof(uint32_t));
	}
	request->jc = seq;
	return kIOReturnSuccess;
}

/*
 * A buffer given back (DRM_IOCTL_GEM_CLOSE): not while a job queued or running may still use it, and that is waited
 * for without the lock (it was waited for, up to 2 s, with it).
 */
IOReturn
HakiosMaliUserClient::closeBuffer(uint32_t handle)
{
    uint64_t entire75=mach_absolute_time();
    bool trace73=p1575_gate(2);
    uint64_t stage73=trace73?mach_absolute_time():0;
    IOLockLock(gMaliLock);
    if(trace73){p1573_add(&p1573_close[0],1);p1573_add(&p1573_close[1],p1573_elapsed(stage73));}
    struct mali_buffer *b=buffer(handle);
    if(!b){IOLockUnlock(gMaliLock);if(trace73){p1575_add(13,1);p1575_add(14,p1574_us(entire75));}return kIOReturnNotFound;}
    b->closing=true;
    uint64_t seq=b->last_seq,gen=b->generation;
    IOLockUnlock(gMaliLock);
    /* Preserve the normal synchronous close; timeout is not permission
     * to unmap. Slot generation protects the out-of-lock wait. */
    if(trace73)stage73=mach_absolute_time();
    if(seq && !hakios_mali_wait(seq,2ull*NSEC_PER_SEC)){
        __atomic_add_fetch(&p11_fence_timeout,1u,__ATOMIC_RELAXED);
        if(trace73)p1573_add(&p1573_close[2],1);
    }
    if(trace73){p1573_add(&p1573_close[3],p1573_elapsed(stage73));stage73=mach_absolute_time();}
    IOLockLock(gMaliLock);
    if(trace73){p1573_add(&p1573_close[4],p1573_elapsed(stage73));stage73=mach_absolute_time();}
    bool deferred83=false;
    if(b->memory && b->generation==gen && b->closing)deferred83=freeBuffer(b,true);
    IOLockUnlock(gMaliLock);
    if(trace73){p1573_add(&p1573_close[5],p1573_elapsed(stage73));stage73=mach_absolute_time();}
    if(!deferred83)HakiosMaliReap(); // otherwise the queued worker reaps after retirement
    if(trace73){p1573_add(&p1573_close[6],p1573_elapsed(stage73));p1575_add(13,1);p1575_add(14,p1574_us(entire75));}
    return kIOReturnSuccess;
}

IOReturn
HakiosMaliUserClient::clientClose(void)
{
	IOLockLock(gMaliLock);
    fClosing=true;
	for (uint32_t i = 0; fBuffers != NULL && i < MALI_BUFFERS; i++) {
		if (fBuffers[i].memory != NULL) {
			freeBuffer(&fBuffers[i]);
		}
	}
	IOLockUnlock(gMaliLock);
    HakiosMaliReap();
	hakios_mali_forget(fOwner);
	if (fSubmits != 0) {
		IOLog("HakiosMali: a client goes after %u job chains, %u of them unfinished\n", fSubmits, fFailed);
	}
	terminate();
	return kIOReturnSuccess;
}

void
HakiosMaliUserClient::free(void)
{
	if (fBuffers != NULL) {
		IODelete(fBuffers, struct mali_buffer, MALI_BUFFERS);
		fBuffers = NULL;
	}
	IOUserClient::free();
}

IOReturn
HakiosMaliUserClient::clientMemoryForType(UInt32 type, IOOptionBits * options, IOMemoryDescriptor ** memory)
{
	struct mali_buffer * b;
	IOReturn ret = kIOReturnBadArgument;

	IOLockLock(gMaliLock);
	b = buffer(type);
	if (b != NULL) {
		b->memory->retain();
		*memory = b->memory;
		/* (fb_zc: the scan-out pool is no memory of the kernel's, and would be mapped as a device's: write-combined) */
		*options = b->surface != NULL && b->surface->scan != NULL ? kIOMapWriteCombineCache : 0;
		ret = kIOReturnSuccess;
	}
	IOLockUnlock(gMaliLock);
	return ret;
}

static uint64_t p1547_madvise_unlocked,p1550_param_unlocked,p1550_madvise_compact;
uint64_t HakiosMaliP1550Param(void){return __atomic_load_n(&p1550_param_unlocked,__ATOMIC_RELAXED);}
uint64_t HakiosMaliP1550Compact(void){return __atomic_load_n(&p1550_madvise_compact,__ATOMIC_RELAXED);}
uint64_t HakiosMaliP1547Madvise(void){return __atomic_load_n(&p1547_madvise_unlocked,__ATOMIC_RELAXED);}
IOReturn
HakiosMaliUserClient::externalMethod(uint32_t selector, IOExternalMethodArguments * args,
    IOExternalMethodDispatch * dispatch, OSObject * target, void * reference)
{
	union {
		struct drm_gem_close close;
		struct drm_panfrost_submit submit;
		struct drm_panfrost_wait_bo wait;
		struct drm_panfrost_create_bo create;
		struct drm_panfrost_mmap_bo mmap;
		struct drm_panfrost_get_param param;
		struct drm_panfrost_get_bo_offset offset;
		struct drm_panfrost_madvise madvise;
		struct mali_show show;
		struct mali_surface surface;
		struct mali_wait waitseq;
		struct mali_surface_seq sseq;
		struct mali_user_memory user;
		struct mali_sync sync;
		struct mali_written written;
	} r;
	size_t size = args->structureInputSize;
	struct mali_buffer * b;
	IOReturn ret = kIOReturnSuccess;

	if (args->structureInput == NULL || size > sizeof(r) || fBuffers == NULL) {
		return kIOReturnBadArgument;
	}
	if (!hakios_mali_ready()) {
		return kIOReturnNotReady;
	}
    if(selector==kPanfrostGetParam && (size!=sizeof(r.param) || !args->structureOutput || args->structureOutputSize<sizeof(r.param)))return kIOReturnBadArgument;
    /* Only complete immutable/no-op request shapes. No BO lookup, map,
     * lifetime or GPU MMIO change. Same outputs, including untouched
     * struct bytes. Do not clear the entire submit-sized union for these. */
    if(hakios_p1550_enabled()){
        if(selector==kPanfrostMadvise && size==sizeof(r.madvise) &&
           args->structureOutput && args->structureOutputSize>=size){
            memcpy(&r.madvise,args->structureInput,size);
            r.madvise.retained=1;
            memcpy(args->structureOutput,&r.madvise,size);
            args->structureOutputSize=(uint32_t)size;
            __atomic_fetch_add(&p1547_madvise_unlocked,1,__ATOMIC_RELAXED);
            __atomic_fetch_add(&p1550_madvise_compact,1,__ATOMIC_RELAXED);
            return kIOReturnSuccess;
        }
        if(selector==kPanfrostGetParam){
            memcpy(&r.param,args->structureInput,size);
            if(r.param.param==kMaliParamWrittenHandles || r.param.param==kMaliParamSampledHandles)r.param.value=1;
            else if(!hakios_mali_parameter(r.param.param,&r.param.value))ret=kIOReturnBadArgument;
            memcpy(args->structureOutput,&r.param,size);
            args->structureOutputSize=(uint32_t)size;
            __atomic_fetch_add(&p1550_param_unlocked,1,__ATOMIC_RELAXED);
            return ret;
        }
    }
	bzero(&r, sizeof(r));
	memcpy(&r, args->structureInput, size);

    /* MADVISE has never purged or touched a BO in this backend.
     * Preserve the common client/ready/shape gates and exact output.
     * The well-formed no-op does not need the global GPU buffer lock.
     * All other shapes retain the old path; no userspace ioctl bypass. */
    if(selector==kPanfrostMadvise && hakios_p1547_enabled() && size==sizeof(r.madvise) &&
       args->structureOutput && args->structureOutputSize>=size){
        r.madvise.retained=1;
        memcpy(args->structureOutput,&r,size);
        args->structureOutputSize=(uint32_t)size;
        __atomic_fetch_add(&p1547_madvise_unlocked,1,__ATOMIC_RELAXED);
        return kIOReturnSuccess;
    }

	/* the two waits, without holding everybody else up */
	if (selector == kHakiosMaliWait || selector == kPanfrostWaitBO) {
		uint64_t seq = r.waitseq.seq;
		int64_t timeout = r.waitseq.timeout_ns;
        unsigned kind=0,outcome=0;uint64_t generation=0;bool same=false,fast68=false;

		if (selector == kPanfrostWaitBO) {
			IOLockLock(gMaliLock);
			b = buffer(r.wait.handle);
			seq = b != NULL ? b->last_seq : 0;
            if(b){kind=b->surface?2u:(b->user?1u:0u);generation=b->generation;
                if(kind==0 && b->p1568_private_wc && generation && !b->closing && !fClosing && seq && hakios_p1568_private_ready(seq)){fast68=true;same=true;outcome=5u;}
            }
			IOLockUnlock(gMaliLock);
			timeout = r.wait.timeout_ns;
			if (b == NULL) {
                hakios_p1569_bo_missing();
				return kIOReturnNotFound;
			}
		}
		ret = fast68 || seq == 0 || hakios_p1567_wait(seq, timeout > 0 ? (uint64_t) timeout : 0,selector==kPanfrostWaitBO?&outcome:NULL) ? kIOReturnSuccess : kIOReturnTimeout;
        bool flushed=false;
		if (!fast68 && selector == kPanfrostWaitBO && ret == kIOReturnSuccess && seq != 0) {
			/* the program is about to read what the GPU wrote: a surface's lines invalidated (flushSurface) */
			IOLockLock(gMaliLock);
			b = buffer(r.wait.handle);
            same=b!=NULL && b->generation==generation && b->last_seq==seq && !b->closing;
			if (b != NULL && b->surface != NULL) {
				flushSurface(b->surface);flushed=true;
			}
			IOLockUnlock(gMaliLock);
		}
        if(selector==kPanfrostWaitBO){hakios_p1566_waitbo_observe(seq,ret==kIOReturnSuccess,flushed);hakios_p1567_waitbo_detail(kind,outcome,same);}
		if (args->structureOutput != NULL && args->structureOutputSize >= size) {
			memcpy(args->structureOutput, &r, size);
			args->structureOutputSize = (uint32_t) size;
		}
		return ret;
	}
	/* lines cleaned and invalidated, a client's pages without the lock held (syncBuffer) */
	if (selector == kHakiosMaliSync) {
		return syncBuffer(&r.sync);
	}
	/* a job chain, and a buffer given back: neither holds the lock while it waits (submit, closeBuffer) */
	if (selector == kPanfrostSubmit || selector == kDrmGemClose) {
		ret = selector == kPanfrostSubmit ? submit(&r.submit) : closeBuffer(r.close.handle);
		if (ret == kIOReturnSuccess && args->structureOutput != NULL && args->structureOutputSize >= size) {
			memcpy(args->structureOutput, &r, size);
			args->structureOutputSize = (uint32_t) size;
		}
		return ret;
	}
	/* pages of the client's: wired before the lock is taken (userBuffer) */
	if (selector == kHakiosMaliUserMemory) {
		ret = userBuffer(&r.user);
		if (ret == kIOReturnSuccess && args->structureOutput != NULL && args->structureOutputSize >= size) {
			memcpy(args->structureOutput, &r, size);
			args->structureOutputSize = (uint32_t) size;
		}
		return ret;
	}
	IOLockLock(gMaliLock);
	if (fRequests++ < 32) {                 /* the first ones a client makes, for following it from the log */
		IOLog("HakiosMali: request %#x, %zu bytes\n", selector, size);
	}
	switch (selector) {
	case kPanfrostGetParam:
		if (r.param.param == kMaliParamWrittenHandles) {
			r.param.value = 1;              /* (submit(): kMaliSubmitWritten) */
		} else if (r.param.param == kMaliParamSampledHandles) {
			r.param.value = 1;              /* (submit(): kMaliSubmitSampled) */
		} else if (!hakios_mali_parameter(r.param.param, &r.param.value)) {
			ret = kIOReturnBadArgument;
		}
		break;
	case kPanfrostCreateBO:
		ret = createBO(&r.create);
		break;
	case kPanfrostMmapBO:                   /* the offset is the handle: the program maps client memory of that type */
		ret = buffer(r.mmap.handle) != NULL ? kIOReturnSuccess : kIOReturnNotFound;
		r.mmap.offset = (uint64_t) r.mmap.handle << 12;
		break;
	case kPanfrostGetBOOffset:
		b = buffer(r.offset.handle);
		ret = b != NULL ? kIOReturnSuccess : kIOReturnNotFound;
		r.offset.offset = b != NULL ? b->address : 0;
		break;
	case kHakiosMaliSurface:
		ret = surfaceBuffer(&r.surface);
		break;
	case kHakiosMaliWritten:
		b = buffer(r.written.handle);
		if (b == NULL || b->surface == NULL || b->surface->sid != r.written.surface) {
			ret = kIOReturnNotFound;
		} else {
			MiniIOSurfaceWritten(b->surface);       /* (the surfaces' lock under this one, as MiniIOSurfaceCopy() elsewhere) */
		}
		break;
	case kHakiosMaliSurfaceSeq: {
		MiniIOSurface * surface = MiniIOSurfaceCopy(r.sseq.surface);

		if (surface != NULL) {
			/* drawing begins into a surface the display still holds (queued or being copied): what it
			 * shows would be part this frame, part the next -- counted, the first few by name */
			static uint32_t overDisplayed;

			if (r.sseq.seq == ~0ull && surface->useCount[0] != 0 && ++overDisplayed <= 8) {
				hakios_keep("HakiosMali: surface %u drawn into while the display holds it (%u so far)",
				    r.sseq.surface, overDisplayed);
			} else if (r.sseq.seq == ~0ull && surface->useCount[0] != 0 && (overDisplayed & 255) == 0) {
				hakios_keep("HakiosMali: surfaces drawn into while the display holds them: %u", overDisplayed);
			}
			surface->maliSeq = r.sseq.seq;
			MiniIOSurfaceDrop(surface);
			wakeup((caddr_t) &surface->maliSeq);
		} else {
			ret = kIOReturnNotFound;
		}
		break;
	}
	case kHakiosMaliShow: {
		struct mali_show * show = (struct mali_show *) &r;
		uint64_t bytes = (uint64_t) show->rowBytes * show->height;
		uint8_t * pixels;

		if (show->width == 0 || show->width > 4096 || show->height == 0 || show->height > 4096 ||
		    show->rowBytes < 4 * show->width || (pixels = (uint8_t *) IOMallocData(bytes)) == NULL) {
			ret = kIOReturnBadArgument;
			break;
		}
		if (copyin((user_addr_t) show->pixels, pixels, bytes) != 0) {
			ret = kIOReturnVMError;
		} else {
			MiniIOMobileFramebufferShow(pixels, show->width, show->height, show->rowBytes);
			gMaliShown++;
		}
		IOFreeData(pixels, bytes);
		break;
	}
	case kPanfrostWaitBO:                   /* (answered above, without the lock) */
		ret = buffer(r.wait.handle) != NULL ? kIOReturnSuccess : kIOReturnNotFound;
		break;
	case kPanfrostMadvise:
		r.madvise.retained = 1;
		break;
	default:
		IOLog("HakiosMali: request %#x (%zu bytes) is not known here\n", selector, size);
		ret = kIOReturnUnsupported;
		break;
	}
	IOLockUnlock(gMaliLock);

	if (args->structureOutput != NULL && args->structureOutputSize >= size) {
		memcpy(args->structureOutput, &r, size);
		args->structureOutputSize = (uint32_t) size;
	}
	return ret;
}
