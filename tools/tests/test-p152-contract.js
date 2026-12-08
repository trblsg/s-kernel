const fs=require('fs'),path=require('path'),assert=require('assert');
const r=f=>fs.readFileSync(path.join(__dirname,'../..',f),'utf8').replace(/\r\n/g,'\n');
function has(s,...t){for(const v of t)assert(s.includes(v),v)}
function cut(s,a,b){let i=s.indexOf(a),j=s.indexOf(b,i+1);assert(i>=0&&j>i,a);return s.slice(i,j)}
const policy=r('drivers/power/hakios.p152_policy.h'),p=r('drivers/power/hakios.thermal_provider.c'),c=r('drivers/power/exynos/hakios.exynos_cpufreq.c'),i=r('drivers/power/exynos/hakios.p1277_idle.h'),a=r('drivers/soc/exynos/hakios.p127545_disp.h'),d=r('drivers/display/dpu/hakios.exynos_dpu.c'),s=r('drivers/display/panel/hakios.s6e3ha8.c'),u=r('drivers/storage/ufs/hakios.ufshc.c'),b=r('drivers/audio/abox/hakios.exynos_abox.c');
has(policy,'p14_heat_step(h,','dt>=500 && dt<=1500','p->streak[i]>=2','now-r->start<60000','!ready','now-r->last>=500','1053000u');
has(p,'p152_word,w,__ATOMIC_RELEASE','p152_batt_pub','now-at>2000','P152_CRITICAL:P152_BLIND');
has(c,'p152_start_init();','p152_start_tick();','if(boot)max=MIN(max,boot);','if(thermal)max=MIN(max,thermal);','if(!p1463_repair_boot)c->thermal = 0;','p152_cpu_budget=p152_cpu_opt==2?3u:p152_cpu_opt?2u:0u');
has(i,'p12710_last_subreason==2','p1277_auto_stage>=5','p152_cpu_quiet>=p1274_ticks_ms(5000)','p152_cpu_budget--');
has(b,'p152_abox_races','demand!=__atomic_load_n(&hakios_p127_audio_event','p148_capture_idle()','return p148_abox_restore_clocks();');
has(u,'p152_wait_note(spin,sleep,sleep_n,true)','sleep_n++','cpu_runtime=0 irq=0 direct_prdt=0','p152_read_db_ticks','p152_write_db_ticks');
const pulse=cut(a,'static bool p152_disp_pulse_locked','static int p152_disp_probe_sysctl');
has(pulse,'!hakios_p152_disp_idle()','p545_disp_close()','hakios_p152_park_epoch()','hakios_p152_park_link()','p545_disp_set_locked(200000)','p545_disp_set_locked(134000)','p545_disp_set_locked(400000)','p545_disp_wait_rate(400000,true)','!p545_dvfs_uncertain','__atomic_store_n(&p152_disp_fault,1','p545_disp_open()');
assert(!pulse.includes('hakios_p545_disp_dpu_quiesce')&&!pulse.includes('hakios_p545_disp_dpu_restore'));
assert(pulse.indexOf('p545_disp_set_locked(400000)')<pulse.lastIndexOf('p545_disp_open()'));
has(a,'if(!hakios_p152_disp_claim(&reason))','hakios_p152_disp_release();','hakios_p152_review_epoch()==p152_disp_epoch');
has(d,'p1462_phase==2 && !p1278_hold','p1462_witness_locked()','p1462_releases==p1462_epoch');
const wake=cut(s,'hakios_s6e3ha8_power(bool on)','static const uint8_t key1_on');
assert(wake.indexOf('hakios_p152_disp_wake()')<wake.indexOf('hakios_p148_auto_wake()')&&wake.indexOf('hakios_p148_auto_wake()')<wake.indexOf('P545_DISP_GUARD'));
has(s,'hakios_p152_disp_review();return 0;');
assert(r('drivers/power/exynos/hakios.p12713_ufs.h').includes('if(v)return ENOTSUP;'));
console.log('Rev15.2 source contract PASS; no persistent DISP, UFS direct/IRQ, MIF/INT/PD or deep suspend authority');
