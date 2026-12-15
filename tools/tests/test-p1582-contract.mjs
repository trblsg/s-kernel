import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8').replace(/\r\n/g,'\n');
const c=read('drivers/gpu/mali/hakios.mali.c'),lab=read('drivers/gpu/mali/hakios.mali_lab.h');
const sections=[['mali_submit_observed(','\nuint32_t\nhakios_mali_submit','P1582_SUBMIT'],['static void\ngov_set(unsigned level)','\n/* `busy`','P1582_GOV'],['static void\ng3d_idle_gate(void)','\n/*\n * kern.hakios.g3d_sleep','P1582_GATE'],['static bool\np1574_unmap_checked(','\nbool\nhakios_mali_unmap_checked','P1582_UNMAP'],['void\nhakios_mali_unmap(uint64_t gpu, uint64_t size)','\n/* BO disposal','P1582_LEGACY_UNMAP'],['void\nhakios_mali_mapped(void)','\n/* The entries','P1582_MAPPED']];
for(const [a,b,kind] of sections){
 const i=c.indexOf(a),j=c.indexOf(b,i+1);assert(i>=0&&j>i,kind);
 const s=c.slice(i,j);
 assert.equal(s.split('p1582_hold_begin('+kind+')').length,2,kind);
 assert.equal(s.split('p1582_hold_end('+kind+',hold82);lck_mtx_unlock(&mali_job_lock);').length,s.split('lck_mtx_unlock(&mali_job_lock);').length,kind);
}
const log=c.indexOf('say("p1542-gpu-job:');
assert(c.lastIndexOf('lck_mtx_unlock(&mali_job_lock);',log)>c.lastIndexOf('unsigned grace82=',log));
assert(c.includes('p1582_wait_sample(owner82,job81-began81)'));
assert(c.includes('if(on && !asok81)')&&c.includes('__atomic_store_n(&p11_dma_uncertain,1,__ATOMIC_RELEASE)'));
assert(lab.includes('p1582_iobmd,CTLTYPE_STRING|CTLFLAG_RD')&&lab.includes('p1582_job_lock,CTLTYPE_STRING|CTLFLAG_RD'));
const overlay=read('xnu/p1582-iobmd.mjs');
assert(overlay.includes('ae490db1fd85fd555c42987dcd430585282239eb105e85f480cde1387fb9ee84'));
assert(overlay.includes('capacity==32u*1024u*1024u && alignment==page_size && !physicalMask'));
for(const k of ['Z_ZERO_VM_TAG_BT_BIT','scope82.end(0,began82)','scope82.end(1,began82)','scope82.end(2,descriptor82)','scope82.end(3,dma82)','scope82.success=true','P1582 modified overlay base'])assert(overlay.includes(k),k);
assert(read('xnu/fork.sh').includes('node "$HERE/p1582-iobmd.mjs" iokit/Kernel/IOBufferMemoryDescriptor.cpp || return 1'));
const ct=read('userland/src/cputop.c');
assert(ct.includes('scope=top_list_pid_ticks_prior_current_not_ipc')&&ct.includes('if(entered77&1u)')&&ct.includes('memcpy(prior82,current82,sizeof(prior82))'));
const helper=overlay.slice(overlay.indexOf('static unsigned p1582_iobmd_reserved;'),overlay.indexOf('\n`;\nconst edits='));
assert(helper.includes('struct P1582BufferScope'));
if(process.argv[2])fs.writeFileSync(process.argv[2],`
#include <cassert>
#include <cstdint>
#include <cstdio>
static uint64_t tick=10;
static uint64_t mach_absolute_time(){return tick;}
`+helper+`
int main(){
 {P1582BufferScope scope(false);assert(!scope.start());scope.end(0,0);}
 assert(hakios_p1582_iobmd_read(0)==0);
 {P1582BufferScope scope(true);assert(hakios_p1582_iobmd_read(8)==0&&hakios_p1582_iobmd_read(10)==0);auto a=scope.start();tick+=7;scope.end(0,a);auto b=scope.start();tick+=3;scope.end(1,b);scope.success=true;}
 assert(hakios_p1582_iobmd_read(0)==1&&hakios_p1582_iobmd_read(1)==1&&hakios_p1582_iobmd_read(2)==0);
 assert(hakios_p1582_iobmd_read(3)==7&&hakios_p1582_iobmd_read(4)==3&&hakios_p1582_iobmd_read(7)==10);
 {P1582BufferScope scope(true);auto a=scope.start();tick+=5;scope.end(2,a);}
 assert(hakios_p1582_iobmd_read(2)==1&&hakios_p1582_iobmd_read(5)==5);
 for(unsigned i=0;i<40;i++){P1582BufferScope scope(true);}
 assert(hakios_p1582_iobmd_read(0)==32&&hakios_p1582_iobmd_read(36)==0);
 assert(hakios_p1582_iobmd_read(8)==1&&hakios_p1582_iobmd_read(9)==1&&hakios_p1582_iobmd_read(10)==7&&hakios_p1582_iobmd_read(14)==10);
 assert(hakios_p1582_iobmd_read(15)==1&&hakios_p1582_iobmd_read(16)==0&&hakios_p1582_iobmd_read(19)==5&&hakios_p1582_iobmd_read(21)==5);
 puts("PASS P1582 exact bounded allocation scope success, failure and phase accounting");
}
`);
console.log('PASS P1582 job hold scope exits, lock-free adaptive log, allocation pin, unchanged DMA and context evidence');
