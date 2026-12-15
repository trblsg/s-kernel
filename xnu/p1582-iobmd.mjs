// P1582 exact pinned XNU overlay: observation only, never change allocation flags.
import fs from 'node:fs';
import crypto from 'node:crypto';
const p=process.argv[2];
if(!p)throw Error('usage: p1582-iobmd.mjs IOBufferMemoryDescriptor.cpp');
let s=fs.readFileSync(p,'utf8').replace(/\r\n/g,'\n');
const pin='ae490db1fd85fd555c42987dcd430585282239eb105e85f480cde1387fb9ee84';
const helper=`#include <mach/mach_time.h>

/* Bounded timings for exact 32MiB shared WC, wired, page-aligned allocation.
 * Generic XNU observation; not proof of a Mali caller. No mapping or flags changed. */
static unsigned p1582_iobmd_reserved;
static uint64_t p1582_iobmd_stats[8];
/* P1587 first four exact allocations, immutable once published. Fields:
 * valid, success, alloc, prefetch, descriptor, dma, total ticks. */
static uint64_t p1587_iobmd_rows[4][7];
extern "C" uint64_t hakios_p1582_iobmd_read(unsigned i);
extern "C" uint64_t hakios_p1582_iobmd_read(unsigned i)
{
    if(i<8)return __atomic_load_n(&p1582_iobmd_stats[i],__ATOMIC_RELAXED);
    if(i>=36)return 0;
    unsigned row=(i-8)/7,field=(i-8)%7;
    if(!__atomic_load_n(&p1587_iobmd_rows[row][0],__ATOMIC_ACQUIRE))return 0;
    return __atomic_load_n(&p1587_iobmd_rows[row][field],__ATOMIC_RELAXED);
}
struct P1582BufferScope {
    unsigned ticket;
    uint64_t start_tick, ticks[4]{};
    bool success=false;
    explicit P1582BufferScope(bool match):ticket(match?
        __atomic_fetch_add(&p1582_iobmd_reserved,1u,__ATOMIC_RELAXED):~0u),
        start_tick(ticket<32u?mach_absolute_time():0){}
    uint64_t start() const {return start_tick?mach_absolute_time():0;}
    void end(unsigned i,uint64_t began){if(began)ticks[i]+=mach_absolute_time()-began;}
    ~P1582BufferScope(){
        if(!start_tick)return;
        uint64_t total=mach_absolute_time()-start_tick;
        __atomic_fetch_add(&p1582_iobmd_stats[0],1,__ATOMIC_RELAXED);
        __atomic_fetch_add(&p1582_iobmd_stats[success?1:2],1,__ATOMIC_RELAXED);
        for(unsigned i=0;i<4;i++)__atomic_fetch_add(&p1582_iobmd_stats[3+i],ticks[i],__ATOMIC_RELAXED);
        __atomic_fetch_add(&p1582_iobmd_stats[7],total,__ATOMIC_RELAXED);
        if(ticket<4){
            __atomic_store_n(&p1587_iobmd_rows[ticket][1],(uint64_t)success,__ATOMIC_RELAXED);
            for(unsigned i=0;i<4;i++)__atomic_store_n(&p1587_iobmd_rows[ticket][i+2],ticks[i],__ATOMIC_RELAXED);
            __atomic_store_n(&p1587_iobmd_rows[ticket][6],total,__ATOMIC_RELAXED);
            __atomic_store_n(&p1587_iobmd_rows[ticket][0],1,__ATOMIC_RELEASE);
        }
    }
};
`;
const edits=[
['#include "IOKitKernelInternal.h"','#include "IOKitKernelInternal.h"\n'+helper],
['\tbool                  mappedOrShared = false;','\tbool                  mappedOrShared = false;\n\tP1582BufferScope scope82(inTask==kernel_task && capacity==32u*1024u*1024u && alignment==page_size && !physicalMask && options==(kIODirectionInOut | kIOMemoryKernelUserShared | kIOMapWriteCombineCache));'],
['\t\t\t_buffer = IOMallocAligned_internal(kheap, capacity, alignment,\n\t\t\t    Z_ZERO_VM_TAG_BT_BIT);','\t\t\tuint64_t began82=scope82.start();\n\t\t\t_buffer = IOMallocAligned_internal(kheap, capacity, alignment,\n\t\t\t    Z_ZERO_VM_TAG_BT_BIT);\n\t\t\tscope82.end(0,began82);'],
['\t\t\twhile (startAddr < endAddr) {\n\t\t\t\tUInt8 dummyVar = *startAddr;\n\t\t\t\t(void) dummyVar;\n\t\t\t\tstartAddr += page_size;\n\t\t\t}', '\t\t\tuint64_t began82=scope82.start();\n\t\t\twhile (startAddr < endAddr) {\n\t\t\t\tUInt8 dummyVar = *startAddr;\n\t\t\t\t(void) dummyVar;\n\t\t\t\tstartAddr += page_size;\n\t\t\t}\n\t\t\tscope82.end(1,began82);'],
['\tif (!super::initWithOptions(_ranges.v64, 1, 0,\n\t    inTask, iomdOptions, /* System mapper */ NULL)) {','\tuint64_t descriptor82=scope82.start();\n\tbool initialized82=super::initWithOptions(_ranges.v64, 1, 0,\n\t    inTask, iomdOptions, /* System mapper */ NULL);\n\tscope82.end(2,descriptor82);\n\tif (!initialized82) {'],
['\tif (kIOReturnSuccess != dmaCommandOperation(kIOMDAddDMAMapSpec,\n\t    &mapSpec, sizeof(mapSpec))) {','\tuint64_t dma82=scope82.start();\n\tIOReturn dmaResult82=dmaCommandOperation(kIOMDAddDMAMapSpec,\n\t    &mapSpec, sizeof(mapSpec));\n\tscope82.end(3,dma82);\n\tif (kIOReturnSuccess != dmaResult82) {'],
['\tsetLength(_capacity);\n\n\treturn true;\n}\n\nbool\nIOBufferMemoryDescriptor::initControlWithPhysicalMask','\tsetLength(_capacity);\n\tscope82.success=true;\n\n\treturn true;\n}\n\nbool\nIOBufferMemoryDescriptor::initControlWithPhysicalMask']
];
const hash=t=>crypto.createHash('sha256').update(t).digest('hex');
if(s.includes('struct P1582BufferScope')){
 let restored=s;for(const [old,next] of edits){if(restored.split(next).length!==2)throw Error('P1582 incomplete overlay');restored=restored.replace(next,old);}
 if(hash(restored)!==pin)throw Error('P1582 modified overlay base '+hash(restored));
 console.log('P1582 IOBMD overlay already exact');process.exit(0);
}
if(hash(s)!==pin)throw Error('P1582 unexpected IOBMD source '+hash(s));
for(const [old,next] of edits){if(s.split(old).length!==2)throw Error('P1582 ambiguous IOBMD anchor '+old.slice(0,60));s=s.replace(old,next);}
fs.writeFileSync(p,s);
console.log('P1582 IOBMD bounded timing overlay installed');
