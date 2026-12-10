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
static uint8_t cc[4]={0,8,0,0},bc=0x82,op;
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
 if(r==0x0a){assert(n==4);memcpy(d,cc,4);}
 else {assert(r==OPCODE_READ&&n==2);reads++;d[0]=stale?0:op;d[1]=0xa0+op;}
 return 0;
}
`;
const mock=`
static unsigned drains,mode;
static bool p1553_irq_drain(bool force,uint8_t *irq){
 assert(force);++drains;memset(irq,0,3);
 if(mode==1)return true; // stale header, no completion
 if(mode==2 && drains==2){irq[1]=0x10;p1553_irq_block=1;return true;}
 if(mode==3 && drains==1){irq[0]=0x40;return true;}
 irq[0]=0x80;return true;
}
`;
const post=`
int main(void){
 p1556_probe_allowed=p1553_irq_identity=1;
 assert(p1557_cc_read(12)==-1 && writes==0);
 mode=3;assert(p1557_cc_read(11)==-2 && writes==0);
 mode=1;drains=0;assert(p1557_cc_read(11)==-7 && reads==0 && drains==11);
 mode=2;drains=0;assert(p1557_cc_read(13)==-4 && p1553_irq_block && reads==0);
 mode=0;drains=0;p1553_irq_block=0;stale=1;assert(p1557_cc_read(15)==-6 && reads==1);
 stale=0;drains=0;assert(p1557_cc_read(11)==0xab && drains==2);
 cc[0]=0x71;int w=writes;p1557_cc_controls(true,0x82);assert(writes==w);
 cc[0]=0;p1557_cc_controls(true,0x82);assert(writes==w+6);
 p1557_cc_controls(true,0x82);assert(writes==w+6);
 puts("PASS P1557 fresh APCmdRes, stale header rejection, concurrent fault and bounded read-only audit");
 return 0;
}
`;
fs.writeFileSync(process.argv[2],pre+mock+cut('static bool p1556_probe_tuple','static void p1556_cc_controls')+cut('static bool p1557_clean_latch','/* Retained result, including a bounded failed attempt')+post);
