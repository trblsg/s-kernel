// Compile real quiet-before-flush handlers with mocked kernel endpoints.
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const f=fs.readFileSync(path.resolve(__dirname,'../../drivers/power/exynos/hakios.p1533_floor.h'),'utf8').replace(/\r\n/g,'\n');
const a=f.indexOf('static int p1545_flush_ticket('),z=f.indexOf('static int p1534_floor_detail(',a);
assert(a>=0&&z>a);
const pre=`
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#define __unused __attribute__((unused))
#define SYSCTL_PROC(...)
struct sysctl_oid{int unused;};
struct sysctl_req{void *newptr;size_t newlen;};
#define SYSCTL_OUT(req,p,n) (memcpy(&returned,(p),(n)),0)
#define SYSCTL_IN(req,p,n) (memcpy((p),(req)->newptr,(n)),0)
static int returned;
static uint64_t now,p1533_ufs_last,p1533_queue_until,p1545_pre_at,p1545_last_witness,p1534_flush_at;
static unsigned p1545_floor_profile,p1533_phase,p1545_witnesses,p1533_ufs_refs,p1533_seq,p1545_pre_seq,p1533_cancel,p1545_pre_checks,p1545_pre_mask,p1545_witness_rejects;
static unsigned guard,wakes;static bool saver=true,awake=true,active=true,p1557;
static bool hakios_p1557_requested(void){return p1557;}
static bool p1537_is_active(void){return active;}
static int p1277_auto_lock,boost_event;
typedef void *event_t;
#define FALSE false
#define THREAD_AWAKENED 0
static bool lck_mtx_try_lock(int *l){if(*l)return false;*l=1;return true;}
static void lck_mtx_unlock(int *l){assert(*l);*l=0;}
static uint64_t mach_absolute_time(void){return now;}
static uint64_t p1274_ticks_ms(uint64_t v){return v;}
static bool p1534_flush_fresh(uint64_t t){return p1534_flush_at&&t>=p1534_flush_at&&t-p1534_flush_at<=750;}
static unsigned p1533_guard(unsigned mode,uint64_t t,bool start){assert(mode==1&&start&&t==now);return guard;}
static bool p1530_work_saver(void){return saver;}
static bool p1530_work_awake(void){return awake;}
static int thread_wakeup_prim(event_t e,bool f,int w){(void)e;(void)f;(void)w;wakes++;return 0;}
`;
const post=`
static int ticket(void){struct sysctl_req r={0};int e=p1545_flush_ticket(NULL,NULL,0,&r);return e?-e:returned;}
static int done(uint64_t seq,uint64_t begin,uint64_t end){struct p1545_flush_msg msg={seq,begin,end};struct sysctl_req r={&msg,sizeof(msg)};return p1545_flush_witness(NULL,NULL,0,&r);}
int main(void){
 p1545_floor_profile=p1533_phase=1;p1533_seq=7;p1533_queue_until=9000;p1533_ufs_last=900;
 now=1000;assert(ticket()==0);now=1200;guard=4;assert(ticket()==0);guard=0;
 assert(ticket()==7);assert(p1545_pre_checks==3 && (p1545_pre_mask&8192u) && (p1545_pre_mask&4u));now=1250;assert(done(8,1201,1240)==ECANCELED);assert(done(7,1199,1240)==ECANCELED);
 assert(done(7,1201,1240)==0&&p1534_flush_at==1240&&p1545_witnesses==1&&wakes==1);
 assert(done(7,1201,1240)==ECANCELED);now=1800;assert(ticket()==0);
 now=6200;assert(ticket()==7);now=6250;assert(done(7,6201,6240)==0&&p1534_flush_at==6240&&p1545_witnesses==2);
 now=8000;assert(ticket()==0);assert(done(7,8001,8002)==ECANCELED);
 p1545_witnesses=0;p1534_flush_at=0;p1533_phase=2;assert(ticket()==0);
 p1533_phase=1;active=false;assert(ticket()==0);active=true;saver=false;assert(ticket()==-EPERM);assert(done(7,8001,8002)==EPERM);
 saver=true;p1557=true;now=8100;p1533_ufs_last=8050;assert(ticket()==7);p1533_ufs_refs=1;assert(ticket()==0);p1533_ufs_refs=0;guard=16;assert(ticket()==0);guard=0;p1533_ufs_last=8200;assert(ticket()==0);
 puts("PASS P1545/P1557 prequiet ticket, real timestamp, bounded second witness, stale/identity refusals");return 0;
}
`;
fs.writeFileSync(process.argv[2],pre+f.slice(a,z)+post);
