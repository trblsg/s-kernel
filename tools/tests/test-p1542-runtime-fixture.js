const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const r=p=>fs.readFileSync(path.resolve(__dirname,'../..',p),'utf8').replace(/\r\n/g,'\n');
const m=r('drivers/gpu/mali/hakios.mali.c'),d=r('drivers/display/dpu/hakios.exynos_dpu.c');
function cut(s,a,b){let i=s.indexOf(a),j=s.indexOf(b,i+1);assert(i>=0&&j>i,a);return s.slice(i,j);}
const pre=`#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#define FALSE false
#define THREAD_AWAKENED 0
typedef void *event_t;
static uint64_t now;
static uint64_t mach_absolute_time(void){return now;}
static void thread_wakeup_prim(event_t e,bool one,int why){(void)e;(void)one;(void)why;}
`;
const main=`
int main(void){
 unsigned s=0,g=0;
 assert(!p149_present_waits && !p149_present_timeouts && !p149_present_ticks);
 assert(p1542_grace_next(&s,15000000000ULL,1000000)==10000&&s==1);
 assert(p1542_grace_next(&s,20000000000ULL,1500000)==8000&&s==2);
 assert(p1542_grace_next(&s,1000000000ULL,1000000)==15000&&s==0);
 assert(p1542_grace_next(&s,20000000000ULL,3100000)==15000&&s==0);
 assert(p1542_grace_next(&s,10000000000ULL,1000000)==10000&&s==0);
 hakios_p1542_present_arm(1);now=100;hakios_p149_present_signal();now=200;hakios_p149_present_signal();
 assert(hakios_p1542_present_take(1,&g)==100&&g==1);
 hakios_p1542_present_arm(2);assert(hakios_p1542_present_take(2,&g)==0&&!g);
 now=300;hakios_p149_present_signal();assert(hakios_p1542_present_take(2,&g)==0&&!g);
 hakios_p1542_present_arm(3);now=400;hakios_p149_present_signal();
 assert(hakios_p1542_present_take(3,&g)==400&&g==4);
 assert(hakios_p1542_present_take(25,&g)==0&&!g);
 puts("PASS P1542 actual bounded grace and one-shot notification ticket");return 0;
}
`;
const present=cut(d,'static uint32_t p149_present_opt=1','static bool p149_present_waitable');
fs.writeFileSync(process.argv[2],pre+cut(m,'static unsigned p1542_grace_next','extern void hakios_p1542_present_arm')+present+main);
