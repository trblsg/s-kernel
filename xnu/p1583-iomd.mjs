// P1583 exact XNU IOMemoryDescriptor observation; no policy changes.
import fs from 'node:fs';
import crypto from 'node:crypto';
const p=process.argv[2];
if(!p)throw Error('usage: p1583-iomd.mjs IOMemoryDescriptor.cpp');
let s=fs.readFileSync(p,'utf8').replace(/\r\n/g,'\n');
const pin='9963ef1a82cfe5e1bfca797c17c686c54eeea6e631ed349babfc80ac8c824379';
const helper=`#include <mach/mach_time.h>
/* Independent bounded populations: descriptor init and prepare/wire.
 * Exact 32MiB kernel persistent auto-prepared nonpageable descriptors;
 * generic match, not a Mali caller or proof of the same population. */
static unsigned p1583_iomd_reserved[2];
static uint64_t p1583_iomd_stats[10];
extern "C" uint64_t hakios_p1583_iomd_read(unsigned i);
extern "C" uint64_t hakios_p1583_iomd_read(unsigned i){
    return i<10?__atomic_load_n(&p1583_iomd_stats[i],__ATOMIC_RELAXED):0;
}
static inline bool p1583_iomd_match(task_t task,IOByteCount len,IOOptionBits flags){
    return task==kernel_task && len==32u*1024u*1024u &&
        (flags&(kIOMemoryPersistent|kIOMemoryAutoPrepare))==(kIOMemoryPersistent|kIOMemoryAutoPrepare) &&
        !(flags&kIOMemoryBufferPageable);
}
struct P1583DescriptorScope {
    unsigned group;
    uint64_t began,ticks[3]{};
    bool success=false;
    P1583DescriptorScope(unsigned g,bool match):group(g),began(match &&
        __atomic_fetch_add(&p1583_iomd_reserved[g],1u,__ATOMIC_RELAXED)<32u?mach_absolute_time():0){}
    uint64_t start() const {return began?mach_absolute_time():0;}
    void end(unsigned i,uint64_t t){if(t)ticks[i]+=mach_absolute_time()-t;}
    ~P1583DescriptorScope(){
        if(!began)return;
        unsigned base=group?6:0;
        __atomic_fetch_add(&p1583_iomd_stats[base],1,__ATOMIC_RELAXED);
        __atomic_fetch_add(&p1583_iomd_stats[base+1],!success,__ATOMIC_RELAXED);
        __atomic_fetch_add(&p1583_iomd_stats[base+2],ticks[0],__ATOMIC_RELAXED);
        if(!group){
            __atomic_fetch_add(&p1583_iomd_stats[3],ticks[1],__ATOMIC_RELAXED);
            __atomic_fetch_add(&p1583_iomd_stats[4],ticks[2],__ATOMIC_RELAXED);
        }
        __atomic_fetch_add(&p1583_iomd_stats[group?9:5],mach_absolute_time()-began,__ATOMIC_RELAXED);
    }
};
`;
const edits=[
['#include "IOKitKernelInternal.h"','#include "IOKitKernelInternal.h"\n'+helper],
['\t\t\tdataSize = computeDataSize(_pages, /* upls */ count * 2);\n\t\t\tif (!initMemoryEntries(dataSize, mapper)) {','\t\t\tP1583DescriptorScope scope83(0,p1583_iomd_match(_task,_length,_flags));\n\t\t\tuint64_t entries83=scope83.start();\n\t\t\tdataSize = computeDataSize(_pages, /* upls */ count * 2);\n\t\t\tbool entriesOk83=initMemoryEntries(dataSize, mapper);\n\t\t\tscope83.end(0,entries83);\n\t\t\tif (!entriesOk83) {'],
['\t\t\t\tIOReturn\n\t\t\t\t    err = memoryReferenceCreate(0, &_memRef);','\t\t\t\tuint64_t ref83=scope83.start();\n\t\t\t\tIOReturn\n\t\t\t\t    err = memoryReferenceCreate(0, &_memRef);\n\t\t\t\tscope83.end(1,ref83);'],
['\t\t\tif ((_flags & kIOMemoryAutoPrepare)\n\t\t\t    && prepare() != kIOReturnSuccess) {\n\t\t\t\treturn false;\n\t\t\t}', '\t\t\tif (_flags & kIOMemoryAutoPrepare) {\n\t\t\t\tuint64_t prep83=scope83.start();\n\t\t\t\tIOReturn prepResult83=prepare();\n\t\t\t\tscope83.end(2,prep83);\n\t\t\t\tif (prepResult83 != kIOReturnSuccess) return false;\n\t\t\t}\n\t\t\tscope83.success=true;'],
['IOGeneralMemoryDescriptor::prepare(IODirection forDirection)\n{\n\tIOReturn     error    = kIOReturnSuccess;', 'IOGeneralMemoryDescriptor::prepare(IODirection forDirection)\n{\n\tP1583DescriptorScope scope83(1,p1583_iomd_match(_task,_length,_flags));\n\tIOReturn     error    = kIOReturnSuccess;'],
['\t\terror = wireVirtual(forDirection);','\t\tuint64_t wire83=scope83.start();\n\t\terror = wireVirtual(forDirection);\n\t\tscope83.end(0,wire83);'],
['\ttraceInterval.setEndArg1(error);\n\n\treturn error;\n}\n\n/*\n * complete','\ttraceInterval.setEndArg1(error);\n\tscope83.success=error==kIOReturnSuccess;\n\n\treturn error;\n}\n\n/*\n * complete']
];
const hash=t=>crypto.createHash('sha256').update(t).digest('hex');
if(s.includes('struct P1583DescriptorScope')){
 let restored=s;for(const [old,next] of edits){if(restored.split(next).length!==2)throw Error('P1583 incomplete overlay');restored=restored.replace(next,old);}
 if(hash(restored)!==pin)throw Error('P1583 modified base '+hash(restored));
 console.log('P1583 IOMD overlay already exact');process.exit(0);
}
if(hash(s)!==pin)throw Error('P1583 unexpected IOMD source '+hash(s));
for(const [old,next] of edits){if(s.split(old).length!==2)throw Error('P1583 ambiguous anchor '+old.slice(0,70));s=s.replace(old,next);}
fs.writeFileSync(p,s);
console.log('P1583 IOMD bounded descriptor/wire timing overlay installed');
