// Execute the actual bounded VM query against a synthetic map.
import {readFileSync,writeFileSync} from 'node:fs';
const x=readFileSync(new URL('../../xnu/p1545-surface-provenance.mjs',import.meta.url),'utf8').replace(/\r\n/g,'\n');
const cut=(a,b)=>{const i=x.indexOf(a),j=x.indexOf(b,i+1);if(i<0||j<0)throw Error('anchor '+a);return x.slice(i,j)};
writeFileSync(process.argv[2],`#include <cassert>
#include <cstdint>
#include <cstdio>
using mach_vm_address_t=unsigned long long;
using mach_vm_size_t=unsigned long long;
using vm_region_recurse_info_t=int*;
using kern_return_t=int;
using mach_msg_type_number_t=unsigned;
struct vm_region_submap_short_info_data_64_t{
    int protection,max_protection,inheritance;uint64_t offset;
    unsigned user_tag,ref_count;unsigned short shadow_depth;
    unsigned char external_pager,share_mode;int is_submap,behavior;
    unsigned object_id;unsigned short user_wired_count;
};
#define VM_REGION_SUBMAP_SHORT_INFO_COUNT_64 (sizeof(vm_region_submap_short_info_data_64_t)/sizeof(unsigned))
#define KERN_SUCCESS 0
static const uint64_t base=0x123450000ull;
static unsigned calls,mode;
static int current_task(){return 5;}
static int get_task_map(int task){assert(task==5);return 7;}
static kern_return_t mach_vm_region_recurse(int map,mach_vm_address_t *a,mach_vm_size_t *s,uint32_t *d,vm_region_recurse_info_t raw,mach_msg_type_number_t *count){
    assert(map==7 && *a>=base && *s==0 && *d==8 && *count==VM_REGION_SUBMAP_SHORT_INFO_COUNT_64);
    ++calls;auto *info=reinterpret_cast<vm_region_submap_short_info_data_64_t*>(raw);
    info->protection=3;info->max_protection=7;info->user_tag=42;info->object_id=mode==7?calls:mode==8?0:42;
    *d=1;*s=mode==0?0x100000:0x4000;
    if(mode==2 && calls==2)*a+=0x4000;
    if(mode==3)return 5;
    if(mode==4)*count=1;
    if(mode==5)info->is_submap=1;
    if(mode==6)*s=0;
    return 0;
}
${cut('struct p1557_vm_leaf {','struct p1545_surface_row {')}
${cut('static p1556_vm_span p1556_vm_query','static void p1556_vm_observe')}
int main(){
    auto r=p1556_vm_query(base,0x8000);
    assert(!r.reason && r.segments==1 && r.covered==0x8000 && r.suffix==0xf8000 && r.prot==3);
    mode=1;calls=0;r=p1556_vm_query(base,0x8000);assert(!r.reason && r.segments==2 && r.covered==0x8000);assert(r.leaf[0].begin==0 && r.leaf[0].covered==0x4000 && r.leaf[1].begin==0x4000 && r.leaf[1].covered==0x4000 && r.leaf[1].tag==42);
    assert(r.object_relation==1);
    mode=7;calls=0;r=p1556_vm_query(base,0x8000);assert(r.object_relation==2 && r.segments==2);
    mode=8;calls=0;r=p1556_vm_query(base,0x8000);assert(r.object_relation==0 && r.segments==2);
    mode=2;calls=0;r=p1556_vm_query(base,0x8000);assert(r.reason==8 && r.segments==1 && r.covered==0x4000);
    mode=3;calls=0;r=p1556_vm_query(base,0x8000);assert(r.reason==1 && r.kr==5);
    mode=4;r=p1556_vm_query(base,0x8000);assert(r.reason==2 && r.count==1);
    mode=5;r=p1556_vm_query(base,0x8000);assert(r.reason==4);
    mode=6;r=p1556_vm_query(base,0x8000);assert(r.reason==16);
    mode=1;calls=0;r=p1556_vm_query(base,0x40000);assert(r.reason==32 && calls==8 && r.segments==8);
    calls=0;r=p1556_vm_query(~0ull-1,8);assert(r.reason==64 && calls==0);
    std::puts("PASS P1556 VM single and adjacent leaves, gaps, failure and bounded traversal");
}
`);
