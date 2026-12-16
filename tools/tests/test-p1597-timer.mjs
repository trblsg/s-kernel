import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8');
const cut=(s,a,b)=>{const i=s.indexOf(a),j=s.indexOf(b,i+1);assert(i>=0&&j>i);return s.slice(i,j);};
const cpu=read('xnu/files/cpu.c'),provider=read('drivers/power/hakios.thermal_provider.c');
const gate=cut(provider,'static bool p1568_flag(void)','/* Called only for an unrecovered ARM64 user abort');
assert(gate.includes('p1597_eval_1548')&&gate.includes('p1597_eval_1568'));
assert(read('xnu/p125-timer-observer.py').includes('hakios_p1597_timer_callback((uintptr_t)func,0)'));
assert(read('xnu/p125-timer-observer.py').includes('hakios_p1597_timer_callback((uintptr_t)func,1)'));
assert(read('tools/p1588-symbol-index.mjs').includes('e81fd7fd034f3195a4f53c692536e5aa'));
const c=`#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "${path.join(root,'userland/src/p1562_cache.h').replaceAll('\\','/')}"
static unsigned reads,selected,invalid;
static int PE_parse_boot_argn(const char *name,void *out,int size){
 unsigned v=0;reads++;assert(size==(int)sizeof(v));
 if(name[0]=='c'&&atoi(name+1)==(int)selected)v=invalid==1?2:1;
 else if(invalid==2&&!strcmp(name,"c67"))v=1;
 else if(!strcmp(name,"p1278"))v=2;
 else if(!strcmp(name,"p1279")||!strcmp(name,"p1277")||!strcmp(name,"p122"))v=1;
 else return 0;
 memcpy(out,&v,sizeof(v));return 1;
}
${gate}
static uint64_t wall=100;
static uint64_t mach_absolute_time(void){return wall;}
${cut(cpu,'volatile uint32_t hakios_p1596_idle_active','#include "hakios_p1588_impl.h"')}
static unsigned mock_cpu=3;
static unsigned hakios_p125_cpu(void){return mock_cpu;}
static uint64_t hakios_p125_code(uintptr_t p){return p;}
${cut(cpu,'volatile uint64_t hakios_p1597_timer','void hakios_p1241_timer_observe(unsigned cpu,unsigned reasons);')}
int main(int argc,char **argv){
 assert(argc==3);selected=(unsigned)atoi(argv[1]);invalid=(unsigned)atoi(argv[2]);
 unsigned enabled=hakios_p1568_requested();assert(enabled==(selected==68&&!invalid));
 assert(hakios_p1548_requested()==(selected>=48&&selected<=68&&!invalid));
 unsigned before=reads;for(unsigned i=0;i<10000;i++){assert(hakios_p1568_requested()==enabled);assert(hakios_p1548_requested()==(selected>=48&&selected<=68&&!invalid));}
 assert(reads==before);
 hakios_p1597_timer_callback(123,0);assert(!hakios_p1597_cb[0][3][0][0].count);
 hakios_p1596_idle_active=1;hakios_p1596_idle_end=200;
 hakios_p1597_timer_callback(123,0);hakios_p1597_timer_callback(123,0);hakios_p1597_timer_callback(123,1);
 assert(hakios_p1597_cb[0][3][0][0].func==123&&hakios_p1597_cb[0][3][0][0].count==2);
 assert(hakios_p1597_cb[0][3][1][0].count==1);
 for(unsigned i=0;i<16;i++)hakios_p1597_timer_callback(1000+i,0);
 assert(hakios_p1597_cb_drop[0][3][0]==1&&!hakios_p1596_idle_writers[0]);
 wall=200;hakios_p1597_timer_callback(123,0);assert(hakios_p1597_cb[0][3][0][0].count==2);
 assert(p1597_wait_skip(1,0,0,0,1,1,13,10));
 assert(!p1597_wait_skip(1,0,0,0,1,1,14,10));
 assert(!p1597_wait_skip(1,1,0,0,1,1,13,10));
 assert(!p1597_wait_skip(1,0,0,1,1,1,13,10));
 assert(!p1597_wait_skip(1,0,0,0,0,1,13,10));
 assert(!p1597_wait_skip(1,0,0,0,1,0,13,10));
 assert(!p1597_wait_skip(1,0,0,0,1,1,9,10));
 puts("PASS P1597 immutable profile, callback window and unchanged startup status");return 0;
}
`;
if(process.argv[2])fs.writeFileSync(process.argv[2],c);
console.log('PASS P1597 source contract');
