import fs from 'node:fs';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
import assert from 'node:assert/strict';
const base=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const s=fs.readFileSync(path.join(base,'drivers/power/max77705/hakios.max77705.c'),'utf8').replace(/\r\n/g,'\n');
const cut=(a,b)=>{const i=s.indexOf(a),j=s.indexOf(b,i);assert(i>=0&&j>i);return s.slice(i,j)};
const pre=`
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define MUIC 0x25
#define MUIC_BC_STATUS 8
#define OPCODE_CTRL1_R 5
#define OPCODE_WRITE 0x21
#define OPCODE_WRITE_END 0x41
#define OPCODE_READ 0x51
#define NSEC_PER_MSEC 1000000
#define say(...) printf(__VA_ARGS__)
static int bus, bus_lock, held, writes, requests, reads, stale;
static unsigned p1556_probe_allowed,p1553_irq_identity,p1553_irq_block;
static uint8_t cc[4]={0,8,0,7},bc=0x82,op;
static unsigned p1554_irq_ready[16],p1554_irq_count;
struct p1554_irq_row {uint64_t at;unsigned seq,reason,baseline,valid,latch_ok,water;uint8_t irq[3],a[3],cc[4];};
static struct p1554_irq_row p1554_irq_rows[16];
static uint64_t p1557_cc_result;
static uint8_t status[3]={0x2f,5,0x82};
static int hottest=68000;
static unsigned ready=1,thermal_state,profile61,profile62,profile64;
static unsigned hakios_p1564_requested(void){return profile64;}
static unsigned hakios_p1562_requested(void){return profile62;}
static unsigned hakios_p1561_requested(void){return profile61;}
static int hakios_thermal_max_mc(void){return hottest;}
static unsigned hakios_p152_ready(void){return ready;}
static unsigned hakios_p152_state(void){return thermal_state;}
static void lck_mtx_lock(int x){(void)x;assert(!held);held=1;}
static void lck_mtx_unlock(int x){(void)x;assert(held);held=0;}
static uint32_t hakios_hsi2c_message(int *b,int a,bool r,uint8_t *d,int n,bool stop){
 (void)b;assert(held&&a==MUIC&&!r&&n==2&&stop);writes++;
 if(d[0]==OPCODE_WRITE){assert(d[1]==5||d[1]==11||d[1]==13||d[1]==15);op=d[1];requests++;}
 else assert(d[0]==OPCODE_WRITE_END&&d[1]==0);
 return 0;
}
static void delay_for_interval(int a,int b){assert(a==10&&b==NSEC_PER_MSEC);}
static int read8(int a,int r,uint8_t *v){assert(a==MUIC&&r==MUIC_BC_STATUS);*v=bc;return 0;}
static int locked_read(int a,int r,uint8_t *d,unsigned n){
 assert(a==MUIC&&!held);
 if(r==0){assert(n==2);d[0]=0x13;d[1]=0x32;}
 else if(r==0x0a){assert(n==4);memcpy(d,cc,4);}
 else if(r==0x06){assert(n==3);memcpy(d,status,3);}
 else {assert(r==OPCODE_READ&&n==2);reads++;d[0]=stale?0:op;d[1]=0xa0+op;}
 return 0;
}
`;
const mock=`
static unsigned drains,mode;
static bool p1553_irq_drain(bool force,uint8_t *irq){
 assert(force);++drains;memset(irq,0,3);
 if(mode>=5){
  if(drains%2u)return true;
  if(mode==7){irq[0]=0x04;}else if(mode==8){irq[0]=0xc4;}else if(mode==9){irq[0]=0x84;irq[2]=0x80;}else irq[0]=mode==6?0x80:0x84;
  if(irq[0]==0x80)return true;
  unsigned n=++p1554_irq_count;
  assert(n<=12);p1554_irq_ready[n-1]=1;
  struct p1554_irq_row *r=&p1554_irq_rows[n-1];
  *r=(struct p1554_irq_row){.seq=n,.baseline=1,.valid=1,.latch_ok=1,.a={0x2f,5,0x82},.cc={0,8,0,7}};
  memcpy(r->irq,irq,3);
  if(mode==10)r->valid=0;
  if(mode==11)cc[0]=0x71;
  if(mode==12)r->reason=4;
  if(mode==13)p1553_irq_block=1;
  if(mode==14)p1554_irq_count++;
  if(mode==15)p1556_probe_allowed=0;
  return true;
 }
 if(mode==1)return true;
 if(mode==2 && drains==2){irq[1]=0x10;p1554_irq_count++;return true;}
 if(mode==3 && drains==1){irq[0]=0x40;p1554_irq_count++;return true;}
 if(mode==4 && drains==2){p1554_irq_count++;return false;}
 irq[0]=0x80;return true;
}
`;
const post=`
static void initial(void){
 p1556_probe_allowed=2;p1553_irq_identity=p1553_irq_block=1;
 p1554_irq_ready[0]=1;p1554_irq_count=1;
 p1554_irq_rows[0]=(struct p1554_irq_row){.seq=1,.reason=8,.valid=1,.latch_ok=1,.water=1,.irq={0x84,0x51,0},.a={0x2f,5,0x82},.cc={0,8,0,7}};
 drains=0;mode=0;cc[0]=0;cc[1]=8;cc[2]=0;cc[3]=7;
}
static void txn_init(unsigned m){
 initial();p1556_probe_allowed=3;p1553_irq_block=0;
 p1554_irq_rows[0].reason=0;p1554_irq_rows[0].water=0;p1554_irq_rows[0].irq[1]=0;
 mode=m;assert(p1559_history_ok());
}
int main(int argc,char **argv){
 (void)argv;
 unsigned cursor;
 if(argc>1){
  txn_init(5);profile61=profile62=profile64=1;
  p1558_cc_controls(true,0x82);
  assert(requests==4 && writes==8 && p1554_irq_count==5 && !p1553_irq_block);
  assert((p1557_cc_result>>48)==1 && (uint16_t)p1557_cc_result==0xab && (uint16_t)(p1557_cc_result>>16)==0xad && (uint16_t)(p1557_cc_result>>32)==0xaf);
  assert(p1564_ctrl1_result==(0x10000u|0xa5));
  p1558_cc_controls(true,0x82);assert(requests==4);
  puts("PASS P1564 actual post-audit CONTROL1 transaction and no retry");return 0;
 }
 txn_init(5);cursor=1;
 assert(p1561_cc_read(11,&cursor,3)==0xab && cursor==2);
 assert(p1561_cc_read(13,&cursor,3)==0xad && cursor==3);
 assert(p1561_cc_read(15,&cursor,3)==0xaf && cursor==4 && !p1553_irq_block);
 txn_init(6);cursor=1;assert(p1561_cc_read(11,&cursor,3)==0xab && cursor==1);
 for(unsigned m=7;m<=15;m++){txn_init(m);cursor=1;int prior=reads;
 assert(p1561_cc_read(11,&cursor,3)==-4 && cursor==1 && reads==prior);}
 txn_init(1);cursor=1;assert(p1561_cc_read(11,&cursor,3)==-7);
 txn_init(5);cursor=1;stale=1;assert(p1561_cc_read(11,&cursor,3)==-6);stale=0;
 txn_init(5);cursor=1;hottest=70000;assert(p1561_cc_read(11,&cursor,3)==-2);hottest=68000;
 profile62=1;
 initial();mode=5;cursor=1;assert(p1558_history_ok());
 assert(p1561_cc_read(11,&cursor,2)==0xab && cursor==2);
 assert(p1561_cc_read(13,&cursor,2)==0xad && cursor==3);
 assert(p1561_cc_read(15,&cursor,2)==0xaf && cursor==4 && p1553_irq_block);
 initial();mode=6;cursor=1;assert(p1561_cc_read(11,&cursor,2)==0xab && cursor==1 && p1553_irq_block);
 for(unsigned m=7;m<=15;m++){if(m==13)continue;initial();mode=m;cursor=1;assert(p1561_cc_read(11,&cursor,2)==-4 && cursor==1);}
 initial();mode=5;cursor=1;p1553_irq_block=0;assert(p1561_cc_read(11,&cursor,2)==-2);
 initial();mode=5;cursor=1;profile62=0;assert(p1561_cc_read(11,&cursor,2)==-2);
 txn_init(5);cursor=1;profile64=1;p1557_cc_result=0;
 int w64=writes;assert(p1561_cc_read(5,&cursor,3)==-1 && writes==w64);
 assert(p1561_cc_read(11,&cursor,3)==0xab && p1561_cc_read(13,&cursor,3)==0xad && p1561_cc_read(15,&cursor,3)==0xaf && cursor==4);
 p1557_cc_result=(1ull<<48)|0xabull|(0xadull<<16)|(0xafull<<32);
 assert(!p1564_ctrl1_admit(3,3) && !p1564_ctrl1_admit(4,2));
 profile64=0;assert(!p1564_ctrl1_admit(4,3));profile64=1;
 assert(p1564_ctrl1_admit(4,3));hottest=70000;w64=writes;
 assert(p1561_cc_read(5,&cursor,3)==-2 && writes==w64);hottest=68000;
 assert(p1561_cc_read(5,&cursor,3)==0xa5 && cursor==5 && !p1553_irq_block);
 p1564_ctrl1_result=0x100a5u;assert(!p1564_ctrl1_admit(4,3));
 profile64=0;p1564_ctrl1_result=0;p1557_cc_result=0;
 writes=requests=reads=0;
 puts("PASS P1564 strict read-only CONTROL1 admission and thermal refusal");
 puts("PASS P1562 read-only quarantine cursor and block preservation");
 puts("PASS P1561 exact fresh 84/80 completion and retained cursor; invalid events, stale reply and timeout denied");
 initial();p1556_probe_allowed=3;p1553_irq_block=0;p1554_irq_rows[0].reason=0;p1554_irq_rows[0].water=0;p1554_irq_rows[0].irq[1]=0x40;
 assert(p1558_probe_tuple());
 hottest=70000;assert(!p1558_probe_tuple());hottest=68000;
 ready=0;assert(!p1558_probe_tuple());ready=1;
 thermal_state=1;assert(!p1558_probe_tuple());thermal_state=0;
 p1553_irq_block=1;assert(!p1558_probe_tuple());p1553_irq_block=0;
 p1554_irq_count=2;assert(!p1558_probe_tuple());p1554_irq_count=1;
 assert(p1558_probe_tuple());
 p1554_irq_rows[0].irq[1]=0;assert(p1558_probe_tuple());
 p1554_irq_rows[0].irq[1]=0x51;assert(!p1558_probe_tuple());
 p1554_irq_rows[0].irq[1]=0x20;assert(!p1558_probe_tuple());
 p1554_irq_rows[0].irq[1]=0;p1554_irq_rows[0].irq[2]=0x80;assert(!p1558_probe_tuple());
 p1554_irq_rows[0].irq[2]=0;p1554_irq_rows[0].reason=4;assert(!p1558_probe_tuple());
 p1554_irq_rows[0].reason=0;p1554_irq_rows[0].valid=0;assert(!p1558_probe_tuple());
 p1554_irq_rows[0].valid=1;assert(p1558_probe_tuple());
 assert(p1558_cc_read(11)==0xab && !p1553_irq_block && p1554_irq_count==1);
 p1554_irq_rows[0].irq[1]=0x40;assert(p1558_cc_read(13)==0xad);
 p1554_irq_rows[0].irq[1]=0x51;int before_fault=writes;
 assert(p1558_cc_read(15)==-2 && writes==before_fault);
 writes=requests=reads=0;
 puts("PASS P1560 initial nonfault CC subset, fresh completion, temperature and history gates");
 initial();assert(p1558_probe_tuple() && !p1556_probe_tuple());
 assert(p1558_cc_read(12)==-1 && writes==0);
 p1554_irq_rows[0].water=2;assert(!p1558_probe_tuple());initial();
 p1554_irq_rows[0].irq[1]=0xb1;assert(!p1558_probe_tuple());initial();
 cc[1]=0xa;assert(!p1558_probe_tuple());initial();
 cc[0]=0x71;assert(!p1558_probe_tuple());initial();
 mode=1;assert(p1558_cc_read(11)==-7 && reads==0 && drains==11);initial();
 mode=2;assert(p1558_cc_read(13)==-4 && !p1558_probe_tuple() && p1553_irq_block);initial();
 mode=3;assert(p1558_cc_read(13)==-2 && !p1558_probe_tuple());initial();
 mode=4;assert(p1558_cc_read(13)==-4 && !p1558_probe_tuple());initial();
 stale=1;assert(p1558_cc_read(15)==-6);stale=0;initial();
 assert(p1558_cc_read(11)==0xab && p1553_irq_block);
 int w=writes;p1556_probe_allowed=0;p1558_cc_controls(true,0x82);assert(writes==w && p1558_audit_reason==2);
 initial();p1558_cc_controls(true,0x82);assert(writes==w+6 && p1553_irq_block && (p1557_cc_result>>48)==1);
 p1558_cc_controls(true,0x82);assert(writes==w+6);
 puts("PASS P1558 exact initial latch diagnostic only, fresh completion, faults and retained quarantine");
 return 0;
}
`;
fs.writeFileSync(process.argv[2],pre+mock+cut('static bool p1556_probe_tuple','static void p1556_cc_controls')+cut('static unsigned p1558_audit_reason;','static int p1558_cc_reason')+post);
