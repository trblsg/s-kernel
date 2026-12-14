import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8').replace(/\r\n/g,'\n');
const c=read('drivers/gpu/mali/hakios.mali.c'),cpp=read('drivers/gpu/mali/hakios.mali.cpp');
const cut=(s,a,b)=>{const i=s.indexOf(a),j=s.indexOf(b,i+1);assert(i>=0&&j>i,a);return s.slice(i,j)};
const batch=cut(c,'static uint64_t p1576_map[','bool\nhakios_mali_map(');
const impl=cut(cpp,'struct mali_buffer *\nHakiosMaliUserClient::newBuffer','/* Monotonic counters survive a lost serial prefix.');
const counters=cut(cpp,'static uint64_t p1573_bo[','static uint64_t p1573_elapsed(');
const lifetime=cut(cpp,'static uint64_t p1574_lifetime[','static bool p11_dispose(');
const create=cut(cpp,'IOReturn\nHakiosMaliUserClient::createBO','/*\n * The pixels of an IOSurface');
assert(cpp.includes('newBuffer(memory, 0, size, &request->handle, request->flags,batch72,profile73?stats72:NULL)'));
assert(cpp.includes('bool batch72=profile73 && !(request->flags&kMaliBufferReadOnly)'));
assert(cpp.includes('uint32_t flags, bool privateBatch=false, uint64_t *stats=NULL)'));
const header=path.join(root,'drivers/gpu/mali/hakios.p1572_batch.h').replaceAll('\\','/');
fs.writeFileSync(process.argv[2],`
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "${header}"
#define GPU_VA_BITS 35
#define MALI_BUFFERS 8
#define PANFROST_BO_NOEXEC 1u
#define kMaliBufferReadOnly (1u<<31)
#define P11_ZOMBIE_LIMIT 32u
#define P11_ZOMBIE_BYTES 1048576u
#define kIOMemoryMapperNone 0
#define IOLog(...) ((void)0)
#define bzero(p,n) memset(p,0,n)
using IOByteCount=uint64_t;
using addr64_t=uint64_t;
using SInt32=int32_t;
static unsigned maps,locks,unlock_count,queries,unmaps,publishes,ro_maps,fail_page;
static bool locked;
static unsigned mali_lock,p11_pending,p11_deferred_bytes,p11_pressure,gMaliBuffers,p11_next_generation;
static uint64_t base=0x2000000,unmap_size,now;
static void lck_mtx_lock(unsigned *){assert(!locked);locked=true;locks++;}
static void lck_mtx_unlock(unsigned *){assert(locked);locked=false;unlock_count++;}
static bool pmap_valid_address(uint64_t p){return p>=0x100000 && p<0x200000;}
static uint64_t ptes[512];static unsigned flushes;
using vm_offset_t=uintptr_t;
static void FlushPoC_DcacheRegion(vm_offset_t p,size_t n){assert(locked && n && n<=16*8 && p>=(uintptr_t)ptes && p+n<=(uintptr_t)(ptes+512));flushes++;}
static bool map_page(uint64_t gpu,uint64_t phys){assert(locked && !(gpu&4095)&&pmap_valid_address(phys));return ++maps!=fail_page;}
static bool map_page_entry(uint64_t gpu,uint64_t phys,bool writable,bool managed_only,uint64_t **entry){
    assert(writable&&managed_only);if(!pmap_valid_address(phys)||!map_page(gpu,phys))return false;
    *entry=&ptes[(gpu>>12)&511];**entry=phys;return true;
}
static bool hakios_mali_map(uint64_t gpu,uint64_t phys){lck_mtx_lock(&mali_lock);bool ok=map_page(gpu,phys);lck_mtx_unlock(&mali_lock);return ok;}
static bool hakios_mali_map_read_only(uint64_t gpu,uint64_t phys){ro_maps++;return hakios_mali_map(gpu,phys);}
static uint64_t hakios_mali_address(uint64_t,bool){return base;}
static void hakios_mali_unmap(uint64_t addr,uint64_t size){assert(!locked&&addr==base);unmaps++;unmap_size=size;}
static void hakios_mali_mapped(){assert(!locked);publishes++;}
static uint64_t mach_absolute_time(){return ++now;}
static void absolutetime_to_nanoseconds(uint64_t t,uint64_t *out){*out=t*1000;}
static void OSIncrementAtomic(SInt32 *p){++*p;}
struct mali_made{uint64_t addr,size;uint32_t size32,flags;};
static mali_made gMaliMade[32];
using IOReturn=int;using vm_size_t=uint64_t;
#define MALI_BUFFER_MAX (1ull<<28)
#define PAGE_SIZE 16384u
#define kIODirectionInOut 1u
#define kIOMemoryKernelUserShared 2u
#define kIOMapWriteCombineCache 4u
#define kIOReturnSuccess 0
#define kIOReturnBadArgument 1
#define kIOReturnNoMemory 2
static int kernel_task;
static bool profile73mock=true,alloc_fail_mock=false;
static unsigned releases,trace_count;
static unsigned hakios_p1575_mali_profile(){return profile73mock;}
static uint64_t round_page_64(uint64_t n){return (n+PAGE_SIZE-1)&~(uint64_t)(PAGE_SIZE-1);}
static void hakios_keep(const char *,...){trace_count++;}
static void hakios_mali_tag(uint64_t,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned){}
struct drm_panfrost_create_bo{uint32_t size,flags,handle;uint64_t offset;};
struct IOMemoryDescriptor{
    uint64_t run=65536, invalid_at=UINT64_MAX;
    void release(){releases++;}
    addr64_t getPhysicalSegment(uint64_t offset,IOByteCount *length,int){
        queries++;
        *length=run-offset%run;
        return offset==invalid_at?0:0x100000+offset;
    }
};
struct IOBufferMemoryDescriptor: IOMemoryDescriptor{
 static IOBufferMemoryDescriptor *inTaskWithOptions(int,unsigned,vm_size_t,uint64_t){
    static IOBufferMemoryDescriptor mem;
    return alloc_fail_mock?nullptr:&mem;
 }
};
struct mali_buffer{IOMemoryDescriptor *memory;uint64_t address,size;unsigned generation;bool p1568_private_wc;};
class HakiosMaliUserClient{
public:
    bool fClosing=false;unsigned fNextBuffer=0;mali_buffer fBuffers[MALI_BUFFERS]={};
    mali_buffer *newBuffer(IOMemoryDescriptor *,uint64_t,uint64_t,uint32_t *,uint32_t,bool=false,uint64_t *=nullptr);
    IOReturn createBO(drm_panfrost_create_bo *);
};
`.replace('uint64_t *=nullptr','uint64_t * =nullptr')+batch+impl+counters+lifetime+create+`
static void reset(){maps=locks=unlock_count=queries=unmaps=publishes=ro_maps=fail_page=flushes=0;unmap_size=0;gMaliBuffers=0;locked=false;base=0x2000000;}
int main(){
    assert(p1572_segment_pages(0x100000,65536,65536)==16);
    assert(p1572_segment_pages(0x100000,65536,12288)==3);
    assert(p1572_segment_pages(0x100000,8191,65536)==1);
    assert(!p1572_segment_pages(0x100001,65536,65536));
    assert(!p1572_segment_pages(0x100000,4095,65536));
    assert(!p1572_batch_range((1ull<<35)-4096,0x100000,2,1ull<<35));
    assert(!p1572_batch_range(0x2000000,UINT64_MAX-4095,2,1ull<<35));
    reset();IOMemoryDescriptor mem;uint32_t h=0;uint64_t stats[5]={};
    HakiosMaliUserClient a;auto *b=a.newBuffer(&mem,0,131072,&h,0,true,stats);
    assert(b&&maps==32&&queries==2&&locks==2&&unlock_count==2&&publishes==1&&stats[3]==2&&stats[4]==32&&flushes==2);
    reset();HakiosMaliUserClient legacy;
    assert(legacy.newBuffer(&mem,0,131072,&h,0));assert(maps==32&&queries==32&&locks==32&&publishes==1);
    reset();HakiosMaliUserClient split;mem.run=16384;
    assert(split.newBuffer(&mem,0,65536,&h,0,true));assert(maps==16&&queries==4&&locks==4);
    reset();HakiosMaliUserClient imported;
    assert(imported.newBuffer(&mem,0,65536,&h,kMaliBufferReadOnly,true));assert(ro_maps==16&&locks==16);
    reset();HakiosMaliUserClient offset;
    assert(offset.newBuffer(&mem,4096,65536,&h,0,true));assert(queries==16&&locks==16);
    reset();HakiosMaliUserClient fault;fail_page=3;
    assert(!fault.newBuffer(&mem,0,65536,&h,0,true));assert(maps==3&&flushes==1&&unmaps==1&&unmap_size==65536&&!publishes&&!locked);
    assert(!fault.fBuffers[0].address&&!fault.fBuffers[0].memory);
    reset();HakiosMaliUserClient bad;mem.invalid_at=16384;
    assert(!bad.newBuffer(&mem,0,65536,&h,0,true));assert(maps==4&&unmaps==1&&!publishes&&!locked);
    reset();assert(!hakios_mali_map_private_batch(base,0x1ff000,2));assert(maps==1&&locks==1&&unlock_count==1);
    reset();assert(!hakios_mali_map_private_batch(base,0x100000,17));assert(!locks&&!maps);
    reset();assert(hakios_mali_map_private_batch(base+508*4096,0x100000,16));assert(maps==16&&flushes==2&&locks==1);
    assert(hakios_p1576_map_evidence(1)>0&&hakios_p1576_map_evidence(2)>0&&hakios_p1576_map_evidence(3)>0&&hakios_p1576_map_evidence(4)==0);
    reset();drm_panfrost_create_bo r={131072,0,0,0};HakiosMaliUserClient fresh;
    assert(fresh.createBO(&r)==0&&r.handle==1&&r.offset==base);
    assert(HakiosMaliP1573BO(0)==1&&HakiosMaliP1573BO(1)==1&&HakiosMaliP1573BO(2)==1);
    assert(HakiosMaliP1573BO(5)==1&&HakiosMaliP1573BO(9)==1&&HakiosMaliP1573BO(16)==1);
    assert(HakiosMaliP1573BO(17)==2&&HakiosMaliP1573BO(18)==32&&HakiosMaliP1573BO(19)==1);
    reset();profile73mock=false;HakiosMaliUserClient old;
    assert(old.createBO(&r)==0&&locks==32&&HakiosMaliP1573BO(0)==2&&HakiosMaliP1573BO(1)==1);
    reset();profile73mock=true;alloc_fail_mock=true;HakiosMaliUserClient noalloc;
    assert(noalloc.createBO(&r)==2&&HakiosMaliP1573BO(7)==1);
    reset();alloc_fail_mock=false;fail_page=3;HakiosMaliUserClient fail;
    assert(fail.createBO(&r)==2&&HakiosMaliP1573BO(8)==1&&HakiosMaliP1573BO(16)==1&&releases==1&&!publishes);
    assert(HakiosMaliP1573BO(20)==0&&HakiosMaliP1573Close(7)==0);
    assert(HakiosMaliP1574Lifetime(16)==2&&HakiosMaliP1574Lifetime(14)==262144&&HakiosMaliP1574Lifetime(18)==0);
    assert(p1574_us(mach_absolute_time())==1);
    puts("PASS actual private BO mapping, contiguous extent, 16-page bounds, legacy import, rollback, publication and cumulative create counters");
}
`);
