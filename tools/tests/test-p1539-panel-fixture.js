const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const r=p=>fs.readFileSync(path.resolve(__dirname,'../..',p),'utf8').replace(/\r\n/g,'\n');
const p=r('drivers/display/panel/hakios.s6e3ha8.c'),d=r('drivers/soc/exynos/hakios.p127545_disp.h');
function cut(s,a,b){let i=s.indexOf(a),j=s.indexOf(b,i+1);assert(i>=0&&j>i,a);return s.slice(i,j);}
const pre=`
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <errno.h>
#include <string.h>
#define __unused __attribute__((unused))
#define P147_GUARDED_SHALLOW 2u
#define P147_OFF_GUARDED_SHALLOW 3u
#define P147_DEEP 1u
#define NSEC_PER_MSEC 1000000u
#define P545_DISP_GUARD(d,f) do{if(!scope_ok)return f;}while(0)
#define say(...) ((void)0)
struct sysctl_oid{int dummy;};struct sysctl_req{int newptr;int value;};
static int sysctl_io_number(struct sysctl_req *r,int v,unsigned n,int *out,void *old){(void)v;(void)n;(void)old;*out=r->value;return 0;}
static int lock;
static void *panel_lock=&lock,*dsim=&lock;
static int acpm_lock;
static bool scope_ok=true,acpm_available=true;
static void lck_mtx_lock(void *l){(void)l;}
static void lck_mtx_unlock(void *l){(void)l;}
static bool lck_mtx_try_lock(void *l){(void)l;return acpm_available;}
static unsigned p1278_review_command,p1524_host_reviews,p1278_permission,p147_selector,p1278_off_mode,p144_post_result,p144_post_gen,p144_visual_fail,p146_rx_fenced,p147_sleep_in_attempts,p147_sleep_out_attempts,p147_decoder_attempts,p147_replay_attempts,p147_dcs28,p147_dcs29,p1278_clean_cycles,p147_shallow_blocked,p1278_refusal,p1465_direct_disabled,p143_review_pending,p1278_reviewed,p1278_reason,panel_asleep,fresh_ready,p1277_panel_wake_uncertain,p1279_panel,p1278_review_cycle,p1277_panel_failed,p144_ddic_fenced,p1278_replay_ok,p146_applied,p146_profile,p1463_direct,p1278_off_count,p148_rearms,p1464_state,p1467_arm_rejected,p1467_arm_seq,p1463_direct_reason;
static bool p1463_attempted,p1467_direct_armed;
static unsigned hakios_p12711_pilot_owner;
static uint64_t p1467_arm_until;
static bool awake_ok=true,thermal_stop=false,present_ok=true,power_idle=true;
static int display_on=1;
static unsigned present_phase;
static unsigned p152_disp_pending,p1522_hold_pending,p152_disp_fault,p152_disp_busy,p545_disp_active,p545_disp_pending,p545_disp_fault,p545_dvfs_uncertain,p152_disp_attempts,p152_disp_restored,p152_disp_epoch,p1522_hold_qual,p1538_hold_assumed,p152_disp_qual,p1538_disp_assumed,epoch;
static bool closed;
static bool p545_disp_closed(void){return closed;}
static bool p545_disp_rate_match(unsigned a,unsigned b){return a==b;}
static unsigned hakios_p152_review_epoch(void){return epoch;}
static unsigned p1522_hold_bit(unsigned f,unsigned ms){return f==200000 && ms==5000?1:0;}
static bool hakios_p1524_disp_no_attempt(void){return !p152_disp_attempts;}
static void hakios_p152_disp_review(void){}
static int hakios_display_requested_on(void){return display_on;}
static unsigned hakios_p1271462_present_phase(void){return present_phase;}
static bool hakios_p1271463_thermal_stopped(void){return thermal_stop;}
static bool hakios_p1271463_present_available(void){return present_ok;}
static bool hakios_p1271463_power_idle(void){return power_idle;}
static bool p146_awake_idle(void){return awake_ok;}
static bool p1469_restore_ready(void){return false;}
static void p144_post_finish(unsigned r){p144_post_result=r;}
static void p1277_panel_retire(void){}
static void fresh_disarm(void){fresh_ready=0;}
static void hakios_p12711_pilot_release(unsigned owner){assert(owner==2);hakios_p12711_pilot_owner=0;}
static bool p147_is_shallow(unsigned m){return m==P147_OFF_GUARDED_SHALLOW;}
static unsigned p144_visual_pass;
static void clock_interval_to_deadline(unsigned ms,unsigned unit,uint64_t *out){*out=(uint64_t)ms*unit;}
`;
const post=`
static void begin_cycle(void){
    p1463_attempted=true;p1467_direct_armed=false;
    p1278_clean_cycles++;p1278_off_count++;p147_dcs28++;p147_dcs29++;
    p143_review_pending=1;hakios_p12711_pilot_owner=2;
}
int main(void){
    struct sysctl_req review={1,4},one={1,1};
    p1278_permission=p1278_replay_ok=p1463_direct=p1279_panel=1;
    p147_selector=P147_GUARDED_SHALLOW;p1278_off_mode=P147_OFF_GUARDED_SHALLOW;p144_post_result=1;p1464_state=3;
    begin_cycle();assert(p148_rearm_sysctl(NULL,NULL,0,&one)==EPERM);
    assert(p1278_panel_review_sysctl(NULL,NULL,0,&review)==0);
    assert(p1524_host_reviews==1 && p144_visual_pass==0 && !p143_review_pending);
    assert(p1278_panel_review_sysctl(NULL,NULL,0,&review)==0 && p1524_host_reviews==1);
    p152_disp_pending=200000;assert(p148_rearm_sysctl(NULL,NULL,0,&one)==EBUSY);p152_disp_pending=0;
    p545_dvfs_uncertain=1;assert(p148_rearm_sysctl(NULL,NULL,0,&one)==EBUSY);p545_dvfs_uncertain=0;
    p1278_review_command=2;assert(p148_rearm_sysctl(NULL,NULL,0,&one)==EPERM);p1278_review_command=4;
    assert(p148_rearm_sysctl(NULL,NULL,0,&one)==0 && !p1463_attempted && p148_rearms==1);
    assert(p1467_arm_sysctl(NULL,NULL,0,&one)==0 && p1467_direct_armed && p1467_arm_seq==1);
    begin_cycle();p152_disp_attempts=1;p152_disp_pending=200000;p152_disp_epoch=epoch=1;
    p152_disp_restored=134000;assert(p1278_panel_review_sysctl(NULL,NULL,0,&review)==EPERM);
    p152_disp_restored=400000;assert(p1278_panel_review_sysctl(NULL,NULL,0,&review)==0);
    assert(p1538_disp_assumed==1 && p152_disp_qual==1 && !p152_disp_pending && p1524_host_reviews==2 && p144_visual_pass==0);
    p152_disp_fault=1;assert(p148_rearm_sysctl(NULL,NULL,0,&one)==EBUSY);p152_disp_fault=0;
    assert(p148_rearm_sysctl(NULL,NULL,0,&one)==0 && p148_rearms==2);
    assert(p1467_arm_sysctl(NULL,NULL,0,&one)==0 && p1467_arm_seq==2);
    puts("PASS actual review4 -> rearm -> arm, restored DISP and negative guards");
    return 0;
}
`;
fs.writeFileSync(process.argv[2],pre+cut(d,'bool hakios_p1539_disp_rearm_ready(void);','void hakios_p152_disp_review(void);')+cut(p,'static int p1278_panel_review_sysctl(','SYSCTL_PROC(_kern_hakios,OID_AUTO,p1278_panel_review,')+cut(p,'static bool p1539_review_closed(','SYSCTL_PROC(_kern_hakios,OID_AUTO,p127148_rearm,')+cut(p,'static int p1467_arm_sysctl(','SYSCTL_PROC(_kern_hakios,OID_AUTO,p1271467_arm,')+post);
