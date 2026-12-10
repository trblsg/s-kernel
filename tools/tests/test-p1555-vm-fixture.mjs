// Compile the actual overlay observation with the pinned wide VM ABI.
// Synthetic region responses, not a native XNU compile or device test.
import {readFileSync,writeFileSync} from 'node:fs';
const x=readFileSync(new URL('../../xnu/p1545-surface-provenance.mjs',import.meta.url),'utf8').replace(/\r\n/g,'\n');
const cut=(a,b)=>{const i=x.indexOf(a),j=x.indexOf(b,i+1);if(i<0||j<0)throw Error('anchor '+a);return x.slice(i,j)};
writeFileSync(process.argv[2],`#include <cassert>
#include <cstdint>
#include <cstddef>
#include <cstdio>
// XNU ARM64 wide uint64_t ABI is distinct from legacy uintptr_t.
using mach_vm_address_t=unsigned long long;
using mach_vm_size_t=unsigned long long;
using vm_region_recurse_info_t=int*;
using kern_return_t=int;
using mach_msg_type_number_t=unsigned;
struct vm_region_submap_short_info_data_64_t {
    int protection,max_protection,inheritance; uint64_t offset;
    unsigned user_tag,ref_count; unsigned short shadow_depth;
    unsigned char external_pager,share_mode; int is_submap,behavior;
    unsigned object_id; unsigned short user_wired_count;
};
#define VM_REGION_SUBMAP_SHORT_INFO_COUNT_64 (sizeof(vm_region_submap_short_info_data_64_t)/sizeof(unsigned))
#define KERN_SUCCESS 0
${cut('struct p1554_caller_msg {','static p1545_surface_row *p1545_surface_find')}
static unsigned p1555_surface_enabled=1;
static int token,lock_depth,calls,mode;
static int *gSurfaceLock=&token;
static void IOLockLock(int*){assert(lock_depth==0);++lock_depth;}
static void IOLockUnlock(int*){assert(lock_depth==1);--lock_depth;}
struct MiniIOSurface {void *client; int clientTask; struct {uint64_t allocSize;} info; uint64_t clientAddress;};
static int current_task(){return 5;}
static int get_task_map(int task){assert(task==5);return 7;}
static p1545_surface_row *p1545_surface_find(MiniIOSurface*){assert(lock_depth==1);return p1545_surface_count?&p1545_surface_rows[0]:nullptr;}
static kern_return_t mach_vm_region_recurse(int map,mach_vm_address_t *address,mach_vm_size_t *size,uint32_t *depth,vm_region_recurse_info_t raw,mach_msg_type_number_t *count){
    assert(!lock_depth && map==7 && *address==0x123450000ull && *size==0 && *depth==8 && *count==VM_REGION_SUBMAP_SHORT_INFO_COUNT_64);
    ++calls;auto *info=reinterpret_cast<vm_region_submap_short_info_data_64_t*>(raw);
    *address-=0x4000;*size=0x204000;*depth=1;
    info->offset=0x8000;info->protection=3;info->max_protection=7;info->user_tag=42;info->ref_count=2;info->share_mode=2;info->user_wired_count=1;
    if(mode==1)return 5;
    if(mode==2)*count=1;
    if(mode==3)info->is_submap=1;
    if(mode==4)*size=0x1000;
    if(mode==5)*address+=0x8000;
    return KERN_SUCCESS;
}
${cut('static void p1555_vm_observe','extern "C" void hakios_p1555_vm_page')}
int main(){
    MiniIOSurface s{&token,5,{0x100000},0x123450000ull};
    p1545_surface_count=1;p1545_surface_dropped=0;
    auto &r=p1545_surface_rows[0];
    p1555_vm_observe(&s,48);
    assert(calls==1 && !lock_depth && r.vm_status==2 && r.wrap_input==48);
    assert(r.vm_size==0x204000 && r.vm_before==0x4000 && r.vm_after==0x100000 && r.vm_offset==0x8000 && r.vm_tag==42 && r.vm_depth==1);
    for(mode=1;mode<=5;mode++){r={};p1555_vm_observe(&s,32);assert(r.vm_status==1 && r.vm_size==0 && r.wrap_input==32);}
    const int n=calls;
    s.clientTask=6;p1555_vm_observe(&s,32);s.clientTask=5;
    p1545_surface_count=0;p1555_vm_observe(&s,32);p1545_surface_count=1;
    p1555_surface_enabled=0;p1555_vm_observe(&s,32);
    assert(calls==n && !lock_depth);
    std::puts("PASS P1555 wide VM observation above 4GiB, bounds and guard replay");
}
`);
