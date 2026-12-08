/* Compile extracted real C functions on CI; source-only on Windows if no cc. */
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const r=p=>fs.readFileSync(path.resolve(__dirname,'../..',p),'utf8').replace(/\r\n/g,'\n');
const src=r('drivers/soc/exynos/hakios.exynos_acpm.c');
const trace=r('drivers/soc/exynos/hakios.p1540_disp_trace.h');
function part(a,b){const i=src.indexOf(a),j=src.indexOf(b,i);assert(i>=0&&j>i);return src.slice(i,j);}
const code=`#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#define __builtin_arm_dsb(x) ((void)(x))
#define HAKIOS_ACPM_CH_DVFS 0u
#define MBOX_INTCR1 0u
#define MBOX_INTSR1 4u
#define SEQ_SHIFT 16u
#define SEQ_MASK (63u<<SEQ_SHIFT)
static uint64_t now;
static uint64_t mach_absolute_time(void){return now;}
static uint64_t deadline_us(unsigned us){return now+us;}
static unsigned mbox,irq,inject,inject_next,inject_head;
static uint32_t ram[256];
struct channel {uint32_t out_rear,out_front,out_base,len,elem;};
static uint32_t srd(uint32_t o){return ram[o/4];}
static void swr(uint32_t o,uint32_t v){ram[o/4]=v;}
static uint32_t rd(unsigned base,unsigned reg){(void)base;(void)reg;return irq;}
static void wr(unsigned base,unsigned reg,unsigned val){
    (void)base;(void)reg;(void)val;irq=0;
    if(inject){
        uint32_t front=srd(4);
        swr(16+front*16,inject_head<<SEQ_SHIFT);
        swr(4,inject_next);inject=0;irq=1;
    }
}
`+part('static uint64_t p150_answers','static uint32_t p150_first_queue')+
part('static void\ndrain(struct channel','static bool\nacpm_setup')+
part('static void p150_retire_answer','static void p150_timeout_context')+
part('static bool\ntake_answer(struct channel','static int\nrequest_queue')+
trace+`
int main(void){
    struct channel c={0,4,16,15,16};uint32_t cmd[4]={0};
    swr(0,14);swr(4,14);irq=1;inject=1;inject_next=0;inject_head=56;
    assert(!take_answer(&c,0,56,cmd));
    assert(p150_arrivals==1&&p1540_arrival_pending&&p1540_arrival_matched==0);
    assert(take_answer(&c,0,56,cmd));
    assert(!p1540_arrival_pending&&p1540_arrival_matched==1&&p1540_arrival_unclassified==0);
    assert(srd(0)==srd(4)&&p150_answers==1&&p150_mismatch==0);
    irq=1;inject=1;inject_next=1;inject_head=57;
    assert(!take_answer(&c,0,57,cmd)&&p1540_arrival_pending);
    drain(&c,0);
    assert(!p1540_arrival_pending&&p1540_arrival_unclassified==1&&p150_stale_drained==1);
    irq=1;inject=1;inject_next=2;inject_head=59;
    assert(!take_answer(&c,0,58,cmd));
    assert(!p1540_arrival_pending&&p1540_arrival_unclassified==2);
    assert(!take_answer(&c,0,58,cmd)&&p150_mismatch==1);
    assert(p150_arrivals==p1540_arrival_matched+p1540_arrival_unclassified);
    assert(!p150_retry_ok&&!p150_retry_fail&&!p150_full);
    char out[300];now=1000;
    p1540_trace_publish(200020,P1540_WAIT_ACPM,0,0,0,0,0,0);
    assert(hakios_p1540_disp_trace(out,sizeof(out))&&strstr(out,"ticket=1 cmd=200020 phase=1"));
    assert(p1540_trace_budget(22000000u));
    now+=3000000;assert(!p1540_trace_budget(22000000u));
    p1540_trace_publish(0,P1540_DWELL_RELOCK,10,500,200000,0,0,0);
    assert(hakios_p1540_disp_trace(out,sizeof(out))&&strstr(out,"phase=9 samples=10 elapsed_ms=500"));
    now+=22000000;assert(hakios_p1540_disp_trace(out,sizeof(out))&&strstr(out,"expired=1"));
    p1540_trace_publish(0,P1540_TERMINAL,100,5000,200000,400000,0,1);
    assert(hakios_p1540_disp_trace(out,sizeof(out))&&strstr(out,"phase=12")&&strstr(out,"restored=400000")&&strstr(out,"expired=0"));
    __atomic_add_fetch(&p1540_trace_seq,1u,__ATOMIC_SEQ_CST);
    assert(!hakios_p1540_disp_trace(out,sizeof(out)));
    __atomic_add_fetch(&p1540_trace_seq,1u,__ATOMIC_SEQ_CST);
    p1540_trace_publish(134005,P1540_WAIT_ACPM,0,0,0,0,0,0);
    assert(hakios_p1540_disp_trace(out,sizeof(out))&&strstr(out,"ticket=2 cmd=134005 phase=1"));
    assert(!hakios_p1540_disp_trace(out,4));
    puts("PASS native P1540 actual retirement and lock-free trace/deadline fixture");return 0;
}
`;
assert(process.argv[2],'output C path required');fs.writeFileSync(process.argv[2],code);
