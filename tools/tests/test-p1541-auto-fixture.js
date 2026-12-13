// Extract real governor auto scheduling and urgent predicate. No hardware.
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const r=p=>fs.readFileSync(path.resolve(__dirname,'../..',p),'utf8').replace(/\r\n/g,'\n');
const f=r('drivers/power/exynos/hakios.p1533_floor.h'),g=r('drivers/power/exynos/hakios.exynos_cpufreq.c');
function cut(s,a,b){const i=s.indexOf(a),j=s.indexOf(b,i+1);assert(i>=0&&j>i,a);return s.slice(i,j);}
const pre=`#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned p1533_phase,p1533_cancel,p1533_io_abort,p1534_io_ready,p1533_seq,p1533_reason,p1534_attempts[3],p1537_active;
static unsigned p1534_io_pid,p1534_io_part,p1534_io_op;
static unsigned p1543_floor_extended,p1542_floor_delay_ms,p1533_stock_mhz,p1533_restore_mhz,p1533_restore_khz,p1533_transition,p1533_dvfs_error,p1534_io_errors,p1534_io_error;
static uint64_t p1534_flush_at,p1533_begin;
static unsigned p1545_floor_profile,p1545_noentries,p1545_witnesses,p1545_checks,p1545_admit_mask,p1545_admit_last,p1545_expired,p1545_pre_checks,p1545_pre_mask,p1545_witness_rejects;
static uint64_t p1545_max_gap,p1545_max_flush_age,p1545_last_io_age;
static bool noentry;
static bool p1545_no_entry(unsigned mode,unsigned s){assert(mode==1);return s==5&&noentry;}
static bool p1545_retry_noentry(unsigned mode,unsigned s){return p1545_no_entry(mode,s);}
#define say(...) printf(__VA_ARGS__)
static bool p1273_rate_matches(unsigned mhz,unsigned khz){return mhz==khz/1000;}
static uint64_t p1534_io_task,p1534_io_tid,p1534_io_bytes,p1534_io_at,p1534_io_end,p1540_restore_enter,p1540_restore_ack,p1534_restore_at,p1537_until,p1537_ack_ticks;
static unsigned display=1,thermal,guard,requests;
static bool retry,demand_profile,storage_ok=true;
static unsigned p1533_mode,p1554_demand_retries,p1533_overlap,p1533_ufs_refs;
static struct {unsigned cur;} clusters[1];
static bool hakios_p1554_requested(void){return demand_profile;}
static bool profile63,profile64,p1568_on;
static uint64_t p1533_ufs_last;
static bool hakios_p1564_requested(void){return profile64;}
static bool hakios_p1563_requested(void){return profile63;}
static bool p1537_is_active(void){return p1537_active!=0;}
static bool hakios_p124_ufs_safe(void){return storage_ok;}
static int p1277_auto_lock;
static bool lck_mtx_try_lock(int *m){if(*m)return false;*m=1;return true;}
static void lck_mtx_unlock(int *m){assert(*m==1);*m=0;}
static unsigned hakios_display_requested_on(void){return display;}
static bool hakios_p1271463_thermal_stopped(void){return thermal!=0;}
static uint64_t p1274_ticks_ms(uint64_t n){return n;}
static bool p1534_retry_ok(unsigned mode,unsigned s){assert(mode==1&&s==5);return retry;}
static unsigned p1537_attempt_limit(unsigned mode){assert(mode==1);return p1543_floor_extended?10:8;}
static unsigned p1533_guard(unsigned mode,uint64_t now,bool start){(void)now;assert(mode==1&&start);return guard;}
`;
const request=`static int p1533_request(int v,bool automatic){
    assert(v==1&&automatic&&!p1277_auto_lock&&p1541_auto&&p1537_active&&!p1541_auto_stop);
    if(p1554_retry_demand(1,p1533_phase))p1554_demand_retries++;
    requests++;p1534_attempts[1]++;p1533_seq++;p1533_phase=1;return 0;
}
`;
const main=`
static void reset(void){
    p1541_auto=p1537_active=1;p1541_auto_stop=p1541_auto_quiet=p1541_auto_seen=p1541_abort_count=0;
    memset(&p1541_abort,0,sizeof(p1541_abort));p1541_auto_next=1000;p1537_until=181000;p1537_ack_ticks=0;
    p1533_phase=p1533_cancel=p1533_io_abort=p1534_io_ready=p1533_seq=p1533_reason=p1534_attempts[1]=0;
    demand_profile=false;profile63=profile64=p1568_on=false;p1533_ufs_last=0;storage_ok=true;p1533_mode=1;p1554_demand_retries=p1533_overlap=p1533_ufs_refs=0;
    clusters[0].cur=1053000;p1533_begin=1;
    guard=thermal=requests=0;display=1;retry=false;noentry=false;p1545_floor_profile=p1545_noentries=0;p1277_auto_lock=0;
    p1543_floor_extended=0;p1542_auto_close=p1542_auto_waits=p1542_auto_wait_mask=0;p1542_auto_last_wait=0;
    p1533_stock_mhz=p1533_restore_mhz=1053;p1533_restore_khz=1053000;p1534_restore_at=1;
    p1533_transition=p1533_dvfs_error=p1534_io_errors=p1534_io_error=0;
}
int main(void){
    reset();profile64=true;p1533_ufs_last=900;
    p1541_auto_tick(1000);assert(!requests && p1541_auto && (p1542_auto_wait_mask&8192u));
    p1541_auto_tick(1199);assert(!requests);p1541_auto_tick(1200);assert(requests==1);
    reset();profile64=true;p1533_ufs_last=2000;p1541_auto_tick(1000);assert(!requests);
    reset();p1533_ufs_last=900;p1541_auto_tick(1000);assert(requests==1);
    reset();assert(!p1541_floor_urgent());p1541_auto_tick(999);assert(!requests);
    guard=4;p1541_auto_tick(1000);assert(!requests);guard=0;
    p1541_auto_tick(1000);assert(requests==1&&p1533_phase==1);
    p1541_auto_tick(2000);assert(requests==1);
    p1533_phase=2;p1533_io_abort=1;assert(p1541_floor_urgent());p1533_phase=3;assert(!p1541_floor_urgent());
    p1533_phase=4;p1533_io_abort=0;p1541_auto_tick(5000);assert(p1541_auto_quiet==1&&requests==1);
    p1541_auto_tick(12999);assert(requests==1);p1541_auto_tick(13000);assert(requests==2);
    p1533_phase=5;p1533_reason=128;p1533_io_abort=p1534_io_ready=1;p1534_io_ready=2;retry=true;
    p1534_io_pid=9;p1534_io_bytes=4096;p1540_restore_enter=123;p1540_restore_ack=124;p1534_restore_at=125;
    p1541_auto_tick(15000);assert(p1541_abort_count==1&&p1541_abort.seq==2&&p1541_abort.bytes==4096);
    retry=false;p1541_auto_tick(23000);assert(requests==2 && p1541_auto && p1542_auto_waits>0);
    retry=true;p1541_auto_tick(23001);assert(requests==3);
    p1533_phase=4;p1533_io_abort=0;p1541_auto_tick(25000);assert(p1541_auto_quiet==2&&p1541_abort_count==1&&p1541_abort.seq==2);
    p1537_ack_ticks=22000;p1541_auto_tick(33000);assert(!p1541_auto&&!p1537_active&&requests==3);
    reset();p1543_floor_extended=1;p1534_attempts[1]=8;p1537_ack_ticks=22000;p1541_auto_tick(1000);assert(p1541_auto&&requests==1);
    p1533_phase=4;p1537_ack_ticks=28000;p1541_auto_tick(5000);assert(!p1541_auto&&p1542_auto_close==4);
    reset();p1541_auto_tick(1000);p1533_phase=2;p1541_auto_stop=1;p1541_auto_tick(1100);
    assert(p1533_cancel&&p1541_floor_urgent());p1533_phase=5;p1541_auto_tick(2000);assert(!p1541_auto);
    reset();p1541_auto_tick(1000);p1533_phase=5;retry=false;p1541_auto_tick(4000);assert(!p1541_auto&&requests==1);
    reset();p1541_auto_tick(1000);p1533_phase=5;p1533_reason=144;p1533_io_abort=1;p1534_io_ready=1;
    p1541_auto_tick(3000);assert(p1541_auto && !p1541_abort_count);
    p1534_io_ready=2;p1541_auto_tick(3100);assert(p1541_auto && p1541_abort_count==1);
    retry=true;p1541_auto_tick(11100);assert(requests==2);
    reset();p1568_on=true;p1541_auto_tick(1000);
    p1533_phase=5;p1533_reason=144;p1533_io_abort=1;p1534_io_ready=2;retry=true;
    p1534_io_part=24;p1534_io_op=1;p1534_io_bytes=4096;
    p1541_auto_tick(3000);assert(requests==1&&p1541_auto_next==13000);
    p1541_auto_tick(11000);assert(requests==1);
    p1541_auto_tick(12999);assert(requests==1);
    guard=32;p1541_auto_tick(13000);assert(requests==1);
    guard=0;p1541_auto_tick(13001);assert(requests==2);
    reset();p1545_floor_profile=1;noentry=true;p1533_phase=5;p1533_reason=256;p1533_seq=1;p1534_attempts[1]=1;
    p1541_auto_tick(1000);assert(p1541_auto&&p1545_noentries==1&&!requests);
    p1541_auto_tick(9000);assert(requests==1);
    /* Actual P1554 predicate in the real scheduler, including old-profile denial,
     * clean restore, quiet wait and the two-ticket limit. */
    reset();p1533_phase=5;p1533_reason=32;p1545_floor_profile=1;
    p1541_auto_tick(1000);assert(!p1541_auto&&p1542_auto_close==6&&!requests);
    reset();demand_profile=true;p1545_floor_profile=1;p1533_phase=5;p1533_reason=32;
    p1534_attempts[1]=2;guard=32;p1541_auto_tick(1000);assert(p1541_auto&&!requests);
    guard=0;p1541_auto_tick(1001);assert(requests==1&&p1554_demand_retries==1);
    p1533_phase=5;p1533_reason=32;p1541_auto_tick(10000);assert(requests==1&&p1541_auto);
    p1541_auto_tick(17999);assert(requests==1);p1541_auto_tick(18000);assert(requests==2&&p1554_demand_retries==2);
    p1533_phase=5;p1533_reason=32;p1541_auto_tick(19000);assert(!p1541_auto&&p1542_auto_close==6&&requests==2);
    reset();demand_profile=true;p1545_floor_profile=1;p1533_phase=5;p1533_reason=32;p1533_seq=1;
    p1533_ufs_refs=1;storage_ok=false;
    p1541_auto_tick(1000);assert(p1541_auto&&!requests);
    p1541_auto_tick(9000);assert(p1541_auto&&!requests&&(p1542_auto_wait_mask&256u));
    p1533_ufs_refs=0;storage_ok=true;clusters[0].cur=949000;
    p1541_auto_tick(9001);assert(p1541_auto&&!requests);
    clusters[0].cur=1053000;guard=32;p1541_auto_tick(9002);assert(p1541_auto&&!requests);
    guard=0;p1541_auto_tick(9003);assert(requests==1&&p1554_demand_retries==1);
    reset();demand_profile=true;p1545_floor_profile=1;p1533_phase=5;p1533_reason=32;p1533_ufs_refs=1;
    p1541_auto_tick(164000);assert(!p1541_auto&&p1542_auto_close==5&&!requests);
    reset();demand_profile=true;p1545_floor_profile=1;p1533_phase=5;p1533_reason=32;p1533_overlap=1;
    p1541_auto_tick(1000);assert(!p1541_auto&&!requests);
    reset();demand_profile=true;p1545_floor_profile=1;p1533_phase=5;p1533_reason=4;
    p1541_auto_tick(1000);assert(!p1541_auto&&!requests);
    reset();demand_profile=profile63=true;p1545_floor_profile=1;p1533_phase=5;p1533_reason=4;
    guard=4;p1541_auto_tick(1000);assert(p1541_auto&&!requests);
    guard=0;p1541_auto_tick(1001);assert(requests==1&&p1554_demand_retries==1);
    p1533_phase=5;p1533_reason=4;p1541_auto_tick(10000);assert(requests==1&&p1541_auto);
    p1541_auto_tick(17999);assert(requests==1);p1541_auto_tick(18000);assert(requests==2&&p1554_demand_retries==2);
    p1533_phase=5;p1533_reason=4;p1541_auto_tick(19000);assert(!p1541_auto&&requests==2);
    reset();demand_profile=profile63=true;p1545_floor_profile=1;p1533_phase=5;p1533_reason=4;p1533_overlap=1;
    p1541_auto_tick(1000);assert(!p1541_auto&&!requests);
    reset();p1533_phase=6;p1541_auto_tick(1000);assert(!p1541_auto&&!requests);
    reset();p1541_auto_tick(164000);assert(!p1541_auto&&!requests);
    reset();display=0;p1541_auto_tick(1000);assert(!p1541_auto&&!requests);
    puts("PASS P1541 actual autonomous scheduler, retained abort, deadline and urgent predicate");return 0;
}
`;
fs.writeFileSync(process.argv[2],pre+cut(f,'static bool p1554_retry_demand','static void p1534_rate_observe')+cut(f,'static unsigned p1541_auto,','static int p1533_request(')+request+cut(f,'static void p1541_auto_tick','static int p1541_floor_auto_stats')+cut(g,'static bool p1541_floor_urgent','static void\ngov_thread')+main);
