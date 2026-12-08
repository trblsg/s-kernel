// Compile the actual answer retirement and UFS ring functions with fake
// SRAM/firmware and clock/identity. No native device operations.
const fs=require('fs'),path=require('path'),assert=require('assert');
const read=f=>fs.readFileSync(path.join(__dirname,'../..',f),'utf8').replace(/\r\n/g,'\n');
function cut(s,a,b){const i=s.indexOf(a),j=s.indexOf(b,i+1);assert(i>=0&&j>i,a);return s.slice(i,j)}
assert(process.argv.length===4,'output ACPM C and UFS C');
const a=read('drivers/soc/exynos/hakios.exynos_acpm.c');
const pre=String.raw`
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#define __builtin_arm_dsb(x) ((void)(x))
#define SEQ_SHIFT 16
#define SEQ_MASK (0x3fu << SEQ_SHIFT)
#define HAKIOS_ACPM_CH_DVFS 0u
#define MBOX_INTSR1 0x28u
#define MBOX_INTCR1 0x20u
struct channel {uint32_t out_rear,out_front,out_base,len,elem;};
static uint32_t mem[128],irq,inject_slot,inject_front,inject_seq;
static uint32_t mbox,clears;
static bool inject;
static uint32_t srd(uint32_t off){
    uint32_t v=mem[off];
    if(inject && off==inject_slot){
        inject=false;mem[16+16*mem[2]]=inject_seq<<16;
        mem[16+16*mem[2]+4]=1234;mem[2]=inject_front;irq=1;
    }
    return v;
}
static void swr(uint32_t off,uint32_t v){mem[off]=v;}
static uint32_t rd(uint32_t base,uint32_t reg){(void)base;(void)reg;return irq;}
static void wr(uint32_t base,uint32_t reg,uint32_t v){(void)base;(void)reg;(void)v;clears++;irq=0;}
`;
const main=String.raw`
int main(void){
 struct channel c={1,2,16,3,16};uint32_t cmd[4]={0};
 mem[1]=0;mem[2]=1;mem[16]=7u<<16;irq=1;
 inject=true;inject_slot=16;inject_front=2;inject_seq=8;
 assert(!take_answer(&c,0,8,cmd));
 assert(mem[1]==1 && mem[2]==2 && p150_arrivals==1 && p150_mismatch==1);
 assert(p1537_arrival_seq==8 && p1537_arrival_rear==0 && p1537_arrival_front==1 && p1537_arrival_next==2 && !p1537_arrival_found && p1537_arrival_head==8);
 assert(!irq); /* polling indices still sees the new response */
 assert(take_answer(&c,0,8,cmd) && cmd[1]==1234 && mem[1]==2);
 mem[1]=2;mem[2]=0;mem[48]=9u<<16;irq=1;
 inject=true;inject_slot=48;inject_front=1;inject_seq=10;
 assert(!take_answer(&c,0,10,cmd) && mem[1]==0 && mem[2]==1);
 assert(take_answer(&c,0,10,cmd) && mem[1]==1);
 mem[2]=3;unsigned old=clears;assert(!take_answer(&c,0,10,cmd)&&clears==old);
 assert(p150_answers==2 && p150_mismatch==2 && p150_arrivals==2);
 /* Both legacy races scanned a nonempty snapshot with a mismatch.
  * Never classify these as the benign empty-snapshot P1540 case. */
 assert(!p1540_arrival_pending && p1540_arrival_matched==0 && p1540_arrival_unclassified==2);
 assert(!p150_retry_ok && !p150_retry_fail && !p150_full && !p150_stale_drained);
 puts("Rev15 actual ACPM queue snapshot and wrap race PASS");
}
`;
// Pull the production accounting declarations and helper together with
// take_answer, rather than keeping a stale shadow of ACPM state in the mock.
fs.writeFileSync(process.argv[2],pre+cut(a,'static uint64_t p150_answers','static uint32_t p150_first_queue')+cut(a,'static void p150_retire_answer','static void p150_timeout_context')+cut(a,'static bool\ntake_answer','static int\nrequest_queue')+main);
const u=read('drivers/storage/ufs/hakios.ufs.c');
const upre=String.raw`
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
#define P150_UFS_IDENTITY 1
static bool guarded=true;
bool hakios_p148_guarded_off(void){return guarded;}
static void hakios_p1273_identity(uint64_t *tid,uint64_t *task,uint32_t *pid){*tid=12;*task=34;*pid=30;}
static void nufs_say(const char *fmt,...){(void)fmt;}
`;
const umain=String.raw`
static unsigned names;
static void owner(uint32_t p,uint64_t t){assert(p==30 && t==34);names++;}
int main(void){
 uint64_t g=p150_ufs_begin(1,24,8192,100);
 assert(g && hakios_p150_ufs_generation()==1);
 p150_ufs_end(g,200,0);assert(hakios_p150_ufs_generation()==2);
 hakios_p150_ufs_report(1,150,owner);assert(names==1 && p150_ufs_matches==1);
 hakios_p150_ufs_report(1,99,owner);hakios_p150_ufs_report(1,201,owner);assert(names==1);
 uint64_t g2=p150_ufs_begin(1,24,4096,300);assert(g2);
 hakios_p150_ufs_report(1,350,owner);assert(names==1);
 p150_ufs_end(g2,400,0);
 hakios_p150_ufs_report(1,350,owner);assert(names==2);
 guarded=false;uint64_t old=hakios_p150_ufs_generation();
 assert(!p150_ufs_begin(0,24,4096,500));p150_ufs_end(0,600,0);
 assert(hakios_p150_ufs_generation()==old+2);
 guarded=true;
 unsigned slot=(unsigned)((p150_ufs_next+1)%P150_UFS_ROWS);
 p150_ufs_rows[slot].lock=1;assert(!p150_ufs_begin(1,24,4096,700));p150_ufs_rows[slot].lock=0;
 assert(p150_ufs_drops==1);
 puts("Rev15 actual UFS bounded overlap ring PASS");
}
`;
fs.writeFileSync(process.argv[3],upre+cut(u,'#define P150_UFS_ROWS','bool hakios_p12713_ufs_untracked(void);')+umain);
console.log('Rev15 native-source portable fixtures generated; compile/run required');
