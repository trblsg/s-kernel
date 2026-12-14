import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8').replace(/\r\n/g,'\n');
const p=read('tools/metal/m2v/0017-p1581-borrow-priming-cache.patch');
for(const k of ['pub unsafe fn system_default_with_observed81','P1581_CACHE_HOOK.with(|v| v.replace(hook))','f(device, cache.as_raw()) == 1','f(self.device, 0)','P1577Scope::new(109)','let cache81 = super::create::P1581CacheScope::new(device, cache);','drop(cache81);'])assert(p.includes(k),k);
assert(p.indexOf('let cache81 =')<p.indexOf('drop(cache81);'));
const m=read('tools/mesa/panvk/zz-panvk-p1581-priming-cache.patch');
for(const k of ['p1581_device == (uint64_t)(uintptr_t)vk_device_to_handle(device)','if (p1581_cache || !p1580_meta_cb)','if (device != p1581_device)','return meta->pipeline_cache','P1581_PHASE(110,0,cache_obj != NULL)','P1581_PHASE(111,0,cache_obj != NULL)','P1581_PHASE(112,0,result == VK_SUCCESS)'])assert(m.includes(k),k);
assert.equal(m.split('+   VkResult result = disp->CreateGraphicsPipelines(_device, p1581_effective_cache(device, meta),').length,2);
assert(m.includes('+      result = disp->CreateGraphicsPipelines(_device, p1581_effective_cache(device, meta),')&&m.includes('+   VkResult result = disp->CreateComputePipelines(_device, p1581_effective_cache(device, meta),'));
const newLines=m.split('\n').filter(x=>x.startsWith('+')&&!x.startsWith('+++')).map(x=>x.slice(1)).join('\n');
assert(!/meta->pipeline_cache\s*=(?!=)/.test(newLines),'do not mutate stored meta handle');
const clean=s=>s.replaceAll('_Thread_local','thread_local').replaceAll('__attribute__((visibility("default"))) ','').replaceAll('__attribute__((visibility("hidden"))) ','');
const a=newLines.indexOf('static _Thread_local uint64_t p1581_device'),z=newLines.indexOf('static inline VkPipelineCache',a),e=newLines.indexOf('\n}',z)+2;
assert(a>=0&&z>a&&e>z);
const bind=clean(newLines.slice(a,z));
const effective=clean(newLines.slice(z,e)).replace('#ifdef __APPLE__\n','').replace('#endif\n','');
const heap=read('tools/mesa/panvk/zz-panvk-p1581-tiler-allocation.patch');
for(const k of ['size == 32u * 1024u * 1024u','P1581_BO_PHASE(113,0,bo != NULL)','P1581_BO_PHASE(114,0,ret == 0)'])assert(heap.includes(k),k);
assert.equal(heap.split('\n').filter(s=>s.startsWith('-')&&!s.startsWith('---')).length,0);
const icd=read('tools/metal/bridge/icd.rs'),bridge=read('tools/metal/bridge/NativeMetalObjects.rs'),n=read('userland/src/metalvk/NativeBridgeMetalFrontend.mm');
assert(icd.includes('dlsym(handle,c"hakios_p1581_priming_cache".as_ptr())')&&bridge.includes('if flags&32!=0')&&bridge.includes('unsafe { Device::system_default_with_observed81'));
assert(n.includes('flags|16u|(p1571OpenEnabled()?32u:0u)')&&n.includes('phase77[83]')&&n.includes('stage<=114'));
const c=read('drivers/gpu/mali/hakios.mali.c'),lab=read('drivers/gpu/mali/hakios.mali_lab.h');
assert(c.includes('stats && size<65536u && __atomic_fetch_add(&p1581_unmap_reserved,1u,__ATOMIC_RELAXED)<128u'));
assert(c.includes('asok81=as0_update(pt_transtab,pt_transcfg())')&&c.includes('if(on && !asok81)')&&lab.includes('p1581_small_unmap,CTLTYPE_STRING|CTLFLAG_RD'));
if(process.argv[2])fs.writeFileSync(process.argv[2],`
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <thread>
using VkPipelineCache=uint64_t;
struct vk_device {int unused;};
struct vk_meta_device {VkPipelineCache pipeline_cache;};
static uintptr_t vk_device_to_handle(vk_device *d){return reinterpret_cast<uintptr_t>(d);}
using Observer=void(*)(uint32_t,uint32_t,uint32_t);
static thread_local Observer p1580_meta_cb;
static void observe(uint32_t,uint32_t,uint32_t){}
`+bind+'\n'+effective+`
int main(){
 vk_device a{},b{};vk_meta_device meta{};
 uint64_t da=vk_device_to_handle(&a),db=vk_device_to_handle(&b);
 assert(!hakios_p1581_priming_cache(da,42));
 p1580_meta_cb=observe;
 assert(!hakios_p1581_priming_cache(0,42));
 assert(hakios_p1581_priming_cache(da,42)==1);
 assert(hakios_p1581_cache_matches(da,42)&&!hakios_p1581_cache_matches(db,42));
 assert(p1581_effective_cache(&a,&meta)==42&&p1581_effective_cache(&b,&meta)==0);
 meta.pipeline_cache=77;assert(p1581_effective_cache(&a,&meta)==77);meta.pipeline_cache=0;
 assert(!hakios_p1581_priming_cache(da,43)&&!hakios_p1581_priming_cache(db,0));
 std::thread t([&]{assert(!hakios_p1581_cache_matches(da,42)&&p1581_effective_cache(&a,&meta)==0);p1580_meta_cb=observe;assert(hakios_p1581_priming_cache(db,99)==1);assert(p1581_effective_cache(&b,&meta)==99);assert(hakios_p1581_priming_cache(db,0)==1);});t.join();
 assert(p1581_effective_cache(&a,&meta)==42);
 assert(hakios_p1581_priming_cache(da,0)==1&&!hakios_p1581_cache_matches(da,42)&&p1581_effective_cache(&a,&meta)==0);
 assert(!hakios_p1581_priming_cache(da,0));
 puts("PASS P1581 exact-device scoped cache borrow, nested rejection, TLS isolation, explicit-cache precedence and release");
}
`);
console.log('PASS P1581 scoped existing cache, shader lookup evidence, tiler split and bounded unmap');
