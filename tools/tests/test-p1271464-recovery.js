// Compile actual awake RX, automatic calibration admission, and profile
// selection against deterministic fake MMIO, clocks and DPU ownership.
// Captured real ID fixture; synthetic C5/CA/B1 responses are not device proof.
const fs=require('fs'),path=require('path'),assert=require('assert');
const root=path.join(__dirname,'../..'),src=fs.readFileSync(path.join(root,'drivers/display/panel/hakios.s6e3ha8.c'),'utf8');
function cut(a,b){const i=src.indexOf(a),j=src.indexOf(b,i+1);assert(i>=0&&j>i,a);return src.slice(i,j)}
assert(process.argv.length===3);
const collect=cut('static bool p146_rx_collect(','static void p1461_log_id_words');
const rx=cut('#define P1464_RX_FATAL','/* Read twice with exact same bytes');
const select=cut('static uint32_t p1464_choose_profile(void)','static bool p1462_frame_same');
const capture=cut('static void p1464_capture_locked(void)','static void p1464_capture_worker');
const worker=cut('static void p1464_capture_worker','static int p1468_variant_sysctl');
const trace=cut('struct p1464_rx_trace {','static uint32_t p1464_selected');
const power=cut('static int p1278_power_locked(bool on)','int hakios_s6e3ha8_power(bool on);');
const fresh=cut('static void fresh_worker','int\nhakios_p9_panel_auto_on');
assert(!power.includes('p1464_pair(')&&!power.includes('p1464_capture_locked('));
assert(power.includes('if(p1278_off_mode==2 && !p1463_direct)p1463_brightness_blocked=false;'));
assert(power.includes('int restore_level=(p1463_direct && p146_restore_ca)?p146_base_level:desired;'));
assert(fresh.indexOf('panel_level!=p1464_brightness_sent')<fresh.indexOf('ok=dsim_send(key_on,sizeof(key_on))'));
assert(fresh.includes('if(p1463_direct && ok)p1463_brightness_blocked=false;'));
assert(fresh.includes('p146_applied!=p146_profile'));
assert(src.includes('if(p1463_direct && p1278_off_mode==2 && p1278_replay_ok')&&src.includes('if(result==1)p1464_host_done=1;'));
assert(src.includes('bool clock=(!p1463_direct || (p146_profile&P146_FFC))'));
assert(src.includes('p1278_mode=2;p1468_selected=p1468_variant;p1469_selected=p1469_restore;'));
assert(src.includes('p1464_state,3,__ATOMIC_RELEASE')&&src.includes('hakios_p1271464_present_hint(void){}'));
assert(src.includes('if(!p1465_vendor_qualified || p146_rx_fenced'));
assert(!capture.includes('hakios_p1271462_park(')&&!capture.includes('p144_ddic_fenced=true')&&!capture.includes('p1277_panel_wake_uncertain'));
assert(capture.includes('hakios_p1271465_awake_abort()'));
assert(src.includes('direct Deep requires explicit arm; default restore1 requires explicit vendor capture of FFC/CA/full live PANEL_SET_BL; Rev1468 baseline remains restore0'));
const pre=String.raw`
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hakios.p1278_panel.h"
#define RX_WORDS 64
#define P1466_TAIL_WORDS 8
#define DSIM_INTSRC 0x50
#define DSIM_FIFOCTRL 0x68
#define DSIM_RXFIFO 0x60
#define EMPTY_RX (1u<<12)
#define RX_DATA_DONE (1u<<18)
#define BTA_TIMEOUT (1u<<20)
#define LPRX_TIMEOUT (1u<<21)
#define RX_BUS_TURN (1u<<25)
#define RX_ECC_ERROR (1u<<15)
#define RX_IRQ_OWNED (RX_DATA_DONE|BTA_TIMEOUT|LPRX_TIMEOUT|RX_BUS_TURN|RX_ECC_ERROR)
#define MAX_RETURN 0x37
#define DCS_READ 0x06
#define PKTHDR_BTA (1u<<24)
#define REG_ID 4
#define REG_GAMMA 0xca
#define REG_AOR 0xb1
#define HA8_CA 34
#define NSEC_PER_MSEC 1000
#define __unused __attribute__((unused))
#define P545_DISP_GUARD_VOID(demand) do{(void)(demand);}while(0)
typedef void *thread_call_t;
typedef void *thread_call_param_t;
enum {P146_FFC=1,P146_CA=2,P146_SHORT=4,P146_DSU=8,P146_BL=16};
enum {P1469_BL_B5=1u<<0,P1469_BL_ELVSS_T=1u<<1,P1469_BL_F4=1u<<2,P1469_BL_B4=1u<<3,P1469_BL_ACL_DIM=1u<<4,P1469_BL_ACL_ON=1u<<5,P1469_BL_IRC=1u<<6,P1469_BL_IRC_ON=1u<<7,P1469_BL_POC1=1u<<8,P1469_BL_POC2=1u<<9,P1469_BL_ALL=(1u<<10)-1};
enum {P1468_STOCK_SHORT=0,P1468_LEGACY_REPRIME=1,P1468_STOCK_LONG2=2};
enum {P1469_BASELINE=0,P1469_CAPTURED_SETBL=1};
static uint32_t p146_rx_reads,p146_rx_ok,p146_rx_reason,p146_rx_stale,p146_rx_discard,p146_rx_irq,p1461_rx_pre,p1461_rx_first,p1462_rx_sub,p1462_rx_n;
static bool p146_rx_fenced,p1464_transport_bad,p1464_id_conflict,p1464_window,p1465_vendor_qualified,p1465_direct_disabled,p1465_cleanup_ok;
static bool p1466_boot_tail_armed;
static uint32_t p1466_late_tail_n,p1466_late_tail_bad,p1466_late_tail_word[P1466_TAIL_WORDS];
static bool p1466_tail_word_ok(uint32_t word){return (word&255u)==8u || ((word&255u)==2u && (((word>>8)&0x3f3fu)==0));}
static uint32_t p1464_frame,p1464_candidates,p1464_pairs,p1464_mismatches,p1464_last_reg,p1464_last_reason,p1464_last_irq,p1464_state,p1464_reason,p1465_stage,p1465_probe_requests;
static uint32_t p146_ready,p146_profile,p146_probe_scope,p146_probe_seq,p146_probe_reason,p1468_selected,p1469_restore,p1469_selected,p1469_capture_ok;
static bool p146_baseline_attempt,p144_ddic_fenced,gamma_ready;
static unsigned p1277_panel_wake_uncertain,p146_boot_stable,p146_boot_enable,p144_pll_stable,p144_pll_enable;
static uint32_t p146_pre_pll[5],p146_boot_pll[5],p144_pll[5],live[5];
static uintptr_t p144_dphy;
static uint32_t panel_id=0x910443;
static int panel_level,p146_base_level;
static uint8_t p146_restore_gamma[HA8_CA];
struct p146_ddic {uint32_t valid,bl_valid;uint8_t status[5],ca[HA8_CA],aor[2],ffc[5];uint8_t b5[3],elvss_t,f4[2],b4[6],acl_dim,acl_on,irc[17],irc_on,poc1[10],poc2[2];};
static struct p146_ddic p146_base;
static uint64_t now,p146_probe_until,irq_at,data_at;
static bool gate,held,keys_open,hold_fault,prepare_fail,abort_ok=true,phy_busy,tx_busy,thermal,awake=true,active,cleared,sticky;
static unsigned req_len,rn,pos,reads,origins,key_opens,key_closes,reg_reads[256],fail_reg,mode,gpara_off;
static uint32_t reply[128],flags;
enum {GOOD,ACK,EMPTY,TRUNCATED,LATE,ECC,MISMATCH,WRONG_ID,NO_IRQ,DUPLICATE,VC_OTHER,OVERRUN,CANCEL};
static void say(const char *f,...){(void)f;}
static void p1462_record_rx(const uint32_t *w,unsigned n){(void)w;p1462_rx_n=n;}
static uint64_t mach_absolute_time(void){now+=50;return now;}
static uint64_t deadline_us(uint64_t us){return mach_absolute_time()+us;}
static void IOSleep(unsigned ms){now+=(uint64_t)ms*1000;}
static bool available(void){return active && now>=data_at && pos<rn;}
static uint32_t rd(uint32_t off){
 if(off==DSIM_FIFOCTRL)return (tx_busy?0x100:0x500)|(available()?0:EMPTY_RX);
 if(off==DSIM_RXFIFO){assert(available());return reply[pos++];}
 if(off==0x1c)return phy_busy?0:0x40f;
 assert(off==DSIM_INTSRC);
 return 0x01000000u|(sticky?RX_DATA_DONE:0)|((active&&!cleared&&now>=irq_at)?flags:0);
}
static void wr(uint32_t off,uint32_t value){assert(off==DSIM_INTSRC&&value==RX_IRQ_OWNED);cleared=true;}
static bool p1278_fifo_idle(void){return p1278_fifo_drained(rd(DSIM_FIFOCTRL));}
static unsigned hakios_p1271463_thermal_stopped(void){return thermal;}
static int hakios_display_requested_on(void){return awake;}
static bool p146_probe_continue(void){return awake&&!p146_rx_fenced&&mach_absolute_time()<p146_probe_until;}
static uint32_t p146_aor_for_level(int level){return 0xb76u-(0xb76u-12u)*(unsigned)(level*level)/(255u*255u);}
static bool dsim_packet(uint32_t h,const uint8_t *p,unsigned len){
 assert(!p&&!len&&gate&&held);
 unsigned type=h&255u;
 if(type==0x15){assert(((h>>8)&255)==0xb0);gpara_off=(h>>16)&255u;origins++;return true;}
 if(type==MAX_RETURN){req_len=h>>8;assert(req_len>0&&req_len<=40);return true;}
 assert(type==DCS_READ&&(h&PKTHDR_BTA));
 unsigned reg=(h>>8)&255u;
 reads++;reg_reads[reg]++;
 if(reg!=REG_ID)assert(keys_open);
 uint8_t data[40]={0};unsigned want=GOOD;
 if(reg==fail_reg)want=mode;
 if(reg==REG_ID){assert(req_len==3);data[0]=0x91;data[1]=0x04;data[2]=want==WRONG_ID?0x44:0x43;}
 else if(reg==0xc5){assert(req_len==5);const uint8_t f[]={0x0d,0x10,0xb4,0x3e,0x01};memcpy(data,f,5);}
 else if(reg==REG_GAMMA){assert(req_len==34);data[0]=1;for(unsigned i=1;i<34;i++)data[i]=(uint8_t)(i+2);}
 else if(reg==REG_AOR && gpara_off==0){assert(req_len==2);unsigned v=p146_aor_for_level(panel_level);data[0]=v>>8;data[1]=v;}
 else if(reg==0xb5 && gpara_off==0){assert(req_len==3);data[0]=0x19;data[1]=0xdc;data[2]=0x22;}
 else if(reg==0xb5 && gpara_off==22){assert(req_len==1);data[0]=0x0c;}
 else if(reg==0xf4 && gpara_off==0){assert(req_len==2);data[0]=0xeb;data[1]=0x17;}
 else if(reg==0xb4 && gpara_off==0){assert(req_len==6);const uint8_t v[]={0,0x44,0x80,0x65,0x26,0};memcpy(data,v,6);}
 else if(reg==0xb4 && gpara_off==0x0f){assert(req_len==1);data[0]=0x20;}
 else if(reg==0x55 && gpara_off==0){assert(req_len==1);data[0]=0;}
 else if(reg==0xb8 && gpara_off==18){assert(req_len==17);for(unsigned i=0;i<17;i++)data[i]=(uint8_t)(0x20+i);}
 else if(reg==0xb8 && gpara_off==0){assert(req_len==1);data[0]=0x15;}
 else if(reg==0xb1 && gpara_off==0x06){assert(req_len==10);for(unsigned i=0;i<10;i++)data[i]=(uint8_t)(0x80+i);}
 else if(reg==0xb8 && gpara_off==0x53){assert(req_len==2);data[0]=0x0f;data[1]=0xff;}
 else assert(false);
 if(want==MISMATCH && reg_reads[reg]==2)data[req_len-1]^=1;
 memset(reply,0,sizeof(reply));rn=0;pos=0;
 if(req_len==2){reply[rn++]=0x22u|((uint32_t)data[0]<<8)|((uint32_t)data[1]<<16);}
 else{
    reply[rn++]=0x1600001cu|(req_len<<8);
    for(unsigned i=0;i<req_len;i+=4){uint32_t w=0;for(unsigned j=0;j<4&&i+j<req_len;j++)w|=(uint32_t)data[i+j]<<(8*j);reply[rn++]=w;}
 }
 if(want==ACK){rn=1;reply[0]=0x04840002;}
 if(want==EMPTY)rn=0;
 if(want==TRUNCATED)rn=1;
 if(want==DUPLICATE){reply[rn++]=0x21;}
 if(want==VC_OTHER)reply[0]|=0x40;
 if(want==OVERRUN){rn=65;}
 flags=want==NO_IRQ?0:BTA_TIMEOUT;
 if(want==ECC)flags|=RX_ECC_ERROR;
 irq_at=now+100;data_at=now+(want==LATE?20500:200);
 active=true;cleared=false;
 if(want==CANCEL)awake=false;
 return true;
}
bool hakios_p1278_dpu_held_idle(uint32_t frame){return held&&gate&&!hold_fault&&frame==2335;}
bool hakios_p1271462_prepare_awake(void){if(prepare_fail)return false;assert(!gate);gate=true;return true;}
bool hakios_p1278_dpu_hold_begin(void){assert(gate&&!held);held=true;return true;}
bool hakios_p1278_dpu_hold_end(void){assert(held&&gate);held=false;return !hold_fault;}
bool hakios_p1271465_awake_abort(void){assert(gate);held=false;hold_fault=false;gate=false;return abort_ok;}
void hakios_p1271462_cancel(void){assert(!held);gate=false;}
bool hakios_p1278_dpu_hold_faulted(void){return hold_fault;}
bool hakios_p1278_dpu_capture(struct p1278_dpu_state *d){
 memset(d,0,sizeof(*d));d->path=0xb1;d->end=(2959u<<16)|1439u;d->scaled_size=(2960u<<16)|1440u;d->frame=2335;
 for(unsigned i=0;i<2;i++){d->enc[i][0]=8;d->enc[i][2]=(128u<<16)|2960u;d->enc[i][3]=(720u<<16)|40u;d->enc[i][4]=(720u<<16)|720u;}
 return held;
}
static void p1278_link_capture(struct p1278_link_state *l){*l=(struct p1278_link_state){.config=0x4887c7f,.resol=0xb9001e0,.cprs=0xa,.slice01=0x2d002d0,.slice23=0x2d002d0,.fifo=rd(DSIM_FIFOCTRL),.phy=rd(0x1c)};}
static bool p1278_drain_held(uint32_t frame){return hakios_p1278_dpu_held_idle(frame)&&p1278_fifo_idle()&&p1278_phy_drained(rd(0x1c));}
static bool panel_keys(bool open){assert(held&&gate);if(open){assert(!keys_open);key_opens++;}else key_closes++;keys_open=open;return true;}
static bool p144_clock_witness(void){
 p144_pll_stable=1;p144_pll_enable=0x800000;memcpy(p144_pll,live,sizeof(live));
 return (p146_profile&P146_FFC)?p146_live_ffc_ok(p144_pll_stable,p144_pll_enable,p144_pll,p146_pre_pll,(p146_ready&P146_FFC)!=0):p144_ffc_clock_ok(p144_pll_stable,p144_pll_enable,p144_pll);
}
static uint32_t p1464_queued,p1464_checks;
static thread_call_t p1464_capture_call=(void*)1;
static bool p1463_direct=true,p1463_attempted;
static int plock,*panel_lock=&plock;
static unsigned owner,scheduled;
static void p1464_kick(void);
static void lck_mtx_lock(int *p){assert(!*p);*p=1;}
static void lck_mtx_unlock(int *p){assert(*p);*p=0;}
static bool p146_awake_idle(void){return awake&&!p144_ddic_fenced&&!p1277_panel_wake_uncertain;}
bool hakios_p1271463_present_available(void){return !prepare_fail;}
static bool hakios_p1271463_power_idle(void){return true;}
static bool hakios_p12711_pilot_claim(unsigned n){if(owner)return false;owner=n;return true;}
static void hakios_p12711_pilot_release(unsigned n){assert(owner==n);owner=0;}
static void clock_interval_to_deadline(unsigned v,unsigned u,uint64_t *t){*t=now+(uint64_t)v*u;}
static void thread_call_enter_delayed(thread_call_t t,uint64_t at){assert(t&&at>=now);scheduled++;}
`;
const post=String.raw`
static void reset(void){
 p146_rx_reads=p146_rx_ok=p146_rx_reason=p146_rx_stale=p146_rx_discard=p146_rx_irq=p1461_rx_pre=p1461_rx_first=p1462_rx_sub=p1462_rx_n=0;
 p146_rx_fenced=p1464_transport_bad=p1464_id_conflict=p1464_window=p1465_vendor_qualified=p1465_direct_disabled=p1465_cleanup_ok=false;
 p1466_boot_tail_armed=true;p1466_late_tail_n=p1466_late_tail_bad=0;memset(p1466_late_tail_word,0,sizeof(p1466_late_tail_word));
 p1464_frame=p1464_candidates=p1464_pairs=p1464_mismatches=p1464_last_reg=p1464_last_reason=p1464_last_irq=p1464_reason=p1464_trace_count=p1465_stage=p1465_probe_requests=0;p1464_state=3;
 p146_ready=p146_profile=p146_probe_scope=p146_probe_seq=p146_probe_reason=p1468_selected=p1469_restore=p1469_selected=p1469_capture_ok=p1277_panel_wake_uncertain=0;
 p146_baseline_attempt=p144_ddic_fenced=gamma_ready=false;
 p146_boot_stable=p144_pll_stable=1;p146_boot_enable=p144_pll_enable=0x800000;
 const uint32_t stock[]={0,0,0x12,0x29,0x40};
 memcpy(live,stock,sizeof(live));memcpy(p146_boot_pll,stock,sizeof(live));
 memset(p146_pre_pll,0,sizeof(live));memset(p146_restore_gamma,0,sizeof(p146_restore_gamma));
 p144_dphy=1;panel_level=70;p146_base_level=-1;panel_id=0x910443;
 gate=held=keys_open=hold_fault=prepare_fail=phy_busy=tx_busy=thermal=active=cleared=sticky=false;abort_ok=true;awake=true;
 now=irq_at=data_at=0;p146_probe_until=500000;req_len=rn=pos=reads=origins=key_opens=key_closes=fail_reg=mode=flags=gpara_off=0;
 memset(reg_reads,0,sizeof(reg_reads));memset(p1464_traces,0,sizeof(p1464_traces));
 p1463_direct=true;p1463_attempted=false;p1464_queued=p1464_checks=owner=scheduled=0;plock=0;
}
static void manual_run(void){assert(p1464_state==3);p1464_state=0;p1465_probe_requests++;p1464_kick();assert(scheduled==1);p1464_capture_worker(NULL,NULL);}
int main(void){
 reset();p1464_kick();p1464_kick();assert(scheduled==0&&reads==0&&p1464_choose_profile()==12);
 manual_run();
 assert(p1464_state==2&&p1465_cleanup_ok&&p1465_vendor_qualified&&!p1465_direct_disabled&&p146_ready==3&&p1464_choose_profile()==15&&p1464_candidates==8&&p1464_pairs==4&&reads==8&&p1464_trace_count==8);
 assert(p1464_traces[0].reg==4&&p1464_traces[0].n==2&&p1464_traces[0].word[0]==0x1600031c&&p1464_traces[0].word[1]==0x00430491&&p1464_traces[0].irq==0x01100000);
 assert(p1464_traces[4].reg==0xca&&p1464_traces[4].n==10&&p146_restore_gamma[0]==1);
 assert(!gate&&!held&&!keys_open&&!owner&&key_opens==1&&key_closes==1&&origins==7);
 panel_level=71;assert(p1464_choose_profile()==13);live[3]++;assert(p1464_choose_profile()==12);panel_level=70;assert(p1464_choose_profile()==14);
 reset();p1469_restore=p1469_selected=P1469_CAPTURED_SETBL;manual_run();
 assert(p1465_vendor_qualified&&p1469_capture_ok&&p146_base.bl_valid==P1469_BL_ALL);
 assert(p146_ready==(P146_FFC|P146_CA|P146_BL)&&p1464_choose_profile()==31);
 assert(p1464_candidates==28&&p1464_pairs==14&&reads==28&&origins==27&&gpara_off==0);
 assert(p146_base.b5[0]==0x19&&p146_base.b5[2]==0x22&&p146_base.elvss_t==0x0c);
 assert(p146_base.f4[0]==0xeb&&p146_base.f4[1]==0x17&&p146_base.acl_dim==0x20&&p146_base.irc_on==0x15);
 assert(p146_base.poc2[0]==0x0f&&p146_base.poc2[1]==0xff&&!gate&&!held&&!keys_open&&!owner);
 reset();fail_reg=0xc5;mode=ACK;manual_run();assert(p146_ready==2&&p1465_vendor_qualified&&p1464_choose_profile()==14&&!p146_rx_fenced&&!gate&&!owner);
 reset();fail_reg=REG_GAMMA;mode=ACK;manual_run();assert(p146_ready==1&&p1465_vendor_qualified&&p1464_choose_profile()==13&&!p146_rx_fenced&&!gate&&!owner);
 reset();fail_reg=REG_GAMMA;mode=MISMATCH;manual_run();assert(p146_ready==1&&p1464_mismatches==1&&p1465_vendor_qualified&&p1464_choose_profile()==13);
 reset();fail_reg=0xc5;mode=EMPTY;manual_run();assert(p146_rx_fenced&&!p1464_transport_bad&&!p1465_direct_disabled&&p146_ready==0&&!p1465_vendor_qualified&&p1464_choose_profile()==12&&reads==3&&key_closes==1&&!owner&&!gate);
 reset();fail_reg=REG_ID;mode=NO_IRQ;manual_run();assert(p146_rx_fenced&&!p1464_transport_bad&&!p1465_direct_disabled&&p1464_last_reason==12&&reads==1&&!key_opens&&!owner&&!gate);
 reset();fail_reg=REG_ID;mode=WRONG_ID;manual_run();assert(p1464_id_conflict&&reads==1&&!key_opens&&!owner&&!gate&&!p1465_direct_disabled&&p1464_choose_profile()==12);
 reset();fail_reg=0xc5;mode=ECC;manual_run();assert(p1464_state==4&&p1464_transport_bad&&p1465_direct_disabled&&!p144_ddic_fenced&&!p1277_panel_wake_uncertain&&!gate&&!held&&!owner&&!key_closes&&reads==3);
 reset();fail_reg=REG_ID;mode=LATE;manual_run();assert(!p1464_pairs&&p146_rx_fenced&&reads==1&&!gate&&!owner);
 reset();fail_reg=REG_ID;mode=VC_OTHER;manual_run();assert(!p1464_pairs&&p146_rx_fenced&&!p1464_transport_bad&&reads==1&&!owner&&!gate);
 reset();fail_reg=REG_ID;mode=DUPLICATE;manual_run();assert(!p1464_pairs&&p146_rx_fenced&&reads==1&&!gate);
 reset();fail_reg=REG_ID;mode=TRUNCATED;manual_run();assert(!p1464_pairs&&p146_rx_fenced&&reads==1&&!gate);
 reset();fail_reg=REG_ID;mode=OVERRUN;manual_run();assert(p1464_state==4&&p1464_transport_bad&&p1465_direct_disabled&&!gate&&!held&&!owner);
 reset();fail_reg=REG_ID;mode=CANCEL;manual_run();assert(reads==1&&!p1464_pairs&&!keys_open&&!gate&&!owner);
 reset();prepare_fail=true;p1464_state=0;p1464_capture_worker(NULL,NULL);assert(reads==0&&p1464_state==3&&!gate&&!owner);
 reset();sticky=true;manual_run();assert(p1464_transport_bad&&p1465_direct_disabled&&!gate&&!held&&!owner&&reads==0);
 reset();active=true;rn=1;reply[0]=8;manual_run();assert(!p1464_transport_bad&&p1465_vendor_qualified&&p1466_late_tail_n==1&&p1466_late_tail_word[0]==8&&reads==8&&!gate&&!owner);
 reset();active=true;rn=1;reply[0]=0x80808080;manual_run();assert(p1464_transport_bad&&p1465_direct_disabled&&!gate&&!owner&&reads==0&&p146_rx_stale==1&&p1466_late_tail_bad==1);
 reset();abort_ok=false;manual_run();assert(p1465_direct_disabled&&p1464_transport_bad&&!gate&&!held&&!owner&&!p144_ddic_fenced&&!p1277_panel_wake_uncertain);
 uint8_t out[3]={0xa5,0xa5,0xa5};uint32_t w[]={0x1600031c,0x00430491,0x00c0c002,8};
 assert(!p1464_parse_dcs(w,4,out,3)&&out[0]==0x91&&out[2]==0x43);
 w[2]=0x04840002;out[0]=0xa5;assert(p1464_parse_dcs(w,4,out,3)==1&&out[0]==0xa5);
 w[2]=8;w[3]=8;assert(p1464_parse_dcs(w,4,out,3)==4);
 puts("Rev1465 explicit-only vendor RX: default profile12/no auto BTA, safe awake cleanup, optional 13-15 qualification and unsafe diagnostic isolation PASS");
 return 0;
}
`;
fs.writeFileSync(process.argv[2],pre+trace+collect+rx+select+capture+worker+post);
