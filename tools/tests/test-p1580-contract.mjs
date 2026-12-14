import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8').replace(/\r\n/g,'\n');
const p=read('tools/metal/m2v/0016-p1580-recording-evidence.patch');
for(let i=82;i<=95;i++)assert.equal(p.split('P1577Scope::new('+i+')').length,2,'stage '+i);
assert.equal(p.split('\n').filter(s=>s.startsWith('-')&&!s.startsWith('---')).length,0,'no Vulkan operation removed');
const m=read('tools/mesa/panvk/panvk-p1580-meta-observer.patch');
for(const key of ['p1580_meta_event(96, 0, entry != NULL)','p1580_meta_event(97, 0, result == VK_SUCCESS)','p1580_meta_event(98, 0, result == VK_SUCCESS)','p1580_meta_event(99, 0, meta->pipeline_cache != VK_NULL_HANDLE)','_Thread_local','visibility("default")'])assert(m.includes(key),key);
const d=read('tools/mesa/panvk/zz-panvk-p1580-device-observer.patch');
for(let i=101;i<=108;i++){assert(d.includes('P1580_PHASE('+i+', 1, 0)'));assert(d.includes('P1580_PHASE('+i+', 0,'));}
assert.equal(d.split('\n').filter(s=>s.startsWith('-')&&!s.startsWith('---')).length,0,'no device creation operations removed');
assert(read('userland/src/metalvk/HakiosMetalVK.mm').includes('scope=current_queue_not_submitter'));
const icd=read('tools/metal/bridge/icd.rs');
assert(icd.includes('dlsym(handle,c"hakios_p1580_meta_observer".as_ptr())')&&icd.includes('unsafe{set(prior);}')&&icd.includes('begin(observer,100);end(observer,100,meta80.is_some());'));
const n=read('userland/src/metalvk/NativeBridgeMetalFrontend.mm');
assert(n.includes('phase77[83]')&&n.includes('stage<=114')&&n.includes('p1580-native-phase'));
assert(n.includes('trace76?nmb_queue_new_observed78(gDevice,p1578QueueObserver):nmb_queue_new(gDevice)'));
const gl=read('userland/src/eagl.c');
assert(!gl.includes('s9_ioshash4_pair79(base,size)')&&gl.includes('else sum=s9_ioshash4_fast(base,size);')&&gl.includes('scalar=s9_ioshash4_reference(base,size)'));
const cpp=read('drivers/gpu/mali/hakios.mali.cpp'), lab=read('drivers/gpu/mali/hakios.mali_lab.h');
const a=cpp.indexOf('static uint64_t p1580_close_size'),z=cpp.indexOf('static uint64_t p1574_lifetime',a);
assert(a>=0&&z>a);
assert(cpp.includes('p1580_close_account(b->size,unmap80,release80,priv?stats[0]:0)'));
assert(lab.includes('p1580_close_sizes,CTLTYPE_STRING|CTLFLAG_RD'));
const lines=m.split('\n').filter(x=>x.startsWith('+')&&!x.startsWith('+++')).map(x=>x.slice(1));
const q=lines.indexOf('#if defined(__APPLE__)'),end=lines.indexOf('#else',q);
assert(q>=0&&end>q);
const observer=lines.slice(q+1,end).join('\n').replace('_Thread_local','thread_local').replaceAll('__attribute__((visibility("hidden"))) ','').replaceAll('__attribute__((visibility("default"))) ',''); // PE/COFF fixture; native Mach-O export gates remain.
if(process.argv[2])fs.writeFileSync(process.argv[2],`
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <thread>
`+observer+'\n'+cpp.slice(a,z)+`
static unsigned hits=0;
static void collect(uint32_t stage,uint32_t begin,uint32_t ok){assert(stage==96&&begin==0&&ok==1);hits++;}
int main(){
 assert(hakios_p1580_meta_observer(collect)==nullptr);
 p1580_meta_event(96,0,1);assert(hits==1);
 std::thread t([]{p1580_meta_event(96,0,1);assert(hakios_p1580_meta_observer(nullptr)==nullptr);});t.join();assert(hits==1);
 auto saved=hakios_p1580_meta_observer(nullptr);assert(saved==collect);
 p1580_meta_event(96,0,1);assert(hits==1);
 assert(hakios_p1580_meta_observer(saved)==nullptr);p1580_meta_event(96,0,1);assert(hits==2);
 assert(hakios_p1580_meta_observer(nullptr)==collect);
 p1580_close_account(65535,10,20,15);
 p1580_close_account(65536,30,40,16);
 p1580_close_account(1048575,50,60,255);
 p1580_close_account(1048576,70,80,256);
 assert(HakiosMaliP1580Close(0,0)==1&&HakiosMaliP1580Close(0,1)==65535);
 assert(HakiosMaliP1580Close(1,0)==2&&HakiosMaliP1580Close(1,2)==80&&HakiosMaliP1580Close(1,3)==100&&HakiosMaliP1580Close(1,4)==271);
 assert(HakiosMaliP1580Close(2,0)==1&&HakiosMaliP1580Close(2,1)==1048576&&HakiosMaliP1580Close(3,0)==0);
 puts("PASS P1580 TLS observer isolation/restoration and BO size accounting");
}
`);
console.log('PASS P1580 recording operations retained, real meta observer, original hash and BO size bins');
