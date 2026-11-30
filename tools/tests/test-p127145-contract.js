const assert=require('assert'),fs=require('fs'),path=require('path');
const r=p=>fs.readFileSync(path.join(__dirname,'../..',p),'utf8');
const d=r('drivers/display/dpu/hakios.exynos_dpu.c'),p=r('drivers/display/panel/hakios.s6e3ha8.c'),h=r('drivers/display/hakios.p1278_panel.h');
function between(s,a,b){const i=s.indexOf(a),j=s.indexOf(b,i+1);assert(i>=0&&j>i,a);return s.slice(i,j)}
const begin=between(d,'static bool p144_hold_begin(bool quiet)','bool hakios_p1278_dpu_hold_begin');
assert(begin.includes('clock_interval_to_deadline(40,NSEC_PER_MSEC,&deadline)'));
assert(begin.includes('clock_interval_to_deadline(100,NSEC_PER_MSEC,&deadline)'));
assert(begin.includes('clock_interval_to_deadline(25,NSEC_PER_MSEC,&deadline)'));
assert(begin.includes('reason=P145_SHADOW')&&begin.includes('reason=P145_TRIGGER')&&begin.includes('reason=P145_PSR')&&begin.includes('reason=P145_RESTORE'));
assert(begin.includes('p145_masked_reason')&&begin.includes('p145_off_requested()'));
assert(!/wr\(decon,SHADOW_REQ/.test(begin)&&!begin.includes('SW_TRIG_EN|'));
assert(begin.indexOf('if(!t.last.shadow)break;')<begin.indexOf('wr(decon,TRIG_CONTROL,trig|HW_TRIG_MASKED)'));
assert(begin.includes('p145_quiet_wait=true')&&begin.includes('p145_quiet_wait=false'));
assert(d.includes('psr_owner || p1278_hold || p145_quiet_wait'));
for(const name of ['show','flip','planes']){
 const b=between(d,'\nhakios_scanout_'+name+'(', '\n}');
 assert(b.indexOf('p145_normal_enter();')<b.indexOf('uint32_t gen=p127545_candidate();'));
 assert(b.indexOf('p145_normal_enter();')<b.indexOf('wr('));
 assert(b.includes('cleanup(p1278_transition_exit)')&&b.includes('psr_shadow_gen(gen)')&&b.includes('p545_disp_mark_normal()'));
}
const normal=between(d,'static void p145_normal_enter(void)','static bool p145_valid_locked');
assert(normal.includes('lck_mtx_lock(&p1278_transition_lock)')&&!normal.includes('return -1'));
assert(d.includes('p127145_dpu_stats')&&d.includes('first_shadow=%x')&&d.includes('last_shadow=%x')&&d.includes('normal_max_us=%llu'));
assert(h.includes('if(quiet && shadow)return P145_LATE_SHADOW;'));
assert(p.includes('p145_post_last_gen=fresh_gen')&&p.includes('post_gen=%u post_active=%u'));
assert(p.includes('p1278_off_mode==2 && p144_post_result!=1'));
assert(p.includes('if(p1279_panel && released && !panel_asleep && !p1277_panel_wake_uncertain)hakios_p12711_pilot_release(2)'));
assert(p.includes('p127145-off: pre28 refused link_drain='));
assert(r('drivers/power/hakios.thermal_provider.c').includes('p127145_revision'));
const m=r('userland/src/metalvk/HakiosMetalVK.mm');
const lazy=between(m,'static id p1275_layout_shim','openDevice(sel);');
assert(lazy.includes('now+5000000000ull')&&lazy.indexOf('pthread_mutex_unlock(&gLock);')<lazy.indexOf('if(log)say(')&&lazy.includes('return nil;'));
assert(lazy.includes('p1274_emit(6,100,n')&&lazy.includes('p12752_window()'));
console.log('Rev14.5 serialized admission, no forced clear, reason telemetry, review fence and bounded Metal logging source contracts PASS (not hardware proof)');
