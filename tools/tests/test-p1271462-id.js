const fs=require('fs'),path=require('path'),assert=require('assert');
const src=fs.readFileSync(path.join(__dirname,'../../drivers/display/panel/hakios.s6e3ha8.c'),'utf8');
const a=src.indexOf('struct p1462_id_trace {'),b=src.indexOf('/* a read, tried three times',a);
assert(a>=0&&b>a&&process.argv.length===3);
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
#define REG_ID 4
#define MAX_RETURN 0x37
#define DCS_READ 0x06
#define PKTHDR_BTA (1u<<24)
#define RX_ACK_ERROR 2
#define RX_EOT 8
#define RX_DCS_SHORT_1 0x21
#define RX_DCS_SHORT_2 0x22
#define RX_GEN_SHORT_1 0x11
#define RX_GEN_SHORT_2 0x12
#define RX_DCS_LONG 0x1c
#define RX_GEN_LONG 0x1a
#define RX_ERRORS 0x3f3f
static bool p1461_id_verified,p146_rx_fenced;
static uint32_t p1461_id_attempts,p1461_id_reason,p1461_rx_pre,p1461_rx_first,p146_rx_irq,read_failures;
static uint32_t fifo[128],reply[128],n,pos,rn,packets,irq0,irq1;
static uint64_t now,late_at;
static uint32_t late_word;
static bool fail_send,retry_good,late_pending;
static void say(const char *fmt,...){(void)fmt;}
static uint64_t mach_absolute_time(void){return ++now;}
static uint64_t deadline_us(uint64_t us){return now+us;}
static void IOSleep(unsigned ms){now+=(uint64_t)ms*1000;}
static uint32_t rd(uint32_t off){
 bool late=late_pending&&now>=late_at;
 if(off==DSIM_FIFOCTRL)return 0x4507|((pos==n&&!late)?EMPTY_RX:0);
 if(off==DSIM_RXFIFO){
   if(pos<n)return fifo[pos++];
   assert(late);late_pending=false;return late_word;
 }
 assert(off==DSIM_INTSRC);return packets>=2?(pos==0?irq0:irq1):0x1000000;
}
static void wr(uint32_t off,uint32_t v){assert(off==DSIM_INTSRC&&v==(RX_DATA_DONE|BTA_TIMEOUT|LPRX_TIMEOUT));}
static bool dsim_packet(uint32_t hdr,const uint8_t *buf,uint32_t len){
 assert(!buf&&!len);packets++;if(fail_send)return false;
 if((hdr&255)==MAX_RETURN){assert((hdr>>8)==3);return true;}
 assert((hdr&255)==DCS_READ&&((hdr>>8)&255)==4&&(hdr&PKTHDR_BTA));
 n=rn;pos=0;memcpy(fifo,reply,n*4);
 if(retry_good && packets==4){fifo[2]=8;}
 return true;
}
`;
const post=String.raw`
static void reset(void){
 p1461_id_verified=p146_rx_fenced=false;p1461_id_attempts=p1461_id_reason=p1461_rx_pre=p1461_rx_first=p146_rx_irq=read_failures=0;
 p1462_id_count=p1462_id_source=0;p1462_boot_calibration_skipped=true;memset(p1462_id_trace,0,sizeof(p1462_id_trace));
 n=pos=packets=now=0;rn=3;reply[0]=0x1600031c;reply[1]=0x00430491;reply[2]=8;
 irq0=0x01100000;irq1=0x03140000;fail_send=retry_good=late_pending=false;late_at=0;late_word=0;
}
int main(void){
 uint8_t id[3]={0};
 reset();assert(p1466_late_tail_n==0&&p1466_late_tail_bad==0&&p1466_late_tail_word[0]==0);assert(p1462_boot_calibration_skipped&&p1462_boot_read_id(id)&&id[0]==0x91&&id[2]==0x43&&p1462_id_source==1&&p1462_id_count==1&&!p1461_id_verified&&!p146_rx_fenced);
 assert(p1462_id_trace[0].first_irq==0x01100000&&p1462_id_trace[0].final_irq==0x03140000&&p1462_id_trace[0].n==3);
 reset();rn=2;late_pending=true;late_word=8;late_at=500;assert(p1462_boot_read_id(id)&&p1462_id_trace[0].n==2&&p1462_id_trace[0].tail_n==1&&p1462_id_trace[0].tail_word[0]==8&&!p1462_id_trace[0].tail_bad&&p1466_boot_tail_armed);
 reset();rn=2;late_pending=true;late_word=0x12345678;late_at=500;assert(p1462_boot_read_id(id)&&p1462_id_trace[0].tail_n==1&&p1462_id_trace[0].tail_bad&&!p146_rx_fenced);
 reset();reply[2]=0x00c0c002;assert(p1462_boot_read_id(id)); /* Samsung masked non-error ACK */
 reset();irq1=irq0;assert(p1462_boot_read_id(id)); /* Rev145 does not require DONE */
 reset();reply[2]=0x04840002;retry_good=true;assert(p1462_boot_read_id(id)&&p1462_id_count==2&&p1462_id_trace[0].reason==3&&p1462_id_trace[1].reason==0);
 reset();reply[2]=0x04840002;assert(!p1462_boot_read_id(id)&&p1462_id_count==3&&p146_rx_fenced);
 reset();reply[1]=0x00332211;assert(!p1462_boot_read_id(id)&&p1462_id_trace[2].reason==10);
 reset();rn=4;reply[2]=0x1600031c;reply[3]=0x00440491;assert(!p1462_boot_read_id(id)&&p1462_id_trace[0].reason==8);
 reset();rn=1;assert(!p1462_boot_read_id(id)&&p1462_id_trace[0].reason==4);
 reset();rn=0;assert(!p1462_boot_read_id(id)&&p1462_id_trace[0].reason==6);
 reset();n=65;assert(!p1462_boot_read_id(id)&&p1462_id_count==1&&p1462_id_trace[0].reason==1&&packets==0);
 reset();fail_send=true;assert(!p1462_boot_read_id(id)&&p1462_id_count==1&&p1462_id_trace[0].reason==2);
 puts("Rev1466 legacy ID: known ID plus bounded late-tail drain/retention, retries and malformed/overflow cases PASS (synthetic payload)");
 return 0;
}
`;
fs.writeFileSync(process.argv[2],pre+src.slice(a,b)+post);
