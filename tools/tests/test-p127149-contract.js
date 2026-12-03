const fs=require('fs'),path=require('path'),assert=require('assert');
const read=f=>fs.readFileSync(path.join(__dirname,'../..',f),'utf8').replace(/\r\n/g,'\n');
function has(s,...terms){for(const t of terms)assert(s.includes(t),t)}
function cut(s,a,b){const i=s.indexOf(a),j=s.indexOf(b,i+1);assert(i>=0&&j>i,a);return s.slice(i,j)}
const d=read('drivers/display/dpu/hakios.exynos_dpu.c'),a=read('drivers/soc/exynos/hakios.exynos_acpm.c'),h=read('drivers/soc/exynos/hakios.p127149_bounds.h'),idle=read('drivers/power/exynos/hakios.p1277_idle.h'),c=read('drivers/power/exynos/hakios.exynos_cpufreq.c'),w=read('drivers/wifi/lx/hakios.lx.c'),cfg=read('wifi/lx/brcmfmac/lx_cfg.c'),x=read('xnu/files/hakios_p125_impl.h');
has(h,'mif[i]>cap','p545_int_lookup','need[i]<=held_fsys','r.missing=mif[i]');
const plan=cut(a,'static int p149_bus_plan','static int p149_transport_stats');
has(plan,'stock_ref_cap=2093000','cap_enforced=0 live_verified=0 ownership_verified=0 fvp_writes=0 write_allowed=0','p149_bound_cap');
assert(!/hakios_acpm_request\(|hakios_acpm_dvfs_set\(|\bwr\(|\bsmc\(/.test(plan));
has(a,'p149_dvfs_timeout(sent)','p149_dvfs_timeout(sent_cmd)','p545_dvfs_uncertain=true');
const wait=cut(d,'bool hakios_p149_present_wait(unsigned gen){','static void');
has(wait,'assert_wait_deadline','if(!p149_present_waitable(gen))','thread_block(NULL)');
has(d,'hakios_p148_guarded_off()','hakios_p149_present_signal();');
has(c,'p149_retry_budget=p149_retry_opt?2u:0u');
has(idle,'p149_retry_budget--','p1274_ticks_ms(5000)','p149_owner_note(owners[best].pid,owners[best].task)','ufs_hold_available=0');
// cpu.c is OSFMK, not BSD. BSD sys/types conflicts with libsa/kernel types.
assert(!/#\s*include\s*[<"]sys\//.test(x),'BSD header in OSFMK recount overlay');
assert(!/\bproc_(?:find|task|best_name|rele)\s*\(/.test(x),'BSD lookup in OSFMK recount overlay');
has(x,'hakios_p125_task_id(void *p)','task_uniqueid');
has(c,'#include <sys/proc.h>','#include <kern/hakios_p125.h>','#include "hakios.p1277_idle.h"');
const owner=cut(c,'static bool hakios_p149_owner_name(','#include "hakios.p1277_idle.h"');
assert(!/\b(?:proc_t|task_t)\b|\bproc_(?:find|task|best_name|rele)\s*\(/.test(idle),'native BSD types/API in portable policy');
const fixture=read('tools/tests/test_s9_p1277_idle.c');
const adapter=cut(fixture,'static bool hakios_p149_owner_name(','#include "../../drivers/power/exynos/hakios.p1277_idle.h"');
has(adapter,'return false;');
assert(!/\b(?:proc_t|task_t)\b|\bproc_(?:find|task|best_name|rele)\s*\(/.test(adapter),'native BSD API in portable adapter');
has(owner,'proc_find(','proc_task(p)','hakios_p125_task_id(t)==identity','proc_best_name(p)','proc_rele(p)');
assert(!owner.includes('t->task_uniqueid'),'BSD code must use the existing OSFMK accessor');
const names=cut(idle,'static int p149_owner_names(','static void p142_burst_report');
assert(names.indexOf('lck_mtx_unlock(&p1277_auto_lock)')<names.indexOf('hakios_p149_owner_name(keys'),'process lookup outside governor mutex');
has(w,'p149_pm_link && gen==p149_pm_req_gen && join==p149_join_gen','p149_pm_fast_ok++','p149_pm_off_ok++','p149_pm_valid=0;p149_pm_link=0');
// PM constants are provided by brcm80211/include/defs.h, not brcmu_wifi.h.
has(cfg,'#include <defs.h>','BRCMF_C_GET_PM','PM_FAST','PM_OFF','lx_os_p149_pm_invalidate();');
if(process.argv[2]){
 const f=fs.readFileSync(process.argv[2],'utf8');
 has(f,'hakios_p149_present_signal();','unsigned p149token=hakios_p149_present_token();','else if(!hakios_p149_present_wait(p149token)) IOSleep(50);');
}
console.log('Rev14.9 source contract PASS: conditional bounds, guarded wait, bounded retry, owner identity, PM readback');
