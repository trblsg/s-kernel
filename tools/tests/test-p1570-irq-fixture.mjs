import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const dir=path.join(root,'drivers/power/max77705').replaceAll('\\','/');
const src=fs.readFileSync(path.join(dir,'hakios.max77705.c'),'utf8').replace(/\r\n/g,'\n');
const a=src.indexOf('static uint64_t p1570_hard_gen;'),b=src.indexOf('/* First twelve observations',a);
const c=src.indexOf('static bool p1553_irq_drain(bool force,uint8_t *latch){'),d=src.indexOf('static void p1553_irq_observe',c);
assert(a>=0&&b>a&&c>b&&d>c);
fs.writeFileSync(process.argv[2],`
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "${dir}/hakios.p1549_policy.h"
#include "${dir}/hakios.p1553_lifecycle.h"
#define MUIC 0x25
#define say(...) ((void)printf(__VA_ARGS__))
static unsigned p1553_irq_enable=1,p1553_irq_identity,p1553_irq_block,p1552_watch_cc=1;
static uint64_t p1553_irq_word,p1553_irq_at,p1553_irq_events,now=1000000000ull;
static uint8_t irqs[3],status[3]={0x2f,5,0x82},ccpd[4]={0,8,0,7};
static bool fail;
static uint64_t mach_absolute_time(void){return now;}
static void absolutetime_to_nanoseconds(uint64_t v,uint64_t *out){*out=v;}
static unsigned hakios_p1554_requested(void){return 0;}
static unsigned hakios_p1555_requested(void){return 1;}
static unsigned hakios_p1568_requested(void){return 1;}
static void p1554_irq_save(bool ok,bool v,bool b,const uint8_t *i,const uint8_t *a,const uint8_t *c){(void)ok;(void)v;(void)b;(void)i;(void)a;(void)c;}
static unsigned locked_read(uint8_t addr,uint8_t reg,uint8_t *out,size_t n){
 assert(addr==MUIC);if(fail)return 1;
 if(reg==0){assert(n==2);out[0]=0x13;out[1]=0x32;}
 else if(reg==2){assert(n==3);memcpy(out,irqs,n);memset(irqs,0,n);}
 else if(reg==6){assert(n==3);memcpy(out,status,n);}
 else{assert(reg==10&&n==4);memcpy(out,ccpd,n);}
 return 0;
}
`+src.slice(a,b)+src.slice(c,d)+`
static void hard(void){irqs[0]=4;irqs[2]=0x80;ccpd[0]=0x71;ccpd[2]=0x19;}
int main(int argc,char **argv){
 unsigned mode=argc>1?(unsigned)atoi(argv[1]):0;
 if(mode==5){
  irqs[0]=0x84;irqs[1]=0x51;assert(p1553_irq_drain(true,NULL));
  assert(p1553_irq_block&&!p1570_hard_generation());
  irqs[0]=4;irqs[1]=0x0d;irqs[2]=0x20;ccpd[0]=0x71;
  assert(p1553_irq_drain(true,NULL));hard();
  assert(p1553_irq_drain(true,NULL));assert(p1553_irq_block&&!p1570_hard_generation());
  puts("PASS P1571 initial 51 quarantine retained");return 0;
 }
 if(mode!=1){  irqs[0]=0x40;assert(p1553_irq_drain(true,NULL));assert(!p1553_irq_block&&!p1570_hard_generation());
  irqs[0]=4;irqs[1]=0x0d;irqs[2]=0x20;ccpd[0]=0x71;
  assert(p1553_irq_drain(true,NULL));assert(!p1553_irq_block&&!p1570_hard_generation());
 }
 hard();
 if(mode==2)ccpd[1]=0x0a;
 if(mode==3)ccpd[3]=0x17;
 if(mode==4)p1553_irq_block=1;
 assert(p1553_irq_drain(true,NULL));
 assert(p1553_irq_block);
 if(mode){assert(!p1570_hard_generation());puts("PASS refused hard witness");return 0;}
 uint64_t gen=p1570_hard_generation();assert(gen&&gen==(p1553_irq_word>>25));
 now+=1500000001ull;assert(!p1570_hard_generation());
 assert(p1553_irq_drain(true,NULL));assert(p1570_hard_generation()==gen);
 irqs[0]=0x80;assert(p1553_irq_drain(true,NULL));assert(p1570_hard_generation()==gen);
 fail=true;assert(!p1553_irq_drain(true,NULL));assert(!p1570_hard_generation());
 fail=false;hard();assert(p1553_irq_drain(true,NULL));assert(!p1570_hard_generation()&&p1553_irq_block);
 puts("PASS actual IRQ owner: exact baseline, freshness, non-event, failed drain and no rearm");
 return 0;
}
`);
