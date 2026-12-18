import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8').replace(/\r\n/g,'\n');
const cut=(s,a,b)=>{const i=s.indexOf(a),j=s.indexOf(b,i+1);assert(i>=0&&j>i);return s.slice(i,j);};
const sh=read('drivers/input/ssp/hakios.ssp.c'),usb=read('drivers/usb/hakios.dwc3.c'),pci=read('wifi/lx/brcmfmac/lx_pci.c'),cfg=read('wifi/lx/brcmfmac/lx_cfg.c'),inj=read('userland/src/inject.c'),gnss=read('userland/src/gnssd.m');
for(const x of ['#define P1602_SHUB_INTID 83u','strcmp(HAKIOS_DEVICE,"starlte")','idle_us==4000 && ms==100 && done==gnss_pending','if(spi_errors!=p1602_shub_errors)','p1602_shub_stop(); /* console mutation','p1602_shub_start();','sleep_ms(1);'])assert(sh.includes(x),x);
for(const x of ['quiet99=deny==0','n_events!=events99','pep[PEP_IN].active?8u','!want_return&&!want_restart&&!want_drop_ms','p1602_usb_mid_choose(chosen,next_ms,quiet99,p1599_usb_quiet)'])assert(usb.includes(x),x);
for(const x of ['default_poll && r==IRQ_NONE','lx_p1602_station_quiet()','!restore_pending','p1602_empty=0'])assert(pci.includes(x),x);
assert(cfg.includes('!__atomic_load_n(&p1602_station_busy,__ATOMIC_ACQUIRE)')&&cfg.includes('c.scan_over,__ATOMIC_ACQUIRE)==1'));
assert(inj.includes('if(!p1602_input_on || ((struct service *)refcon)->p1602_motion)')&&inj.includes('CFBundleGetIdentifier(main)')&&inj.includes('IOHIDEventSystemClientCreateWithType(NULL, types[i], NULL)')&&inj.includes('CFSTR("bundleID")},*values[]={identifier}')&&inj.includes('IOHIDEventSystemClientCreateWithType(NULL, types[i], attributes1603)'));
assert(usb.includes('deny==(8u|256u) && closed && poll_ms==2')&&usb.includes('!(acm.lines&1) && !host_first_said'));
assert(gnss.includes('p1602_status_phase?NSEC_PER_SEC/2:0')&&gnss.includes('write_status_impl(true)'));
const c=`#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define __unused __attribute__((unused))
#define HAKIOS_DEVICE "starlte"
#define BANK_GPA1 0x40u
#define PIN_HOST_REQ 7u
#define KERN_SUCCESS 0
#define THREAD_UNINT 0
#define THREAD_WAITING 1
#define THREAD_AWAKENED 2
#define THREAD_TIMED_OUT 3
#define THREAD_CONTINUE_NULL 0
#define NSEC_PER_MSEC 1000000u
typedef int kern_return_t;
typedef int wait_result_t;
typedef uintptr_t event_t;
static uintptr_t alive=1;
static unsigned profile=1,regs[1024],spi_errors,attach_error,detaches,masks,unmasks,masked=1,waits,clears,high,fire_mode,gnss,ignore_con,w1c_high,w1c_count;
static uint64_t wall=100,deadline_seen;
static unsigned hakios_p1568_requested(void){return profile;}
static uint32_t rd(uintptr_t p,unsigned off){assert(p==alive);return regs[off/4];}
static void wr(uintptr_t p,unsigned off,uint32_t v){assert(p==alive);if(off==0xa04){w1c_count++;regs[off/4]&=~v;if(w1c_high)high=1;return;}if(ignore_con&&off==0x704)return;regs[off/4]=v;}
static unsigned pin_con(uintptr_t p,unsigned b,unsigned pin){return (rd(p,b)>>(4*pin))&15;}
static bool host_req(void){return high!=0;}
static bool gnss_pending(void){return gnss!=0;}
static uint64_t mach_absolute_time(void){return wall;}
static void clock_interval_to_deadline(unsigned ms,unsigned units,uint64_t *out){assert(units==NSEC_PER_MSEC);*out=wall+26ull*1000*ms;}
static void (*handler)(void *,uint32_t);
static kern_return_t gic_v3_spi_attach(uint32_t id,bool edge,void (*fn)(void *,uint32_t),void *ctx){assert(id==83&&!edge&&!ctx);if(attach_error)return 1;handler=fn;return 0;}
static void gic_v3_spi_mask(uint32_t id){assert(id==83);masked=1;masks++;}
static void gic_v3_spi_unmask(uint32_t id){assert(id==83);masked=0;unmasks++;}
static void gic_v3_spi_detach(uint32_t id){assert(id==83&&masked);handler=NULL;detaches++;}
static void thread_wakeup(event_t e){(void)e;}
static int assert_wait_deadline(event_t e,int mode,uint64_t d){(void)e;(void)mode;assert(masked);deadline_seen=d;waits++;return THREAD_WAITING;}
static int current_thread(void){return 0;}
static int clear_wait(int t,int w){(void)t;(void)w;clears++;return 0;}
static int thread_block(int c){(void)c;if(fire_mode==1){high=1;handler(NULL,83);return THREAD_AWAKENED;}if(fire_mode==2){high=1;return THREAD_TIMED_OUT;}if(fire_mode==3){high=0;handler(NULL,83);return THREAD_AWAKENED;}if(fire_mode==4){high=1;regs[0xa04/4]|=128;return THREAD_TIMED_OUT;}return THREAD_TIMED_OUT;}
${cut(sh,'#define P1602_SHUB_INTID','void hakios_p1602_shub_report')}
${cut(usb,'static bool p1603_usb_stall(','static unsigned p1599_usb_choose(')}
${cut(pci,'static unsigned p1602_poll_interval(','static unsigned\np1600_poll_interval(')}
static void reset_pilot(void){p1602_shub_attached=p1602_shub_fault=false;p1602_shub_proof=p1602_shub_empty=0;p1603_shub_retry_at=0;p1603_shub_retried=false;high=0;fire_mode=0;gnss=0;masked=1;regs[0x40/4]=0x1234567;regs[0x704/4]=0x23456789;regs[0x904/4]=0x55;attach_error=ignore_con=w1c_high=0;}
int main(void){
 reset_pilot();profile=0;p1602_shub_start();assert(!p1602_shub_attached);profile=1;
 p1602_shub_start();assert(p1602_shub_attached&&p1602_shub_admissions==1&&masked);
 assert(regs[0x40/4]==0xf1234567&&regs[0x704/4]==0x13456789&&(regs[0x904/4]&128)==0);
 assert(p1602_shub_idle(wall+50000)&&deadline_seen==wall+50000&&masked);
 for(unsigned i=0;i<3;i++){high=0;fire_mode=1;assert(p1602_shub_idle(wall+300000)&&masked);}
 assert(p1602_shub_proof==3&&p1602_shub_qualified==1&&p1602_shub_watchdog(3)==8);
 high=0;fire_mode=2;assert(p1602_shub_idle(wall+300000)&&deadline_seen==wall+208000);
 assert(!p1602_shub_attached&&p1602_shub_fault&&p1602_shub_missed==1&&detaches==1);
 assert(regs[0x40/4]==0x1234567&&regs[0x704/4]==0x23456789&&regs[0x904/4]==0x55);
 p1602_shub_start();assert(!p1602_shub_attached);
 reset_pilot();attach_error=1;p1602_shub_start();assert(!p1602_shub_attached&&p1602_shub_fault);
 reset_pilot();ignore_con=1;p1602_shub_start();assert(!p1602_shub_attached&&p1602_shub_fault);
 reset_pilot();p1602_shub_start();fire_mode=3;for(unsigned i=0;i<8;i++)assert(p1602_shub_idle(wall+300000));assert(!p1602_shub_attached&&p1602_shub_fault);
 reset_pilot();p1602_shub_start();spi_errors++;assert(!p1602_shub_idle(wall+300000)&&!p1602_shub_attached);
 reset_pilot();p1602_shub_start();for(unsigned i=0;i<3;i++){high=0;fire_mode=1;assert(p1602_shub_idle(wall+300000));}
 high=0;fire_mode=4;assert(p1602_shub_idle(wall+300000)&&!p1602_shub_attached&&p1603_shub_boundary==1&&p1603_shub_retry_at>wall);
 p1603_shub_maybe_retry();assert(!p1602_shub_attached);wall=p1603_shub_retry_at+1;
 p1603_shub_maybe_retry();assert(!p1602_shub_attached);high=0;fire_mode=0;gnss=1;p1603_shub_maybe_retry();assert(!p1602_shub_attached);
 gnss=0;p1603_shub_maybe_retry();assert(p1602_shub_attached&&p1603_shub_retried&&p1603_shub_retry==1&&p1602_shub_proof==0);
 for(unsigned i=0;i<3;i++){high=0;fire_mode=1;assert(p1602_shub_idle(wall+300000));}
 high=0;fire_mode=4;assert(p1602_shub_idle(wall+300000)&&!p1602_shub_attached&&!p1603_shub_retry_at);
 /* A live request before W1C, or one appearing during W1C, must go back to pump without sleeping or unmasking. */
 reset_pilot();p1602_shub_start();unsigned oldwait=waits,oldclear=w1c_count,oldunmask=unmasks;
 high=1;assert(p1602_shub_idle(wall+300000)&&p1604_shub_pre_high==1&&waits==oldwait&&w1c_count==oldclear&&unmasks==oldunmask&&masked);
 high=0;regs[0xa04/4]|=128;w1c_high=1;assert(p1602_shub_idle(wall+300000)&&p1604_shub_post_high==1&&waits==oldwait&&w1c_count==oldclear+1&&unmasks==oldunmask&&masked);
 w1c_high=0;high=0;regs[0xa04/4]|=128;assert(p1602_shub_idle(wall+300000)&&p1604_shub_pending_low==2&&waits==oldwait+1&&unmasks==oldunmask+1&&masked);
 unsigned clean4=p1604_shub_clean;oldclear=w1c_count;assert(p1602_shub_idle(wall+300000)&&p1604_shub_clean==clean4+1&&w1c_count==oldclear&&masked);
 unsigned stalled=0;for(unsigned i=0;i<249;i++)assert(!p1603_usb_stall(1,0,&stalled));
 assert(p1603_usb_stall(1,0,&stalled));assert(!p1603_usb_stall(1,1,&stalled)&&stalled==0);
 stalled=250;assert(!p1603_usb_stall(0,0,&stalled)&&stalled==0);
 assert(p1602_usb_mid_choose(2,2,1,9)==2&&p1602_usb_mid_choose(2,2,1,10)==4);
 assert(p1602_usb_mid_choose(2,2,0,50)==2&&p1602_usb_mid_choose(8,2,1,50)==8&&p1602_usb_mid_choose(20,20,1,50)==20);
 unsigned streak=0;for(unsigned i=0;i<249;i++)assert(p1602_poll_interval(4,1,&streak)==4);
 assert(p1602_poll_interval(4,1,&streak)==8);assert(p1602_poll_interval(4,0,&streak)==4&&streak==0);
 streak=250;assert(p1602_poll_interval(2,1,&streak)==2&&streak==0);
 puts("PASS P1602 extracted IRQ admission, wake, watchdog, rollback and cadence");return 0;
}
`;
if(process.argv[2])fs.writeFileSync(process.argv[2],c);
console.log('PASS P1602 source contracts');
