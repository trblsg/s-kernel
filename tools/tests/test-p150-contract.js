const fs=require('fs'),path=require('path'),assert=require('assert');
const r=f=>fs.readFileSync(path.join(__dirname,'../..',f),'utf8').replace(/\r\n/g,'\n');
const a=r('drivers/soc/exynos/hakios.exynos_acpm.c'),u=r('drivers/storage/ufs/hakios.ufs.c'),idle=r('drivers/power/exynos/hakios.p1277_idle.h'),c=r('drivers/power/exynos/hakios.exynos_cpufreq.c'),x=r('xnu/files/hakios_p125_impl.h'),d=r('drivers/display/dpu/hakios.exynos_dpu.c');
function has(s,...ts){for(const t of ts)assert(s.includes(t),t)}
function cut(s,a,b){const i=s.indexOf(a),j=s.indexOf(b,i+1);assert(i>=0&&j>i,a);return s.slice(i,j)}
const take=cut(a,'static bool\ntake_answer','static int\nrequest_queue');
has(take,'p150_retire_answer(c,id,front)','seen==seq');
assert(!take.includes('drain('));
has(cut(a,'static void p150_retire_answer','static void p150_timeout_context'),'swr(c->out_rear,front)','__builtin_arm_dsb(15)');
has(a,'p545_dvfs_uncertain=true;p149_dvfs_timeout(sent)','p150_timeout_context(c,(uint32_t)send+1,next)','p150_outcome(timed_out,first,true,started,cmd)','write_allowed=0');
assert(!/p545_dvfs_uncertain\s*=\s*false/.test(a),'sticky fence cleared');
has(idle,'p12710_last_subreason==1','==10u','p150_fast_io_gen!=io_gen','p1274_ticks_ms(p1523_ufs_quiet_ms)','p1274_ticks_ms(10000)','p150_fast_budget--','p1274_ticks_ms(3000)','hakios_p12713_ufs_untracked())mask|=128u','p150_invalid_ticks+=delta','p150_stale_ticks+=delta','p150_hot_ticks+=delta','p150_ufs_report(lease,');
has(c,'p150_fast_budget=p150_fast_opt?4u:0u');
has(u,'P150_UFS_ROWS 128u','hakios_p1273_identity(&tid,&task,&pid)','r.begin>at','r.end<at','if(!r.end)','scope=native_submit_overlap');
assert(r('drivers/power/exynos/hakios.p12713_ufs.h').includes('if(v)return ENOTSUP;'));
has(x,'m==17u || m==33u || m==49u || m==65u || m==5u || m==69u','p150_recount_mode(lease)');
has(idle,'p1277_auto_state==P77_ACTIVE || p1277_auto_state==P77_TRIAL');
has(d,'p149_present_opt=1');
has(r('drivers/input/hakios.input.c'),'usb: button: pressed and let go','{ "lock", HAKIOS_BUTTON_LOCK }');
has(r('drivers/usb/hakios.dwc3.c'),'strcmp(line, "button") == 0','hakios_input_console_button(arg)');
console.log('Rev15 source contract PASS; no new FVP/PD/UFS hold authority');
