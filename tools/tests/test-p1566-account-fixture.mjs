import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8').replace(/\r\n/g,'\n');
const s=read('xnu/files/processor.c'),a=s.indexOf('static unsigned p1566_account_on;'),b=s.indexOf('\nvoid\nprocessor_state_update_idle',a);
const h=read('drivers/power/hakios.p1563_window.h');
assert(a>=0&&b>a);
const g=read('drivers/power/exynos/hakios.exynos_cpufreq.c');
assert(g.includes('p1566_good[ci]==c->online')&&g.includes('p1566_streak[ci]>=3u')&&g.includes('!p1533_busy()')&&g.includes('hakios_p124_ufs_safe() && !hakios_p124_ufs_busy()'));
assert(g.includes('p1566_fg[ci]=MAX(p1566_fg[ci],valid?fg:total)')&&g.includes('c->load = MAX(c->load, (uint32_t)(100 * busy / span));'));
assert(g.includes('epoch!=p1567_prev_epoch[i]')&&g.includes('p1567_raw_good[ci]==4')&&g.includes('p1566_good[ci]>0'));
assert(s.includes('processor==current_processor() && processor->active_thread==thread')&&s.includes('thread->sched_pri<=MAXPRI_THROTTLE'));
fs.writeFileSync(process.argv[2],`
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#define MAX_SCHED_CPUS 8
#define IDLEPRI 0
#define MAXPRI_THROTTLE 4
#define BASEPRI_USER_INITIATED 37
typedef struct mock_processor {int cpu_id;} *processor_t;
static processor_t mock_current;
static processor_t current_processor(void){return mock_current;}
static uint64_t clock_mock=100;
static uint64_t mach_absolute_time(void){return clock_mock;}
`+h+s.slice(a,b)+`
int main(void){
 struct mock_processor dummy={0};
 processor_t p=&dummy;mock_current=p;
 assert(p1563_big_window(2000000,1,1,337000)==962000);
 assert(p1565_dual_window(1248000,0,1,337000)==1053000);
 uint64_t v=99,epoch=99;
 assert(hakios_p1567_account_read(0,&v,&epoch)==1);
 p1566_account_switch(p,true);assert(hakios_p1567_account_read(0,&v,&epoch)==1);
 hakios_p1566_account_enable();assert(hakios_p1567_account_read(0,&v,&epoch)==2);
 p1566_account_switch(p,true);assert(!hakios_p1567_account_read(0,&v,&epoch)&&v==0&&epoch==0);
 clock_mock=150;assert(!hakios_p1567_account_read(0,&v,&epoch)&&v==50);
 p1566_account_switch(p,true);clock_mock=200;
 assert(!hakios_p1567_account_read(0,&v,&epoch)&&v==100);
 hakios_p1566_remote_priority(p);clock_mock=250;
 assert(hakios_p1567_account_read(0,&v,&epoch)==4);
 p1566_account_switch(p,true);clock_mock=300;p1566_account_switch(p,false);
 assert(!hakios_p1567_account_read(0,&v,&epoch)&&v==100&&epoch==1);
 // Remote processor state update must not modify elapsed fields.
 struct mock_processor other={1};mock_current=&other;clock_mock=350;
 p1566_account_switch(p,true);
 assert(hakios_p1567_account_read(0,&v,&epoch)==4);
 assert(p1566_accounts[0].since==300 && p1566_accounts[0].total==100);
 mock_current=p;clock_mock=400;p1566_account_switch(p,true);
 assert(!hakios_p1567_account_read(0,&v,&epoch)&&v==100&&epoch==2);
 clock_mock=450;assert(!hakios_p1567_account_read(0,&v,&epoch)&&v==150&&epoch==2);
 unsigned fg=99;
 assert(p1566_fg_pct(100,90,0,70,&fg)&&fg==20);
 assert(p1566_fg_pct(100,90,0,90,&fg)&&fg==0);
 assert(!p1566_fg_pct(100,90,0,91,&fg));
 assert(!p1566_fg_pct(100,90,99,1,&fg));
 assert(!p1566_fg_pct(0,0,0,0,&fg));
 assert(p1566_rated(95,5,2000000,1066000,true)==31);
 assert(p1566_rated(95,21,2000000,1066000,true)==95);
 assert(p1566_rated(95,5,2000000,1066000,false)==95);
 assert(p1566_rated(95,5,962000,1066000,true)==66);
 assert(p1566_rated(10,11,1000000,1053000,true)==10);
 assert(p1566_rated(10,0,1,UINT32_MAX,true)==10);
 // Nested writer invalidates generation, next local event recovers.
 p1566_accounts[0].seq|=1;
 assert(hakios_p1567_account_read(0,&v,&epoch)==3);
 p1566_account_switch(p,false);assert(p1566_accounts[0].epoch==3);
 p1566_accounts[0].seq++;assert(hakios_p1567_account_read(0,&v,&epoch)==4);
 clock_mock=500;p1566_account_switch(p,false);
 assert(!hakios_p1567_account_read(0,&v,&epoch)&&epoch==3);
 dummy.cpu_id=1;clock_mock=500;p1566_account_switch(p,true);clock_mock=499;
 assert(hakios_p1567_account_read(1,&v,&epoch)==5);
 p1566_account_switch(p,false);assert(!hakios_p1567_account_read(1,&v,&epoch)&&epoch==1&&v==0);
 assert(hakios_p1567_account_read(8,&v,&epoch)==1);
 hakios_p1566_shadow_config(0xf0,false);
 hakios_p1566_placement_shadow(0xff,4,4);
 hakios_p1566_placement_shadow(0xff,0,4);
 hakios_p1566_placement_shadow(0xf0,4,4);
 hakios_p1566_placement_shadow(0xff,0,37);
 assert(hakios_p1566_shadow_count(0,false)==2&&hakios_p1566_shadow_count(0,true)==1);
 assert(hakios_p1566_shadow_count(1,false)==0);
 hakios_p1566_shadow_config(0xf0,true);
 hakios_p1566_placement_shadow(0xff,0,37);
 hakios_p1566_placement_shadow(0xff,4,37);
 hakios_p1566_placement_shadow(0x01,0,37);
 assert(hakios_p1566_shadow_count(1,false)==2&&hakios_p1566_shadow_count(1,true)==1);
 assert(hakios_p1567_shadow_info(true)==7 && hakios_p1567_shadow_info(false)==(0xf0ull|(1ull<<32)));
 uint64_t busy=0,span=0,skew=0;
 assert(p1568_window(0,0,100,101,0,0,&busy,&span,&skew)==1);
 assert(p1568_window(100,101,200,201,99,98,&busy,&span,&skew)==2);
 assert(p1568_window(100,101,200,201,99,201,&busy,&span,&skew)==3);
 assert(p1568_window(100,120,200,220,99,150,&busy,&span,&skew)==4);
 assert(!p1568_window(100,101,200,201,99,199,&busy,&span,&skew));
 assert(busy==1&&span==99&&skew==2&&p1568_upper_pct(busy,span)==2);
 assert(!p1568_window(100,101,200,201,99,179,&busy,&span,&skew));
 assert(busy==21&&span==99&&skew==2);
 assert(p1568_fg(busy,span,skew,10,28,&fg)&&fg==6);
 assert(!p1568_fg(busy,span,skew,10,34,&fg));
 assert(!p1568_fg(busy,span,skew,10,9,&fg));
 assert(p1568_upper_pct(100,99)==100);
 assert(hakios_p1568_shadow_reason(5)==4);
 assert(hakios_p1568_shadow_reason(4)==2);
 assert(hakios_p1568_shadow_reason(2)==1);
 puts("PASS P1568 bracketed idle/foreground bounds and shadow refusal reasons");
 puts("PASS P1567 actual accounting, local rebase, remote generation, clock recovery and shadow");
 return 0;
}
`);
console.log('PASS P1566 extracted scheduler state and policy fixture');
