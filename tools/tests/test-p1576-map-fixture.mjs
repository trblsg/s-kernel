import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8').replace(/\r\n/g,'\n');
const c=read('drivers/gpu/mali/hakios.mali.c');
const cut=(a,b)=>{const i=c.indexOf(a),j=c.indexOf(b,i+1);assert(i>=0&&j>i,a);return c.slice(i,j)};
const table=cut('static uint64_t *\npt_below(', '/* The entries of');
const batch=cut('static uint64_t p1576_map[','bool\nhakios_mali_map(');
const h=read('userland/src/metalvk/HakiosMetalVK.mm'),n=read('userland/src/metalvk/NativeBridgeMetalFrontend.mm'),icd=read('tools/metal/bridge/icd.rs');
assert(h.indexOf('static unsigned p1576RegistrationCredit;')<h.indexOf('p1576_remaining_us('));
assert(h.includes('p1576_registration_us(paired76,p1542_proc,before76)')&&h.includes('p1576_remaining_us(delay65,p1576RegistrationCredit,phase65)'));
for(const s of ['p1576-vt-queue:','event=buffer_create','event=buffer_release','event=commit_request','p1576-native-query:','thread_cpu_ns='])assert(n.includes(s),s);
for(const s of ['PFN_vkGetPhysicalDeviceFeatures2','PFN_vkGetPhysicalDeviceProperties2','PFN_vkGetPhysicalDeviceFormatProperties2','PFN_vkEnumerateDeviceExtensionProperties'])assert(icd.includes(s),s);
const header=path.join(root,'drivers/gpu/mali/hakios.p1572_batch.h').replaceAll('\\','/');
fs.writeFileSync(process.argv[2],`
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cassert>
#include <cstring>
#include "${header}"
#define GPU_VA_BITS 35
#define PTE_TABLE 3ull
#define PTE_ADDRESS (~4095ull)
#define PTE_AF 4ull
#define PTE_SH_INNER 8ull
#define PTE_AP_RW 16ull
#define PTE_AP_RO 32ull
#define PTE_PAGE 1ull
using vm_offset_t=uintptr_t;
alignas(4096) static uint64_t pool[16][512];
static unsigned used,limit=16,pt_refused,flushes,mali_lock,valid_calls;
static uint64_t *pt_top,*pt_root,pt_top_phys,pt_root_phys,pt_transtab;
static bool four=true;
static bool pt_four_levels(){return four;}
static uint64_t *pt_page(uint64_t *phys){if(used>=limit)return nullptr;auto *p=pool[used++];memset(p,0,4096);*phys=(uintptr_t)p;return p;}
static uint64_t *table_of(uint64_t e){return (uint64_t *)(uintptr_t)(e&PTE_ADDRESS);}
static bool pmap_valid_address(uint64_t p){valid_calls++;return p>=0x100000&&p<0x200000;}
static bool hakios_scanout_carved(uint64_t p){return p==0x300000;}
static bool hakios_mfc_carved(uint64_t p){return p==0x400000;}
static void FlushPoC_DcacheRegion(vm_offset_t p,size_t n){assert(p && n && n<=4096);flushes++;}
static void lck_mtx_lock(unsigned *p){assert(!*p);*p=1;}
static void lck_mtx_unlock(unsigned *p){assert(*p);*p=0;}
`+table+batch+`
static void reset(){used=pt_refused=flushes=mali_lock=valid_calls=0;limit=16;pt_top=pt_root=nullptr;pt_top_phys=pt_root_phys=pt_transtab=0;memset(p1576_map,0,sizeof(p1576_map));}
static uint64_t entry(uint64_t va){auto *middle=table_of(pt_top[(va>>30)&31]);auto *leaf=table_of(middle[(va>>21)&511]);return leaf[(va>>12)&511];}
int main(){
 reset();assert(hakios_mali_map_private_batch(508*4096,0x100000,16));
 assert(hakios_p1576_map_evidence(0)==1&&hakios_p1576_map_evidence(1)==16&&hakios_p1576_map_evidence(2)==2&&!hakios_p1576_map_evidence(3));
 for(unsigned i=0;i<16;i++)assert(entry((508+i)*4096ull)==((0x100000ull+i*4096)|PTE_AF|PTE_SH_INNER|PTE_AP_RW|PTE_PAGE));
 assert(valid_calls==32&&!mali_lock&&pt_transtab==pt_root_phys);
 reset();assert(hakios_mali_map_private_batch(0,0x1fe000,4)==false);
 assert(hakios_p1576_map_evidence(1)==2&&hakios_p1576_map_evidence(2)==1&&hakios_p1576_map_evidence(3)==1&&!mali_lock);
 assert(entry(4096)!=0&&entry(8192)==0);
 reset();limit=4;assert(!hakios_mali_map_private_batch(508*4096,0x100000,16));
 assert(hakios_p1576_map_evidence(1)==4&&hakios_p1576_map_evidence(2)==1&&hakios_p1576_map_evidence(3)==1&&!mali_lock);
 reset();assert(map_page(0,0x100000));unsigned before=flushes;
 assert(map_page_as(4096,0x300000,false)&&flushes==before+1);
 assert(entry(4096)&PTE_AP_RO);assert(!hakios_mali_map_private_batch(8192,0x300000,1));
 assert(!entry(8192)&&hakios_p1576_map_evidence(1)==0&&!mali_lock);
 assert(!hakios_mali_map_private_batch(1,0x100000,1));
 puts("PASS P1576 actual table construction, leaf flush span, physical validation, partial failure, legacy RO and admission source checks");
}
`);
