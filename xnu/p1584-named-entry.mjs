// P1584 observation on the exact post-P1583 IOMD source.
import fs from 'node:fs';
import crypto from 'node:crypto';
const p=process.argv[2];if(!p)throw Error('usage: p1584-named-entry.mjs IOMemoryDescriptor.cpp');
let s=fs.readFileSync(p,'utf8').replace(/\r\n/g,'\n');
const pin='72e8573c3e816e7d74a3b54332ec8e444de00b8e07202b0a8b1c07136d23a717';
const helper=`/* P1584: first 32 matching virtual reference creations, options=0.
 * Same calls, protection, named entry and ownership; no policy change. */
static unsigned p1584_ref_reserved;
static uint64_t p1584_ref_stats[9];
extern "C" uint64_t hakios_p1584_ref_read(unsigned i);
extern "C" uint64_t hakios_p1584_ref_read(unsigned i){
    return i<9?__atomic_load_n(&p1584_ref_stats[i],__ATOMIC_RELAXED):0;
}
struct P1584ReferenceScope {
    uint64_t began,ticks[4]{},calls=0,bytes=0;
    bool success=false;
    explicit P1584ReferenceScope(bool match):began(match &&
        __atomic_fetch_add(&p1584_ref_reserved,1u,__ATOMIC_RELAXED)<32u?mach_absolute_time():0){}
    uint64_t start() const {return began?mach_absolute_time():0;}
    void end(unsigned i,uint64_t t){if(t)ticks[i]+=mach_absolute_time()-t;}
    void entry(uint64_t n){if(began){calls++;bytes+=n;}}
    ~P1584ReferenceScope(){
        if(!began)return;
        __atomic_fetch_add(&p1584_ref_stats[0],1,__ATOMIC_RELAXED);
        __atomic_fetch_add(&p1584_ref_stats[1],!success,__ATOMIC_RELAXED);
        __atomic_fetch_add(&p1584_ref_stats[2],calls,__ATOMIC_RELAXED);
        __atomic_fetch_add(&p1584_ref_stats[3],bytes,__ATOMIC_RELAXED);
        for(unsigned i=0;i<4;i++)__atomic_fetch_add(&p1584_ref_stats[4+i],ticks[i],__ATOMIC_RELAXED);
        __atomic_fetch_add(&p1584_ref_stats[8],mach_absolute_time()-began,__ATOMIC_RELAXED);
    }
};
`;
const edits=[
['struct P1583DescriptorScope {',helper+'\nstruct P1583DescriptorScope {'],
['\tref = memoryReferenceAlloc(kCapacity, NULL);','\tP1584ReferenceScope scope84(options==0 && p1583_iomd_match(_task,_length,_flags));\n\tuint64_t alloc84=scope84.start();\n\tref = memoryReferenceAlloc(kCapacity, NULL);\n\tscope84.end(0,alloc84);'],
['\t\t\t\terr = mach_make_memory_entry_internal(map,\n\t\t\t\t    &actualSize, entryAddr, prot, vmne_kflags, &entry, cloneEntry);','\t\t\t\tuint64_t named84=scope84.start();\n\t\t\t\terr = mach_make_memory_entry_internal(map,\n\t\t\t\t    &actualSize, entryAddr, prot, vmne_kflags, &entry, cloneEntry);\n\t\t\t\tscope84.end(1,named84);\n\t\t\t\tscope84.entry(err==KERN_SUCCESS?actualSize:0);'],
['\t\t\t\tmemory_entry_check_for_adjustment(map, entry, &overmap_start, &overmap_end);','\t\t\t\tuint64_t adjust84=scope84.start();\n\t\t\t\tmemory_entry_check_for_adjustment(map, entry, &overmap_start, &overmap_end);\n\t\t\t\tscope84.end(2,adjust84);'],
['\t\t\t\tif (count >= ref->capacity) {\n\t\t\t\t\tref = memoryReferenceAlloc(ref->capacity + kCapacityInc, ref);\n\t\t\t\t\tentries = &ref->entries[count];\n\t\t\t\t}', '\t\t\t\tif (count >= ref->capacity) {\n\t\t\t\t\tuint64_t grow84=scope84.start();\n\t\t\t\t\tref = memoryReferenceAlloc(ref->capacity + kCapacityInc, ref);\n\t\t\t\t\tentries = &ref->entries[count];\n\t\t\t\t\tscope84.end(3,grow84);\n\t\t\t\t}'],
['\t*reference = ref;\n\n\treturn err;', '\t*reference = ref;\n\tscope84.success=err==KERN_SUCCESS;\n\n\treturn err;']
];
const hash=t=>crypto.createHash('sha256').update(t).digest('hex');
if(s.includes('struct P1584ReferenceScope')){
 let restored=s;for(const [old,next] of [...edits].reverse()){if(restored.split(next).length!==2)throw Error('P1584 incomplete overlay');restored=restored.replace(next,old);}
 if(hash(restored)!==pin)throw Error('P1584 modified base '+hash(restored));
 console.log('P1584 named entry overlay already exact');process.exit(0);
}
if(hash(s)!==pin)throw Error('P1584 unexpected IOMD source '+hash(s));
for(const [old,next] of edits){if(s.split(old).length!==2)throw Error('P1584 ambiguous anchor '+old.slice(0,70));s=s.replace(old,next);}
fs.writeFileSync(p,s);
console.log('P1584 named entry bounded timing installed');
