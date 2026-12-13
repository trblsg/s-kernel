import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8').replace(/\r\n/g,'\n');
const c=read('drivers/gpu/mali/hakios.mali.c'),cpp=read('drivers/gpu/mali/hakios.mali.cpp');
const cut=(s,a,b)=>{const i=s.indexOf(a),j=s.indexOf(b,i+1);assert(i>=0&&j>i,a);return s.slice(i,j)};
const batch=cut(c,'bool\nhakios_mali_map_private_batch','bool\nhakios_mali_map(');
const impl=cut(cpp,'struct mali_buffer *\nHakiosMaliUserClient::newBuffer','/* With the lock held. */\nIOReturn\nHakiosMaliUserClient::createBO');
assert(cpp.includes('newBuffer(memory, 0, size, &request->handle, request->flags,batch72,trace72?stats72:NULL)'));
assert(cpp.includes('bool batch72=hakios_p1568_requested()!=0 && !(request->flags&kMaliBufferReadOnly)'));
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
static bool map_page(uint64_t gpu,uint64_t phys){assert(locked && !(gpu&4095)&&pmap_valid_address(phys));return ++maps!=fail_page;}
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
struct IOMemoryDescriptor{
    uint64_t run=65536, invalid_at=UINT64_MAX;
    addr64_t getPhysicalSegment(uint64_t offset,IOByteCount *length,int){
        queries++;
        *length=run-offset%run;
        return offset==invalid_at?0:0x100000+offset;
    }
};
struct mali_buffer{IOMemoryDescriptor *memory;uint64_t address,size;unsigned generation;};
class HakiosMaliUserClient{
public:
    bool fClosing=false;unsigned fNextBuffer=0;mali_buffer fBuffers[MALI_BUFFERS]={};
    mali_buffer *newBuffer(IOMemoryDescriptor *,uint64_t,uint64_t,uint32_t *,uint32_t,bool=false,uint64_t *=nullptr);
};
`.replace('uint64_t *=nullptr','uint64_t * =nullptr')+batch+impl+`
static void reset(){maps=locks=unlock_count=queries=unmaps=publishes=ro_maps=fail_page=0;unmap_size=0;gMaliBuffers=0;locked=false;base=0x2000000;}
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
    assert(b&&maps==32&&queries==2&&locks==2&&unlock_count==2&&publishes==1&&stats[3]==2&&stats[4]==32);
    reset();HakiosMaliUserClient legacy;
    assert(legacy.newBuffer(&mem,0,131072,&h,0));assert(maps==32&&queries==32&&locks==32&&publishes==1);
    reset();HakiosMaliUserClient split;mem.run=16384;
    assert(split.newBuffer(&mem,0,65536,&h,0,true));assert(maps==16&&queries==4&&locks==4);
    reset();HakiosMaliUserClient imported;
    assert(imported.newBuffer(&mem,0,65536,&h,kMaliBufferReadOnly,true));assert(ro_maps==16&&locks==16);
    reset();HakiosMaliUserClient offset;
    assert(offset.newBuffer(&mem,4096,65536,&h,0,true));assert(queries==16&&locks==16);
    reset();HakiosMaliUserClient fault;fail_page=3;
    assert(!fault.newBuffer(&mem,0,65536,&h,0,true));assert(maps==3&&unmaps==1&&unmap_size==65536&&!publishes&&!locked);
    assert(!fault.fBuffers[0].address&&!fault.fBuffers[0].memory);
    reset();HakiosMaliUserClient bad;mem.invalid_at=16384;
    assert(!bad.newBuffer(&mem,0,65536,&h,0,true));assert(maps==4&&unmaps==1&&!publishes&&!locked);
    reset();assert(!hakios_mali_map_private_batch(base,0x1ff000,2));assert(maps==1&&locks==1&&unlock_count==1);
    reset();assert(!hakios_mali_map_private_batch(base,0x100000,17));assert(!locks&&!maps);
    puts("PASS actual private BO mapping, contiguous extent, 16-page bounds, legacy import, rollback and publication");
}
`);
