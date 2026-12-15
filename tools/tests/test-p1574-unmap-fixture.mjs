import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8').replace(/\r\n/g,'\n');
const c=read('drivers/gpu/mali/hakios.mali.c'),cpp=read('drivers/gpu/mali/hakios.mali.cpp');
const cut=(s,a,b)=>{const i=s.indexOf(a),j=s.indexOf(b,i+1);assert(i>=0&&j>i,a);return s.slice(i,j)};
const legacy=cut(c,'static void\nunmap_pages(', '/* P1574: same leaf');
const span=cut(c,'static void\np1574_unmap_private_pages(', '/* PLL_G3D');
const owner=cut(c,'enum { P1582_UNKNOWN,','void\nhakios_mali_unmap(');
const checked=cut(c,'static unsigned p1581_unmap_reserved;',  '/*\n * After entries change');
assert(cpp.includes('trace && b->p1568_private_wc && !b->user && !b->surface'));
assert(cpp.includes('bool safe75=hakios_mali_reclaim_safe(b->last_seq);') && cpp.includes('bool disposed75=safe75 && p11_dispose(b,try83?&busy83:nullptr);'));
const dispose=cut(cpp,'static uint64_t p1580_close_size','void HakiosMaliReap(void)');
fs.writeFileSync(process.argv[2],`
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
using vm_offset_t=uintptr_t;
#define GPU_VA_BITS 35
#define MALI_RECENT 2
#define PMU_G3D_STATUS 0
#define G3D_ON 1
#define bzero(p,n) memset(p,0,n)
static uint64_t top[32],middle[512],leaf0[512],leaf1[512],*pt_top=top;
static unsigned flushes,cleared,locks,updates,freed,trips,complete_calls,releases,drops;
static unsigned mali_job_lock,mali_lock,p11_dma_uncertain,p1272_live,mali_va;
static bool g3d_awake=true,g3d_lab_gpu_safe=true,on=true,update_ok=true;
static int pmu_obj,*pmu=&pmu_obj;
static uint64_t pt_transtab;
static uint64_t now;
struct {uint64_t address,size;unsigned freed;} mali_recent[MALI_RECENT];
static uint64_t *table_of(uint64_t p){return reinterpret_cast<uint64_t *>(p);}
static void FlushPoC_DcacheRegion(vm_offset_t p,uint64_t size){
 assert(size && !(size%8));auto *v=(uint64_t *)p;
 for(unsigned i=0;i<size/8;i++)assert(v[i]==0);
 flushes++;cleared+=(unsigned)(size/8);
}
static void lck_mtx_lock(unsigned *l){assert(!*l);*l=1;locks++;}
static bool lck_mtx_try_lock(unsigned *l){if(*l)return false;lck_mtx_lock(l);return true;}
static void lck_mtx_unlock(unsigned *l){assert(*l);*l=0;}
static bool p1272_mmio_ok(){return on;}
static unsigned rd(int *,unsigned){return g3d_awake?G3D_ON:0;}
static unsigned pt_transcfg(){return 0;}
static bool as0_update(uint64_t,unsigned){assert(mali_job_lock&&mali_lock);updates++;return update_ok;}
static void g3d_lab_trip(unsigned n){assert(n==4);trips++;}
static bool mali_va_free(unsigned *,uint64_t,uint64_t){freed++;return true;}
static unsigned hakios_p1575_mali_profile(){return 1;}
static uint64_t mach_absolute_time(){return ++now;}
static void absolutetime_to_nanoseconds(uint64_t t,uint64_t *n){*n=t*1000;}
struct Memory {void complete(){complete_calls++;}void release(){releases++;}};
struct mali_buffer{uint64_t address,size;bool p1568_private_wc,user;void *surface;Memory *memory;};
static void MiniIOSurfaceDrop(void *){drops++;}
`+legacy+span+owner+checked+dispose+`
static void reset(){
 memset(top,0,sizeof(top));memset(middle,0,sizeof(middle));
 for(auto &v:leaf0)v=0x55;
 for(auto &v:leaf1)v=0x55;
 top[0]=(uintptr_t)middle;middle[0]=(uintptr_t)leaf0;middle[1]=(uintptr_t)leaf1;
 flushes=cleared=locks=updates=freed=trips=complete_calls=releases=drops=0;
 p11_dma_uncertain=0;g3d_awake=on=update_ok=true;pt_top=top;
 g3d_lab_gpu_safe=true;p1272_live=1;
 p1581_unmap_reserved=0;memset(p1581_unmap_ticks,0,sizeof(p1581_unmap_ticks));
 p1584_unmap_reserved=0;memset(p1584_unmap_ticks,0,sizeof(p1584_unmap_ticks));
 p1582_job_owner=0;memset(p1582_job_hold,0,sizeof(p1582_job_hold));memset(p1582_job_wait,0,sizeof(p1582_job_wait));
 memset(p1574_lifetime,0,sizeof(p1574_lifetime));memset(p1575_hot,0,sizeof(p1575_hot));memset(p1580_close_size,0,sizeof(p1580_close_size));
}
int main(){
 reset();uint64_t stats[2]={};uint64_t addr=508ull*4096;
 assert(hakios_mali_unmap_private_checked(addr,24ull*4096,stats));
 assert(stats[0]==24&&stats[1]==3&&flushes==3&&cleared==24&&updates==1&&freed==1);
 assert(p1584_unmap_ticks[0]==1&&p1584_unmap_ticks[4]==1&&p1584_unmap_ticks[6]==1&&p1584_unmap_ticks[7]==1&&p1581_unmap_ticks[0]==0);
 assert(leaf0[507]==0x55&&leaf0[508]==0&&leaf0[511]==0&&leaf1[0]==0&&leaf1[19]==0&&leaf1[20]==0x55);
 reset();assert(hakios_mali_unmap_checked(addr,24ull*4096)&&flushes==24&&updates==1);
 reset();stats[0]=stats[1]=0;assert(!hakios_mali_unmap_private_checked(addr+1,4096,stats)&&!locks);
 assert(!hakios_mali_unmap_private_checked(addr,1,stats)&&!locks);
 assert(!hakios_mali_unmap_private_checked((1ull<<35)-4096,8192,stats)&&!locks);
 reset();p11_dma_uncertain=1;assert(!hakios_mali_unmap_private_checked(addr,4096,stats)&&!flushes&&!freed&&!mali_lock&&!mali_job_lock);
 reset();on=false;assert(!hakios_mali_unmap_private_checked(addr,4096,stats)&&!flushes&&!freed);
 reset();on=g3d_awake=false;assert(hakios_mali_unmap_private_checked(addr,4096,stats)&&flushes==1&&!updates&&freed==1);
 assert(p1581_unmap_ticks[0]==1&&p1581_unmap_ticks[3]==1&&p1581_unmap_ticks[7]==0);
 reset();assert(hakios_mali_unmap_private_checked(addr,4096,stats));
 assert(p1581_unmap_ticks[0]==1&&p1581_unmap_ticks[2]==1&&p1581_unmap_ticks[4]==1&&p1581_unmap_ticks[5]==2&&p1581_unmap_ticks[6]==1&&p1581_unmap_ticks[7]==1&&p1581_unmap_ticks[9]==p1581_unmap_ticks[8]);
 assert(p1582_job_hold[P1582_UNMAP][0]==1 && p1582_job_hold[P1582_UNMAP][1]>0 && p1582_job_owner==P1582_UNKNOWN && p1582_job_wait[P1582_UNKNOWN][0]==1);
 reset();p1582_job_owner=P1582_SUBMIT;assert(hakios_mali_unmap_private_checked(addr,4096,stats)&&p1582_job_wait[P1582_SUBMIT][0]==1&&p1582_job_owner==P1582_UNKNOWN);
 reset();bool busy83=false;mali_job_lock=1;
 assert(!hakios_p1583_try_unmap_private(addr,4096,stats,&busy83)&&busy83&&mali_job_lock&&!mali_lock&&!locks&&!updates&&!freed&&!flushes&&p1581_unmap_reserved==0);
 mali_job_lock=0;assert(hakios_p1583_try_unmap_private(addr,4096,stats,&busy83)&&!busy83&&freed==1&&!mali_job_lock);
 reset();update_ok=false;assert(!hakios_p1583_try_unmap_private(addr,4096,stats,&busy83)&&!busy83&&p11_dma_uncertain&&!freed);
 reset();p1581_unmap_reserved=128;assert(hakios_mali_unmap_private_checked(addr,4096,stats)&&p1581_unmap_ticks[0]==0);
 reset();update_ok=false;Memory mem;mali_buffer b={addr,24ull*4096,true,false,nullptr,&mem};
 assert(!p11_dispose(&b)&&b.memory==&mem&&!releases&&!freed&&trips==1&&p11_dma_uncertain);
 assert(HakiosMaliP1574Lifetime(1)==1&&HakiosMaliP1580Close(1,0)==0);
 reset();assert(p11_dispose(&b)&&!b.memory&&releases==1&&flushes==3);
 assert(HakiosMaliP1574Lifetime(3)==1&&HakiosMaliP1574Lifetime(4)==24&&HakiosMaliP1574Lifetime(5)==3);
 assert(HakiosMaliP1580Close(1,0)==1&&HakiosMaliP1580Close(1,1)==24ull*4096&&HakiosMaliP1580Close(1,4)==24);
 reset();mali_buffer imported={addr,24ull*4096,true,true,(void*)1,&mem};
 assert(p11_dispose(&imported)&&flushes==24&&complete_calls==1&&releases==1&&drops==1);
 assert(HakiosMaliP1574Lifetime(3)==0);
 puts("PASS P1574 exact private span unmap, leaf boundary, legacy import, fault/quarantine and lifetime counters");
}
`);
