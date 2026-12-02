const fs=require('fs'),path=require('path'),assert=require('assert');
const root=path.join(__dirname,'../..');
const p=fs.readFileSync(path.join(root,'drivers/display/panel/hakios.s6e3ha8.c'),'utf8').replace(/\r\n/g,'\n');
const t=fs.readFileSync(path.join(root,'drivers/power/hakios.thermal_provider.c'),'utf8').replace(/\r\n/g,'\n');
function cut(s,a,b){const i=s.indexOf(a),j=s.indexOf(b,i+1);assert(i>=0&&j>i,a);return s.slice(i,j)}

assert(p.includes('P146_BL=16'));
assert(p.includes('P1469_BL_ALL=(1u<<10)-1'));
assert(p.includes('static uint32_t p1469_restore=P1469_CAPTURED_SETBL,p1469_selected=P1469_CAPTURED_SETBL'));

const pairAt=cut(p,'static bool p1464_pair_at','/* Read twice with exact same bytes');
assert(pairAt.includes('uint32_t gpara=0x15u|(0xb0u<<8)|((uint32_t)offset<<16)'));
assert((pairAt.match(/dsim_packet\(gpara,NULL,0\)/g)||[]).length===2);
assert(pairAt.includes('p146_bytes_same(a,b,len)'));

const capture=cut(p,'static void p1464_capture_locked(void)','static void p1464_capture_worker');
for(const s of [
 'p1464_pair_at(0xb5,p146_base.b5,3,0)',
 'p1464_pair_at(0xb5,&p146_base.elvss_t,1,22)',
 'p1464_pair_at(0xf4,p146_base.f4,2,0)',
 'p1464_pair_at(0xb4,p146_base.b4,6,0)',
 'p1464_pair_at(0xb4,&p146_base.acl_dim,1,0x0f)',
 'p1464_pair_at(0x55,&p146_base.acl_on,1,0)',
 'p1464_pair_at(0xb8,p146_base.irc,17,18)',
 'p1464_pair_at(0xb8,&p146_base.irc_on,1,0)',
 'p1464_pair_at(0xb1,p146_base.poc1,10,0x06)',
 'p1464_pair_at(0xb8,p146_base.poc2,2,0x53)'
])assert(capture.includes(s),s);
assert(capture.includes('p146_base.bl_valid==P1469_BL_ALL'));
assert(capture.includes('p146_ready|=P146_BL'));
assert(capture.includes('p1271469-capture:'));

const replay=cut(p,'static bool p1469_setbl_step','/* Direct awake capture:');
assert(replay.includes('p1469_selected!=P1469_CAPTURED_SETBL'));
assert(replay.includes('p146_base.bl_valid!=P1469_BL_ALL'));
assert(replay.includes('if(ok)ok=dsim_send(data,len);'));
assert(!replay.includes('p146_init_send(data,len)'));
const ordered=[
 'p1469_setbl_step(0,0,gamma,sizeof(gamma))',
 'p1469_setbl_step(1,0,aor,sizeof(aor))',
 'p1469_setbl_step(2,0,b5,sizeof(b5))',
 'p1469_setbl_step(3,22,elvss_t,sizeof(elvss_t))',
 'p1469_setbl_step(4,0,f4,sizeof(f4))',
 'p1469_setbl_step(5,0,b4,sizeof(b4))',
 'p1469_setbl_step(6,0x0f,acl_dim,sizeof(acl_dim))',
 'p1469_setbl_step(7,0,acl_on,sizeof(acl_on))',
 'p1469_setbl_step(8,18,irc,sizeof(irc))',
 'p1469_setbl_step(9,0,irc_on,sizeof(irc_on))',
 'p1469_setbl_step(10,0x06,poc1,sizeof(poc1))',
 'p1469_setbl_step(11,0x53,poc2,sizeof(poc2))',
 'p1469_setbl_step(12,0,take,sizeof(take))'
];
let last=-1;for(const s of ordered){const i=replay.indexOf(s);assert(i>last,s);last=i;}
assert(replay.includes('p146_applied|=P146_CA|P146_BL'));
assert(replay.includes('else p144_ddic_fenced=true'));

const choose=cut(p,'static uint32_t p1464_choose_profile(void)','static bool p1462_frame_same');
assert(choose.includes('p1469_selected==P1469_CAPTURED_SETBL'));
assert(choose.includes('profile|=P146_BL'));

const selector=cut(p,'static int p1469_restore_sysctl','/* Rev14.6.7: direct Deep recovery');
assert(selector.includes('p146_probe_seq'));
assert(selector.includes('p1469_restore=(uint32_t)v;p1469_selected=p1469_restore'));
assert(selector.includes('static bool p1469_restore_ready(void)'));
// Native C99 rejects an implicit declaration at the earlier direct-power admission.
const readyDecl=p.indexOf('static bool p1469_restore_ready(void);');
const readyCall=p.indexOf('p1469_restore_ready()');
const readyDef=p.indexOf('static bool p1469_restore_ready(void){');
assert(readyDecl>=0&&readyDecl<readyCall&&readyCall<readyDef,'SET_BL readiness must have a static prototype before its first call');

const arm=cut(p,'static int p1467_arm_sysctl','/* Explicit optional vendor qualification');
assert(arm.includes('!p1469_restore_ready()'));

const power=cut(p,'int\nhakios_s6e3ha8_power(bool on)','static int p1278_panel_mode_sysctl');
assert(power.includes('p1469_selected=p1469_restore'));
assert(power.includes('p1463_direct_reason=11'));
assert(power.includes('p1271469: direct repair admitted'));

const wake=cut(p,'static int p1278_power_locked(bool on)','int hakios_s6e3ha8_power(bool on);');
assert(wake.includes('bool full_bl=p1278_off_mode==2 && (p146_profile&P146_BL);'));
assert(wake.includes('full_bl?(p1469_set_bl_replay()?0:EIO)'));

assert(p.includes('p1271469_recovery_stats'));
assert(t.includes('p1271469_revision'));
assert(!p.includes('DISP_RESET')&&!p.includes('panel rail power-cycle'));
console.log('Rev14.6.9 contract: pair-captured live SET_BL state, exact Samsung offsets/order, fail-closed qualification and no blind rail/reset PASS');
