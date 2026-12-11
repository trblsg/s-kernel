const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const base=path.resolve(__dirname,'../..'),r=p=>fs.readFileSync(path.join(base,p),'utf8').replace(/\r\n/g,'\n');
const floor=r('drivers/power/exynos/hakios.p1533_floor.h'),x=r('xnu/files/hakios_p125_impl.h');
const cut=(s,a,b)=>{let i=s.indexOf(a),j=s.indexOf(b,i);assert(i>=0&&j>i);return s.slice(i,j)};
const pre=`
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <assert.h>
#include <string.h>
#define say(...) ((void)0)
static unsigned p1533_phase,p1533_cancel,p1533_overlap,p1533_transition,p1533_io_abort,p1533_dvfs_error;
static uint64_t p1533_ufs_last;
static unsigned p1533_ufs_refs,p1534_io_ready,p1534_io_errors;
static int p1534_io_error;
static uint64_t p1535_rate_epoch,p1535_sample_epoch,p1535_sample_at;
static uint32_t p1535_sample_seq;
static unsigned p1536_long;
static uint64_t time_now;
static unsigned guard,physical=1053;
static struct {unsigned cur;} clusters[1];
static bool storage_ok=true,demand_profile;
static bool hakios_p1554_requested(void){return demand_profile;}
static bool hakios_p1563_requested(void){return false;}
static bool hakios_p1556_requested(void){return false;}
static unsigned p1533_guard(unsigned mode,uint64_t now,bool start){(void)mode;(void)now;(void)start;return guard;}
static uint64_t p1274_ticks_ms(uint64_t n){return n;}
static uint64_t mach_absolute_time(void){return time_now;}
static unsigned measure_mhz(void *c){(void)c;return physical;}
static bool p1273_rate_matches(uint32_t m,uint32_t k){return (uint64_t)m*100000>=97ULL*k&&(uint64_t)m*100000<=103ULL*k;}
static unsigned s9_p124_floor_request(unsigned mode){return mode==1?949000:832000;}
static int hakios_exynos_tmu_zone_mc(unsigned i){return 64000+(int)i;}
static bool hakios_p124_ufs_safe(void){return storage_ok;}
#define P1523_CPU_SLOTS 128u
struct p1523_cpu_row {uint64_t tid,task,ticks;uint32_t pid;};
struct p1523_cpu_bank {uint32_t seq,gen;uint64_t dropped,total;struct p1523_cpu_row rows[P1523_CPU_SLOTS];};
struct mock_task {uint64_t task_uniqueid;unsigned pid;};
typedef struct mock_task *task_t;
static struct mock_task kt;
static task_t kernel_task=&kt;
static unsigned task_pid(task_t t){return t->pid;}
`;
const post=`
static void step(uint64_t now){time_now=now;p1533_tick(now);}
static void reset(unsigned mode){
    demand_profile=false;p1554_demand_retries=0;
    p1533_phase=1;p1533_mode=mode;p1533_seq++;p1533_queue_until=9000;
    p1545_floor_profile=p1544_floor_quiet=p1542_floor_delay_ms=0;
    p1545_witnesses=p1545_noentries=p1545_admit_mask=p1545_admit_last=p1545_checks=p1545_expired=p1545_noentry_mhz=p1545_pre_seq=p1545_pre_checks=p1545_pre_mask=p1545_witness_rejects=0;
    p1545_last_check=p1545_max_gap=p1545_max_flush_age=p1545_last_io_age=p1545_last_witness=p1545_pre_at=0;p1533_begin=0;
    p1533_cancel=p1533_overlap=p1533_transition=p1533_io_abort=p1533_dvfs_error=0;
    p1533_reason=p1533_samples=p1533_stock_mhz=p1533_low_mhz=p1533_restore_mhz=p1533_restore_khz=0;
    p1533_low_ticks=0;p1533_used|=1u<<mode;p1533_ufs_last=0;
    p1534_attempts[mode]=1;p1534_flush_at=999;p1534_restore_at=p1534_low_begin=p1534_low_total=0;
    p1540_restore_enter=p1540_restore_ack=0;
    p1533_ufs_refs=p1534_io_ready=p1534_io_errors=0;p1534_io_error=0;
    p1535_sample_seq=0;p1535_sample_epoch=p1535_sample_at=0;p1535_rate_epoch=2;
    clusters[0].cur=1053000;physical=1053;guard=0;p1536_long=0;p1537_used=p1537_active=p1538_adaptive_long=p1538_adaptive_quiet=0;p1537_until=p1537_ack_ticks=0;
}
int main(void){
    reset(1);p1545_floor_profile=1;p1537_active=1;p1537_until=180000;p1542_floor_delay_ms=100;
    p1534_flush_at=1000;p1533_ufs_last=1050;
    step(1100);assert(p1533_phase==1&&(p1545_admit_mask&8192));
    step(1349);assert(p1533_phase==1);step(1350);assert(p1533_phase==2);
    reset(1);p1545_floor_profile=1;p1537_active=1;p1537_until=180000;p1542_floor_delay_ms=100;p1534_flush_at=1000;
    guard=4;step(1300);assert(p1533_phase==1&&(p1545_admit_mask&4));guard=0;
    step(1800);assert(p1533_phase==1&&p1545_expired);
    step(9000);assert(p1533_phase==5&&p1533_reason==256&&p1545_no_entry(1,5)&&p1545_noentry_mhz==1053);
    assert(p1545_retry_noentry(1,5));p1533_transition=1;assert(!p1545_retry_noentry(1,5));
    reset(1);p1544_floor_quiet=1;p1542_floor_delay_ms=500;
    p1534_flush_at=1000;p1533_ufs_last=1300;
    step(1499);assert(p1533_phase==1);step(1599);assert(p1533_phase==1);
    step(1600);assert(p1533_phase==2);
    reset(1);p1544_floor_quiet=1;p1542_floor_delay_ms=500;
    p1534_flush_at=1000;p1533_ufs_last=1600;step(1900);assert(p1533_phase==1);
    reset(1);p1534_flush_at=0;step(1000);assert(p1533_phase==1);
    p1534_flush_at=100;step(1000);assert(p1533_phase==1);
    p1534_flush_at=999;step(1000);assert(p1533_phase==2 && p1533_stock_mhz==1053 && p1533_floor(1000)==949000);
    clusters[0].cur=949000;physical=949;p1534_rate_observe(1100,949000);
    step(1400);step(1800);step(2200);step(2600);
    assert(p1533_samples==4&&p1533_low_ticks==1600);
    assert(p1535_sample_seq==p1533_seq && p1535_sample_epoch==2 && p1535_sample_at==2600);
    step(3500);assert(p1533_phase==3&&p1533_floor(3500)==0);
    clusters[0].cur=1053000;physical=1053;p1540_rate_ack_observe(3550,1053000);p1534_rate_observe(3550,1053000);step(3600);
    assert(p1540_restore_enter==3500 && p1540_restore_ack==3550 && p1534_restore_at==3600);
    assert(p1533_phase==4&&p1533_pass949&&p1533_restore_khz==1053000);
    assert(p1534_low_total==2450 && !p1534_retry_ok(1,4));
    reset(1);p1536_long=1;step(1000);assert(p1533_until==4500);
    clusters[0].cur=949000;physical=949;p1534_rate_observe(1100,949000);
    step(1400);step(1800);step(2200);step(2600);step(3000);step(3400);step(3800);step(4200);
    assert(p1533_phase==2 && p1533_samples==8);step(4500);assert(p1533_phase==3);
    clusters[0].cur=1053000;physical=1053;step(4600);assert(p1533_phase==4);
    reset(1);p1537_used=p1537_active=1;p1537_until=9000;
    assert(p1537_used==1 && p1537_attempt_limit(1)==6 && p1537_attempt_limit(2)==3);
    step(1000);clusters[0].cur=949000;physical=949;p1534_rate_observe(1100,949000);
    guard=128;p1533_io_abort=1;p1533_overlap=1;step(1400);
    clusters[0].cur=1053000;physical=1053;step(1500);
    assert(p1533_phase==5 && p1537_ack_ticks==400);
    p1534_io_ready=2;p1534_attempts[1]=5;assert(p1534_retry_ok(1,5));
    p1533_reason=160;assert(p1534_retry_ok(1,5));p1537_active=0;assert(!p1534_retry_ok(1,5));p1537_active=1;
    p1533_reason=162;assert(!p1534_retry_ok(1,5));p1533_reason=160;p1533_ufs_refs=1;assert(!p1534_retry_ok(1,5));p1533_ufs_refs=0;
    p1534_attempts[1]=6;assert(!p1534_retry_ok(1,5));
    reset(1);p1545_floor_profile=1;p1537_active=1;p1537_until=20000;step(1000);
    clusters[0].cur=949000;physical=949;p1534_rate_observe(1100,949000);
    guard=32;step(1400);clusters[0].cur=1053000;physical=1053;guard=0;step(1500);
    assert(p1533_phase==5 && p1533_reason==32 && !p1554_retry_demand(1,5));
    demand_profile=true;assert(p1554_retry_demand(1,5));p1554_demand_retries=2;assert(!p1554_retry_demand(1,5));
    p1554_demand_retries=0;p1533_ufs_refs=1;assert(!p1554_retry_demand(1,5));p1533_ufs_refs=0;
    reset(1);p1537_active=1;p1537_until=1000;step(1000);assert(p1533_phase==5 && p1533_reason==64);
    reset(1);p1537_active=1;p1538_adaptive_long=1;p1537_until=20000;p1538_adaptive_quiet=1;step(1000);assert(p1533_until==3500);
    reset(1);p1537_active=1;p1538_adaptive_long=1;p1537_until=20000;p1538_adaptive_quiet=2;step(1000);assert(p1533_until==5000 && p1537_attempt_limit(1)==8);
    reset(2);step(1000);clusters[0].cur=832000;physical=832;
    p1533_io_abort=1;p1533_overlap=1;guard=128;step(1200);assert(p1533_phase==3);
    clusters[0].cur=1053000;physical=1053;step(1300);assert(p1533_phase==5&&p1533_reason==128);
    assert(!p1534_retry_ok(2,5));p1534_io_ready=2;
    assert(p1534_retry_ok(2,5)&&!p1534_retry_ok(1,5));
    p1534_attempts[2]=3;assert(!p1534_retry_ok(2,5));p1534_attempts[2]=2;
    p1533_ufs_refs=1;assert(!p1534_retry_ok(2,5));p1533_ufs_refs=0;
    p1534_io_errors=1;assert(!p1534_retry_ok(2,5));p1534_io_errors=0;
    p1533_reason=160;assert(!p1534_retry_ok(2,5));p1533_reason=130;assert(!p1534_retry_ok(2,5));p1533_reason=144;assert(p1534_retry_ok(2,5));
    reset(1);guard=2;step(9000);assert(p1533_phase==5&&p1533_stock_mhz==0);
    reset(1);step(1000);clusters[0].cur=949000;physical=949;guard=4;step(1200);step(4200);
    assert(p1533_phase==6);
    reset(1);p1533_cancel=p1533_dvfs_error=1;step(1000);assert(p1533_phase==6);
    struct p1523_cpu_bank bank={0};
    struct mock_task a[256];
    for(unsigned i=0;i<256;i++){a[i].task_uniqueid=i+1;a[i].pid=i+1;p1533_boot_add(&bank,1,&a[i],i+1);}
    for(unsigned i=0;i<100;i++)p1533_boot_add(&bank,1,&a[0],100);
    uint64_t retained=0,heavy=0;
    for(unsigned i=0;i<128;i++){retained+=bank.rows[i].ticks;if(bank.rows[i].task==1)heavy=bank.rows[i].ticks;}
    assert(bank.total==retained+bank.dropped && bank.dropped>0 && heavy>=10000 && !(bank.seq&1));
    puts("PASS actual P1534 flush freshness, pulse state machine, bounded retry, ACK residency and boot weight conservation");
    return 0;
}
`;
fs.writeFileSync(process.argv[2],pre+cut(floor,'static uint32_t p1533_mode','static bool p1536_worker_window')+cut(floor,'static uint32_t p1533_floor(','/* Governor-owned automatic requests')+cut(x,'static void p1533_boot_add(','static void p1532_boot_recount(')+post);
