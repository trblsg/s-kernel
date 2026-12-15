// P1584 bounded exact VM path instrumentation. Never modify permission or cache mode.
import fs from 'node:fs';
import crypto from 'node:crypto';
const p=process.argv[2];if(!p)throw Error('usage: p1584-vm-entry.mjs vm_user.c');
let s=fs.readFileSync(p,'utf8').replace(/\r\n/g,'\n');
const pin='a96a9e5006025253d7f245aa39e0dce7e7d256b65bfa49e3b239a0a3653609bb';
const helper=`#include <mach/mach_time.h>
/* Successful normal-return virtual 32MiB kernel-pmap named entries only.
 * Reservation cap counts attempts; failures may be absent from completion totals. */
static unsigned p1584_vm_reserved;
static uint64_t p1584_vm_stats[8];
uint64_t hakios_p1584_vm_read(unsigned i);
uint64_t hakios_p1584_vm_read(unsigned i){
    return i<8?__atomic_load_n(&p1584_vm_stats[i],__ATOMIC_RELAXED):0;
}
static void p1584_vm_account(uint64_t extract,uint64_t object,uint64_t change,uint64_t allocate,uint64_t total,unsigned changed){
    const uint64_t v[8]={1,extract,object,change,allocate,total,changed,0};
    for(unsigned i=0;i<7;i++)__atomic_fetch_add(&p1584_vm_stats[i],v[i],__ATOMIC_RELAXED);
}
`;
const edits=[
['#include <mach/sdt.h>','#include <mach/sdt.h>\n'+helper],
['\t\tassert(map_size != 0);\n\t\tkr = vm_map_copy_extract(target_map,','\t\tassert(map_size != 0);\n\t\tbool trace84=target_map->pmap==kernel_pmap && *size==32u*1024u*1024u &&\n\t\t    (permission & MAP_MEM_USE_DATA_ADDR) && !(permission & MAP_MEM_VM_SHARE) && !parent_entry &&\n\t\t    __atomic_fetch_add(&p1584_vm_reserved,1u,__ATOMIC_RELAXED)<32u;\n\t\tuint64_t start84=trace84?mach_absolute_time():0,extract84=0,object84=0,change84=0,alloc84=0,t84=0;\n\t\tunsigned changed84=0;\n\t\tkr = vm_map_copy_extract(target_map,'],
['\t\t    VM_INHERIT_SHARE,\n\t\t    vmk_flags);\n\t\tif (kr != KERN_SUCCESS) {','\t\t    VM_INHERIT_SHARE,\n\t\t    vmk_flags);\n\t\tif(trace84)extract84=mach_absolute_time()-start84;\n\t\tif (kr != KERN_SUCCESS) {\n\t\t\tif(trace84)__atomic_fetch_add(&p1584_vm_stats[7],1,__ATOMIC_RELAXED);'],
['\t\t\tobject = VME_OBJECT(copy_entry);\n\t\t\tvm_object_lock(object);\n\t\t\twimg_mode = object->wimg_bits;','\t\t\tobject = VME_OBJECT(copy_entry);\n\t\t\tif(trace84)t84=mach_absolute_time();\n\t\t\tvm_object_lock(object);\n\t\t\twimg_mode = object->wimg_bits;'],
['\t\t\tif (object->wimg_bits != wimg_mode) {\n\t\t\t\tvm_object_change_wimg_mode(object, wimg_mode);\n\t\t\t}\n\t\t\tvm_object_unlock(object);\n\t\t}\n\n\t\tuser_entry = mach_memory_entry_allocate(object_handle);','\t\t\tif (object->wimg_bits != wimg_mode) {\n\t\t\t\tuint64_t changeStart84=trace84?mach_absolute_time():0;\n\t\t\t\tvm_object_change_wimg_mode(object, wimg_mode);\n\t\t\t\tif(trace84){changed84=1;change84=mach_absolute_time()-changeStart84;}\n\t\t\t}\n\t\t\tvm_object_unlock(object);\n\t\t\tif(trace84)object84=mach_absolute_time()-t84;\n\t\t}\n\n\t\tif(trace84)t84=mach_absolute_time();\n\t\tuser_entry = mach_memory_entry_allocate(object_handle);\n\t\tif(trace84)alloc84=mach_absolute_time()-t84;'],
['\t\t\tif (VM_OBJECT_OWNER(vm_named_entry_to_vm_object(user_entry)) != TASK_NULL) {\n\t\t\t\tuser_entry->is_fully_owned = TRUE;\n\t\t\t}\n\t\t}\n\n\t\t*size = CAST_DOWN(vm_size_t, (user_entry->size -\n\t\t    user_entry->data_offset));','\t\t\tif (VM_OBJECT_OWNER(vm_named_entry_to_vm_object(user_entry)) != TASK_NULL) {\n\t\t\t\tuser_entry->is_fully_owned = TRUE;\n\t\t\t}\n\t\t}\n\n\t\t*size = CAST_DOWN(vm_size_t, (user_entry->size -\n\t\t    user_entry->data_offset));\n\t\tif(trace84)p1584_vm_account(extract84,object84,change84,alloc84,mach_absolute_time()-start84,changed84);']
];
const hash=t=>crypto.createHash('sha256').update(t).digest('hex');
if(s.includes('static unsigned p1584_vm_reserved')){
 let restored=s;for(const [old,next] of [...edits].reverse()){if(restored.split(next).length!==2)throw Error('P1584 VM incomplete overlay');restored=restored.replace(next,old);}
 if(hash(restored)!==pin)throw Error('P1584 VM modified base '+hash(restored));
 console.log('P1584 VM overlay already exact');process.exit(0);
}
if(hash(s)!==pin)throw Error('P1584 unexpected VM source '+hash(s));
for(const [old,next] of edits){if(s.split(old).length!==2)throw Error('P1584 VM ambiguous anchor '+old.slice(0,70));s=s.replace(old,next);}
fs.writeFileSync(p,s);console.log('P1584 VM entry timing installed');
