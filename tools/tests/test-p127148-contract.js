const fs=require('fs'),path=require('path'),assert=require('assert');
const read=f=>fs.readFileSync(path.join(__dirname,'../..',f),'utf8').replace(/\r\n/g,'\n');
const p=read('drivers/display/panel/hakios.s6e3ha8.c'),d=read('drivers/display/dpu/hakios.exynos_dpu.c'),c=read('drivers/power/exynos/hakios.exynos_cpufreq.c'),idle=read('drivers/power/exynos/hakios.p1277_idle.h'),a=read('drivers/audio/abox/hakios.exynos_abox.c'),t=read('drivers/input/touch/hakios.s6sy761.c'),s=read('drivers/soc/exynos/hakios.exynos_acpm.c'),w=read('drivers/wifi/lx/hakios.lx.c'),cfg=read('wifi/lx/brcmfmac/lx_cfg.c'),pci=read('wifi/lx/brcmfmac/lx_pci.c'),g=read('drivers/gpu/mali/hakios.mali.c');
function cut(s,a,b){let i=s.indexOf(a),j=s.indexOf(b,i+1);assert(i>=0&&j>i,a);return s.slice(i,j)}
function has(s,...terms){for(const x of terms)assert(s.includes(x),x)}
function before(s,a,b){assert(s.indexOf(a)>=0&&s.indexOf(b)>s.indexOf(a),a+' before '+b)}
const rearm=cut(p,'static int p148_rearm_sysctl','static int p148_panel_stats_sysctl');
has(rearm,'p147_selector!=P147_GUARDED_SHALLOW','p1278_review_cycle!=p1278_clean_cycles','p144_visual_pass+p1524_host_reviews!=p1278_clean_cycles','p147_sleep_in_attempts','p146_rx_fenced','!hakios_p1271463_power_idle()','p148_rearms>=63','__atomic_store_n(&p1463_attempted,false');
assert(!/p1278_clean_cycles\s*=|p144_visual_pass\s*=|p147_dcs28\s*=/.test(rearm),'no counter resets');
const power=cut(p,'int\nhakios_s6e3ha8_power(bool on)','static int p1278_panel_mode_sysctl');
before(power,'__atomic_store_n(&p148_off_live,0','hakios_p148_auto_wake()');
before(power,'hakios_p148_auto_wake()','P545_DISP_GUARD');
has(p,'hakios_display_requested_on()==0','hakios_p148_dpu_parked()','if(p1278_off_mode==P147_OFF_GUARDED_SHALLOW)','__atomic_store_n(&p148_off_live,1');
has(d,'__atomic_store_n(&p148_park_valid,ok','p1462_violations++;__atomic_store_n(&p148_park_valid,false','bool hakios_p148_dpu_parked(void)');
const restore=cut(c,'bool hakios_p148_auto_wake(void){','static int p148_auto_ctl');
has(restore,'hakios_p127_stop_owned(lease,12)','!__atomic_load_n(&p1277_auto_lease','p1277_l2_restored()','p1277_auto_abox_resumed()','p1274_ticks_ms(5000)','p148_auto_timeout++','return false;');
before(restore,'lck_mtx_unlock(&p1277_admission_lock);\n    /*','delay_for_interval(20');
has(c,'hakios_p148_guarded_off() && !hakios_p1271463_thermal_stopped()','!p1279_auto_pending && !p1277_auto_permission','p1277_auto_permission=!p1463_repair_boot','!p1277_auto_blocks() && !hakios_p127_mode()','ms=200;');
has(idle,'p1277_auto_rate(0,true) && p1277_auto_abox_resumed()','if(m>=P77_L2_DISP200 && hakios_p9_panel_auto_on())live=false;');
const fvp=cut(s,'static int p148_fvp_plan','/* every domain\'s levels');
has(fvp,'p545_ect_get(&ect)','p545_int_fv_snapshot(&again)','p545_int_lookup(ect.mif','ownership_verified=0 fvp_writes=0 write_allowed=0','vts_protected=1','{"VTS",124}');
assert(!/hakios_acpm_request\(|hakios_acpm_dvfs_set\(|\bwr\(|\bsmc\(/.test(fvp),'passive FVP/PD only');
has(w,'p148_wifi_backoff,__ATOMIC_ACQUIRE) && hakios_p148_guarded_off()','p127148_wifi_pm','p127148_wifi_stats');
has(cfg,'c.ops->set_power_mgmt(c.wiphy,c.ndev,pm==1,200)','p148_wifi_pm_ok','p148_wifi_pm_fail');
before(cfg,'lx_os_net_link(1);','lx_os_p149_pm_begin(&gen,&join):0');
has(pci,'restore_pending || __atomic_load_n(&lp.exp_fault','ms!=2 || !lx_os_option("p148_wifi_backoff") || r!=IRQ_NONE','else if(++empty>=8)','interval=interval<32?interval*2:32;','empty=0;interval=ms;');
has(a,'(QCHANNEL_ACLK|QCHANNEL_BCLK_UAIF1)&~qch_was','1u&~syspower_was','!p148_capture_idle()','!live && !wdma_on && !uaif0_on','if(!p148_abox_restore_clocks())return false;');
before(cut(a,'static bool p148_abox_release_clocks','SYSCTL_DECL(_kern_hakios);'),'p148_abox_qmask=qmask','Rev14.8 QCH release');
before(cut(a,'static bool p148_abox_restore_clocks','static bool p148_abox_release_clocks'),'Rev14.8 SYSPOWER restore','Rev14.8 QCH restore');
has(t,'#define CMD_SENSE_OFF           0x11','irq_wanted || irq_attached','hakios_p148_guarded_off()','want && !irq_low()','tries<3 && !ok','CMD_CLEAR_EVENTS','sense restore uncertain');
has(g,'p127148_gpu_stats','p148_gpu_block');
console.log('Rev14.8 source contract PASS: reviewed rearm, pre-wake rollback, passive FVP/PD, isolated peripheral controls');
