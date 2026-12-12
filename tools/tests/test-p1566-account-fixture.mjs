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
assert(g.includes('p1566_fg[ci]=MAX(p1566_fg[ci],fg)')&&g.includes('c->load = MAX(c->load, (uint32_t)(100 * busy / span));'));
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
static uint64_t clock_mock=100;
static uint64_t mach_absolute_time(void){return clock_mock;}
`+h+s.slice(a,b)+`
int main(void){
 struct mock_processor dummy={0};
 processor_t p=&dummy;
 assert(p1563_big_window(2000000,1,1,337000)==962000);
 assert(p1565_dual_window(1248000,0,1,337000)==1053000);
 uint64_t v=99;
 assert(!hakios_p1566_account_read(0,&v));
 p1566_account_switch(p,true);assert(!hakios_p1566_account_read(0,&v));
 hakios_p1566_account_enable();assert(!hakios_p1566_account_read(0,&v));
 p1566_account_switch(p,true);assert(hakios_p1566_account_read(0,&v)&&v==0);
 clock_mock=150;assert(hakios_p1566_account_read(0,&v)&&v==50);
 p1566_account_switch(p,true);clock_mock=200;
 assert(hakios_p1566_account_read(0,&v)&&v==100);
 hakios_p1566_remote_priority(p);clock_mock=250;
 assert(hakios_p1566_account_read(0,&v)&&v==100);
 p1566_account_switch(p,true);clock_mock=300;p1566_account_switch(p,false);
 assert(hakios_p1566_account_read(0,&v)&&v==150);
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
 // A reader never spins on an odd sequence; contested writers disqualify.
 p1566_accounts[0].seq|=1;
 assert(!hakios_p1566_account_read(0,&v));
 p1566_account_switch(p,false);assert(p1566_accounts[0].bad==1);
 p1566_accounts[0].seq++;assert(!hakios_p1566_account_read(0,&v));
 dummy.cpu_id=1;clock_mock=500;p1566_account_switch(p,true);clock_mock=499;
 assert(!hakios_p1566_account_read(1,&v));
 p1566_account_switch(p,false);assert(!hakios_p1566_account_read(1,&v));
 assert(!hakios_p1566_account_read(8,&v));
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
 puts("PASS P1566 actual scheduler accounting, remote invalidation, sequence rejection, lower-only rating and placement shadow");
 return 0;
}
`);
console.log('PASS P1566 extracted scheduler state and policy fixture');
