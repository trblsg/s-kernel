import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8').replace(/\r\n/g,'\n');
const patch=read('tools/metal/m2v/0015-p1579-prime-cache-evidence.patch');
for(let i=60;i<=81;i++)assert(patch.includes('P1577Scope::new('+i+')'),i);
for(const x of ['self.render_step(RenderStep','Call::CreateGraphicsPipelines','Call::CreateComputePipelines','device.device_wait_idle()','primer.disk.keep','while let Some(release)','Lookup::Hit(bytes)','self.loaded = Some(bytes)','check_vulkan_header','write_record','self.store.write_failed()'])assert(patch.includes(x),x);
const n=read('userland/src/metalvk/NativeBridgeMetalFrontend.mm');
assert(n.includes('phase77[50]')&&n.includes('(stage>=60 && stage<=81)')&&n.includes('p1579-native-phase'));
assert(n.includes('capture79.emit(trace76,"create");')&&n.includes('capture79.emit(_p1576Id,"buffer");'));
const a=n.indexOf('static std::atomic<unsigned> p1578WarmRows;'),z=n.indexOf('static void p1575Work(',a);
assert(a>=0&&z>a);
const observer=n.slice(a,z);
const cb=observer.slice(observer.indexOf('static void p1578QueueObserver'));
assert(!/p1575NativeRow\(|snprintf\(|NSLog\(/.test(cb));
const gl=read('userland/src/eagl.c'),hash=read('userland/src/s9_ioshash4.h');
assert(gl.includes('sample77 && (sample79&1u) && size>=1048576u')&&gl.includes('pair79=true;sum=s9_ioshash4_pair79(base,size)')&&gl.includes('scalar=s9_ioshash4_reference(base,size)'));
assert(gl.includes('sample77=sample79<8u;')&&gl.includes('hash79_cpu'));
const cc=read('drivers/power/max77705/hakios.max77705.c');
const i=cc.indexOf('static uint64_t p1579_handoff_word'),j=cc.indexOf('static uint64_t p1578_cc_counts',i);
assert(i>=0&&j>i);
const hand=cc.slice(i,j);
assert(!/locked_read\(|read8\(|write8\(/.test(hand));
assert(cc.includes('p1579_handoff_save(0,sv,cv,c12v,st,cc,c12);')&&cc.includes('p1579_handoff_save(1,sv,cv,c12v,st,cc,c12);'));
const plugin=read('userland/src/metalvk/HakiosMetalVK.mm');
assert(plugin.includes('p1579-poster-init:')&&plugin.includes('scope=device_init_not_activation_callback'));
if(process.argv[2])fs.writeFileSync(process.argv[2],`
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <atomic>
#include <vector>
#include <string>
static uint64_t ticks=100;
static uint64_t nowUs(){return ticks;}
static uint64_t p1274_thread_ns(){return ticks*1000;}
static uint64_t mach_absolute_time(){return ticks;}
static int getpid(){return 77;}
static std::vector<std::string> logs;
static void p1575NativeRow(const char *s){logs.emplace_back(s);}
`+hash+'\n'+observer+'\n'+hand+`
int main(){
 std::vector<uint8_t> v(10658224);
 uint32_t x=7;for(auto &b:v){x=x*1664525u+1013904223u;b=x>>24;}
 for(unsigned o=0;o<16;o++)for(size_t len=0;len<1024;len++)
   assert(s9_ioshash4_pair79(v.data()+o,len)==s9_ioshash4_reference(v.data()+o,len));
 for(size_t len: {1048576u,10658196u,10658207u}){
   auto d=s9_ioshash4_pair79(v.data()+1,len);
   assert(d==s9_ioshash4_fast(v.data()+1,len)&&d==s9_ioshash4_unroll(v.data()+1,len));
   v[len]^=0x80;assert(s9_ioshash4_pair79(v.data()+1,len)!=d);v[len]^=0x80;
 }
 P1579WarmCapture outer(true);
 p1578QueueObserver(56,1,0);ticks+=7;p1578QueueObserver(56,0,1);
 assert(logs.empty());
 {P1579WarmCapture inner(true);p1578QueueObserver(58,1,0);ticks+=3;p1578QueueObserver(58,0,0);inner.emit(2,"buffer");}
 assert(p1579WarmCurrent==&outer&&logs.size()==1&&logs[0].find("s58=1/3/3000/1/0")!=std::string::npos);
 p1578QueueObserver(57,1,0);ticks+=4;p1578QueueObserver(57,0,1);
 outer.emit(1,"create");assert(!p1579WarmCurrent&&logs.size()==2&&logs[1].find("s56=1/7/7000/0/0")!=std::string::npos);
 assert(logs[1].find("s57=1/4/4000/0/0")!=std::string::npos);
 uint8_t st[3]={0x2f,5,0x82},cc[4]={0,8,0,7};
 p1579_handoff_save(0,true,true,true,st,cc,0x60);
 assert(p1579_handoff_valid[0]==15&&p1579_handoff_word[0]==UINT64_C(0x600700080082052f)&&p1579_handoff_at[0]==ticks);
 p1579_handoff_save(1,true,false,false,st,cc,0);
 assert(p1579_handoff_valid[1]==9&&p1579_handoff_word[1]==UINT64_C(0x000700080082052f));
 puts("PASS P1579 full-byte hash equivalence, deferred observer and immutable handoff fixture");
}
`);
console.log('PASS P1579 prime/cache scopes, unchanged validation, queue log outside runtime, bounded hash and early handoff');
