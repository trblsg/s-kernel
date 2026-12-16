import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8');
const cpu=read('xnu/files/cpu.c'),top=read('userland/src/cputop.c'),inj=read('userland/src/inject.c'),gov=read('drivers/power/exynos/hakios.exynos_cpufreq.c');
const cut=(s,a,b)=>{const i=s.indexOf(a),j=s.indexOf(b,i+1);assert(i>=0&&j>i);return s.slice(i,j);};
assert(inj.includes('dispatch_semaphore_wait(p1596_sensor_ready,DISPATCH_TIME_FOREVER)'));
assert(inj.includes('__atomic_store_n(&hid_client,client,__ATOMIC_RELEASE)'));
assert(gov.includes('p1596-idle-window')&&gov.includes('p1596-stage')&&gov.includes('p1596-ufs'));
assert(read('xnu/fork.sh').includes('--retire-vfs'));
assert(top.includes('memset(p1596_named,0,sizeof(p1596_named))'));
// init uses libmini (no stdbool.h). Compile the real revision gate below
// without importing bool, true or false, as in the freestanding build.
const init=read('userland/src/init.c');
const gate=cut(init,'int rev96=0;size_t n96=sizeof(rev96);','\n        }');
assert(gate.includes('int paired96=')&&gate.includes('p1595_scratch();'));
const fixture=`#include <assert.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
static uint64_t wall=100;
static uint64_t mach_absolute_time(void){return wall;}
${cut(cpu,'volatile uint32_t hakios_p1596_idle_active','#include "hakios_p1588_impl.h"')}
#define MAX_PROCS 4
static struct {int pid;} now[MAX_PROCS];
static unsigned lookups;
static int proc_name(int pid,char *out,size_t n){lookups++;if(pid==0)return 0;const char *s=pid==1?"backboardd":"SpringBoard";snprintf(out,n,"%s",s);return (int)strlen(out);}
${cut(top,'static char p1596_names','/* P1585:')}
static int rev96_mock,rev95_mock,gate_calls,scratch_calls;
static int sysctlbyname(const char *key,void *out,size_t *n,void *unused,size_t len){
 (void)unused;(void)len;assert(*n==sizeof(int));gate_calls++;
 int rev=!strcmp(key,"kern.hakios.p1596_revision")?rev96_mock:rev95_mock;
 if(!rev)return -1;
 memcpy(out,&rev,sizeof(rev));return 0;
}
static void p1595_scratch(void){scratch_calls++;}
static void init_gate(int var_kept){
 int rev95=0;size_t n95=sizeof(rev95);
 ${gate}
}
int main(void){
 rev96_mock=1596;rev95_mock=1595;init_gate(1);assert(gate_calls==1&&!scratch_calls);
 rev96_mock=0;init_gate(1);assert(gate_calls==3&&scratch_calls==1);
 init_gate(0);assert(gate_calls==4&&scratch_calls==1);
 assert(!p1596_idle_claim(0,100));hakios_p1596_idle_end=200;hakios_p1596_idle_active=1;
 assert(!p1596_idle_claim(8,100));assert(!p1596_idle_claim(0,200));
 assert(p1596_idle_claim(7,0)==1&&hakios_p1596_idle_writers[0]==1);
 hakios_p1596_idle_active=0;p1596_idle_done(1);assert(!hakios_p1596_idle_writers[0]);
 hakios_p1596_idle_active=2;assert(p1596_idle_claim(0,199)==2);p1596_idle_done(2);
 hakios_p1596_idle_active=4;assert(!p1596_idle_claim(0,100));
 char out[64];now[0].pid=1;assert(p1596_name(0,out,sizeof(out))==10&&!strcmp(out,"backboardd"));
 assert(p1596_name(0,out,4)==3&&!strcmp(out,"bac")&&lookups==1);
 assert(!p1596_name(1,out,sizeof(out))&&!p1596_name(1,out,sizeof(out))&&lookups==2);
 memset(p1596_named,0,sizeof(p1596_named));now[0].pid=2;assert(p1596_name(0,out,sizeof(out))==11&&!strcmp(out,"SpringBoard"));
 assert(lookups==3&&p1596_name_calls==3&&p1596_name_hits==2);
 puts("PASS P1596 idle admission and per-look process-name memo");return 0;
}
`;
if(process.argv[2])fs.writeFileSync(process.argv[2],fixture);
console.log('PASS P1596 thermal source contract');
