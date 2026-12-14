import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8').replace(/\r\n/g,'\n');
const c=read('drivers/gpu/mali/hakios.mali.c'),cpp=read('drivers/gpu/mali/hakios.mali.cpp');
const cut=(s,a,b)=>{const i=s.indexOf(a),j=s.indexOf(b,i+1);assert(i>=0&&j>i,a);return s.slice(i,j)};
const cache=cut(c,'static unsigned p1566_wait_on,p1568_wait_on;','static uint64_t p1567_bo_kind');
const init=cut(c,'    uint64_t profile75=mach_absolute_time();','\n\t(void)PE_parse_boot_argn("p122"');
const hot=cut(cpp,'static uint64_t p1575_hot[','static bool p11_dispose(');
assert(!cpp.includes('hakios_p1568_requested('));
assert(c.indexOf('HakiosMaliStart();')>=0 && c.includes('hakios_mali_init(void)'));
assert(init.includes('hakios_p1568_requested()!=0') && init.includes('__ATOMIC_RELEASE'));
assert(cpp.includes('bool safe75=hakios_mali_reclaim_safe(b->last_seq);')&&cpp.includes('bool disposed75=safe75 && p11_dispose(b,try83?&busy83:nullptr);'));
const cpu=read('userland/src/cputop.c');
const budget=cut(cpu,'                        bool regular75=','                            printf("p1575-burst:');
const native=read('userland/src/metalvk/NativeBridgeMetalFrontend.mm'),icd=read('tools/metal/bridge/icd.rs');
// The actual include must precede the first use in the translation unit.
const header='#include "s9_bootarg_flag.h"';
assert(native.indexOf(header)>=0 && native.indexOf(header)<native.indexOf('s9_has_boot_flag('),'boot matcher must be declared before first use');
const collections=cut(native,'static bool p1575Collections(){','static void p1575NativeRow(');
const bootHeader=read('userland/src/metalvk/s9_bootarg_flag.h');
for(const t of ['p1575-vt-sampler:','event=release binds=','p1575Bind:stage','p1575-vt-work:','p1575-native-adopt:','p1575-native-icd:','nmb_device_open_observed_mode(loader,cache,p1274OpenObserver,16u|32u)'])assert(native.includes(t),t);
for(const t of ['PFN_vkCreateInstance','PFN_vkEnumeratePhysicalDevices','PFN_vkCreateDevice','first(23)','first(24)','first(25)','old==Err(ptr)','wrap_create75(symbol,wrapped)'])assert(icd.includes(t),t);
fs.writeFileSync(process.argv[2],`
#include <cstdint>
#include <cassert>
#include <cstdio>
#include <cstring>
static uint64_t now;
static unsigned parser_calls;
static bool original;
static uint64_t mach_absolute_time(){return ++now;}
static void absolutetime_to_nanoseconds(uint64_t v,uint64_t *out){*out=v*1000;}
static unsigned hakios_p1568_requested(){parser_calls++;now+=1000;return original;}
`+bootHeader+`
static const char *mock_proc="CollectionsPoster",*mock_args="c68=1";
static const char *getprogname(){return mock_proc;}
static int sysctlbyname(const char *,void *out,size_t *n,void *,size_t){
 size_t len=strlen(mock_args)+1;
 if(len>*n)return -1;
 memcpy(out,mock_args,len);*n=len;return 0;
}
`+collections+cache+hot+`
static void init(){p1566_wait_on=0;`+init+`}
static unsigned p1574_budget[3]={50,50,50},p1575_event_budget[3]={8,8,8};
static uint64_t p1575_last_second=UINT64_MAX;
static unsigned emit(uint64_t boot_s,double p1562_poster_percent){
 unsigned slot74=(unsigned)((boot_s-300)/50);
`+budget+`
 return regular75?1:2;
 }
 return 0;
}
int main(){
 assert(p1575Collections());
 assert(!s9_has_boot_flag("c68=10 xc68=1","c68=1"));
 assert(!hakios_p1575_mali_profile()&&!hakios_p1575_profile_evidence(0));
 original=false;init();assert(parser_calls==1&&hakios_p1575_profile_evidence(0)==1&&!hakios_p1575_mali_profile());
 for(unsigned i=0;i<100;i++)assert(!p1575_gate(0));
 assert(parser_calls==1&&!HakiosMaliP1575Hot(0));
 // Separate boot fixture, not a live profile toggle.
 p1575_profile_ready=0;original=true;init();
 assert(parser_calls==2&&hakios_p1575_mali_profile()&&hakios_p1575_profile_evidence(2)>1000000);
 for(unsigned i=0;i<1000;i++){assert(p1575_gate(0));assert(p1575_gate(2));assert(p1575_gate(4));}
 assert(parser_calls==2&&HakiosMaliP1575Hot(0)==1000&&HakiosMaliP1575Hot(2)==1000&&HakiosMaliP1575Hot(4)==1000);
 assert(HakiosMaliP1575Hot(1)==1000000&&HakiosMaliP1575Hot(15)==0);
 for(unsigned s=300;s<450;s++){
  assert(emit(s,0)==1);
  unsigned slot=(s-300)/50;
  assert(emit(s,0)==0);
  if(s>=340&&s<348)assert(emit(s,300)==2);
  else if(slot==0&&s>=348)assert(emit(s,300)==0);
 }
 assert(!p1574_budget[0]&&!p1574_budget[1]&&!p1574_budget[2]&&!p1575_event_budget[0]);
 puts("PASS P1575 actual cached profile, no repeated parser, hot gate accounting and independent seconds/event reserve");
}
`);
