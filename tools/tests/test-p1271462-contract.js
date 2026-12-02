const assert=require('assert'),fs=require('fs'),path=require('path');
const r=p=>fs.readFileSync(path.join(__dirname,'../..',p),'utf8');
const p=r('drivers/display/panel/hakios.s6e3ha8.c'),d=r('drivers/display/dpu/hakios.exynos_dpu.c'),h=r('drivers/display/hakios.p1278_panel.h');
function cut(s,a,b){const i=s.indexOf(a),j=s.indexOf(b,i+1);assert(i>=0&&j>i,a);return s.slice(i,j)}
const id=cut(p,'static bool\np1462_legacy_id','/* a read, tried three times');
assert(id.includes('if ((word >> 8) & RX_ERRORS)')&&id.includes('words == 0 ? 1000 : 0'));
assert(id.includes('i<3;i++')&&id.includes('p1278_panel_id_ok(v)')&&!id.includes('p1461_mixed_id('));
assert(p.includes('p1462_boot_calibration_skipped?p1462_boot_read_id(id):p1461_boot_read_id(id)'));
assert(p.includes('!p1462_boot_calibration_skipped && panel_keys(true)'));
assert(p.includes('p1271462_id0')&&p.includes('p1271462_stale2')&&p.includes('p1271462_rx_last'));
const power=cut(p,'static int p1278_power_locked(bool on)','int hakios_s6e3ha8_power(bool on);');
assert(power.indexOf('hakios_p1271462_prepare()')<power.indexOf('hakios_p127144_dpu_hold_quiet()'));
assert(power.includes('hakios_p1271462_park(p1278_pre_dpu.frame,first&&second&&p1278_drain_held'));
assert(power.indexOf('(!held || !replay || hakios_display_requested_on()!=1)')<power.indexOf('dsim_send(out,sizeof(out))'));
assert(power.includes('hakios_p1271462_adopt()')&&power.includes('hakios_p1271462_finish(drained && sleepout && replay && !brightness_error)'));
assert(power.includes('if((p1278_off_mode==2 && !released) || (shallow_trial && (!released || !drained || !replay)))')&&power.includes('p144_ddic_fenced=true'));
assert(power.includes('!p1278_dpu_same(&p1278_pre_dpu,&d)')); // exact before 11
assert(p.includes('p1462_frame_same(&d)')&&h.includes('normalized.src_size=a->src_size')&&h.includes('normalized.dpp_in=a->dpp_in'));
const g=cut(d,'static bool p1462_witness_locked','SYSCTL_DECL(_kern_hakios);');
assert(g.includes('p1462_end_frame==p1462_start_frame && !p1462_end_shadow')&&g.includes('p1278_dpu_transfer_idle()'));
assert(!g.includes('wr(decon,SHADOW_REQ')&&g.includes('lck_mtx_unlock(&p1278_transition_lock)'));
assert(d.includes('|| p1278_hold || p1462_closed())return false;')&&d.includes('|| p145_quiet_wait || p1462_closed())return;'));
for(const name of ['show','flip','planes','attach']){
 const b=cut(d,'\nhakios_scanout_'+name+'(', '\n}');
 assert(b.includes('if(!p1462_scan_allowed())return -1;'));
}
assert(d.includes('if(p1462_scan_allowed())p1278_scanout_detach_locked(why);'));
assert(r('drivers/core/hakios.stubs.c').includes('hakios_p1271462_present_enter(__unused unsigned abi)'));
if(process.argv[2]){
 const x=fs.readFileSync(process.argv[2],'utf8').replace(/\r\n/g,'\n');
 assert(x.includes('P1462PresentLease lease;')&&x.includes('hakios_p1271462_xnu_api(){')===false); // explicit void signature
 assert(x.includes('hakios_p1271462_xnu_api(void){return 1462;}'));
 assert(x.includes('if(hakios_scanout_flip(fScanTarget)!=0)'));
 const presenter=cut(x,'IOMobileFramebuffer::presenter(void)','/*\n * Does the bottom');
 assert(presenter.indexOf('if(!lease.allowed()){')<presenter.indexOf('/* the frame before is done'));
 assert(presenter.includes('hakios_p1271462_present_phase()==2')&&presenter.includes('hakios_p1271462_present_cancelled();'));
 assert(presenter.includes('markShown(cancelledID);')&&presenter.includes('fStatLost++;fFpsLost++;'));
 assert(presenter.includes('if(lease.allowed())settle(swap, surfaces);')&&presenter.includes('(void)scanPoll();'));
 assert(!presenter.includes('scanTaken();')&&!presenter.includes('scanDrop(')); // no forced latch/detach
}
console.log('Rev1462 boot provenance, persistent trigger owner, no unqualified DCS11, native framebuffer admission source contracts PASS');
