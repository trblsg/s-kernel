import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8').replace(/\r\n/g,'\n');
const cut=(s,a,b)=>{const i=s.indexOf(a),j=s.indexOf(b,i+1);assert(i>=0&&j>i);return s.slice(i,j);};
const bt=read('drivers/bluetooth/bcm4361/hakios.bcm4361_bt.c'),touch=read('drivers/input/touch/hakios.s6sy761.c'),lx=read('drivers/wifi/lx/hakios.lx.c'),base=read('wifi/lx/src/lx_base.c'),net=read('drivers/net/hakios.net.c');
for(const x of ['!ISSET(tp->t_state,TS_ISOPEN)','!__atomic_load_n(&kctl_owns,__ATOMIC_ACQUIRE)','!__atomic_load_n(&busy,__ATOMIC_ACQUIRE)','clock_interval_to_deadline(50,NSEC_PER_MSEC','if(!p1601_owner_idle(tp))p127_bt_idle(tp);'])assert(bt.includes(x),x);
for(const [a,b] of [['bt_cu_open(dev_t','bt_cu_close('],['bt_cu_close(','bt_cu_read('],['kctl_connect(','kctl_disconnect('],['kctl_disconnect(','kctl_send(']])assert(cut(bt,a,b).includes('p1601_owner_changed();'),a);
assert(lx.includes('if(strcmp(name,"p127_ticker")==0)return (hakios_p127_mode()&P127_TICKER)!=0 || hakios_p1568_requested()!=0;'));
for(const x of ['wait=100','if(overdue>50 || late_streak>=2)','deadline_fault=true','lx_os_sleep(&p127_ticker_event,ticks_to_ns(wait))'])assert(base.includes(x),x);
for(const x of ['!finger1601 && !had_irq1601 && !irq_low()','had_irq1601=true;','hakios_display_requested_on()!=0 && !dark && !want'])assert(touch.includes(x),x);
assert(net.includes('hakios_p1568_requested() && n->link->poll==NULL'));
assert(net.includes('stats_only?100:(quiet < 100 ? 2 : 10)'));
const c=`#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
typedef uintptr_t event_t;
struct tty {unsigned t_state;};
#define TS_ISOPEN 1
#define ISSET(a,b) ((a)&(b))
#define NSEC_PER_MSEC 1000000u
#define THREAD_UNINT 0
#define THREAD_WAITING 1
#define THREAD_AWAKENED 2
#define THREAD_TIMED_OUT 3
#define THREAD_CONTINUE_NULL 0
static unsigned profile=1,p127_bt_attached,kctl_owns,busy,locked,armed,cleared,blocks,wake_calls,race;
static struct tty *target;
static unsigned hakios_p1568_requested(void){return profile;}
static void tty_lock(struct tty *t){(void)t;assert(!locked);locked=1;}
static void tty_unlock(struct tty *t){(void)t;assert(locked);locked=0;}
static void thread_wakeup(event_t e){(void)e;wake_calls++;}
static void clock_interval_to_deadline(unsigned n,unsigned u,uint64_t *d){assert(n==50&&u==NSEC_PER_MSEC);*d=50;}
static int assert_wait_deadline(event_t e,int i,uint64_t d){(void)e;(void)i;assert(!locked&&d==50);armed++;if(race)target->t_state=TS_ISOPEN;return THREAD_WAITING;}
static int current_thread(void){return 0;}
static int clear_wait(int t,int w){(void)t;(void)w;cleared++;return 0;}
static int thread_block(int c){(void)c;assert(!locked);blocks++;return THREAD_TIMED_OUT;}
${cut(bt,'static unsigned p1601_owner_seq;','void hakios_p1601_bt_report')}
${cut(touch,'static unsigned p1601_touch_interval(','void hakios_p1601_touch_report')}
int main(void){
 struct tty t={0};target=&t;
 assert(p1601_owner_idle(&t)&&armed==1&&blocks==1&&p1601_owner_timeouts==1);
 p1601_owner_changed();assert(wake_calls==1&&p1601_owner_seq==1);
 busy=1;assert(!p1601_owner_idle(&t));busy=0;kctl_owns=1;assert(!p1601_owner_idle(&t));kctl_owns=0;
 p127_bt_attached=1;assert(!p1601_owner_idle(&t));p127_bt_attached=0;profile=0;assert(!p1601_owner_idle(&t));profile=1;
 race=1;assert(p1601_owner_idle(&t)&&cleared==1);assert(!p1601_owner_idle(&t));
 unsigned streak=0;for(unsigned i=0;i<49;i++)assert(p1601_touch_interval(1,1,4,&streak)==4);
 assert(p1601_touch_interval(1,1,4,&streak)==8);
 assert(p1601_touch_interval(1,0,4,&streak)==4&&streak==0);
 streak=50;assert(p1601_touch_interval(1,1,16,&streak)==16&&streak==0);
 streak=50;assert(p1601_touch_interval(0,1,4,&streak)==4&&streak==0);
 puts("PASS P1601 extracted owner wait and touch cadence");return 0;
}
`;
if(process.argv[2])fs.writeFileSync(process.argv[2],c);
console.log('PASS P1601 source contracts');
