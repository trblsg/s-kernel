const fs=require('fs'),path=require('path'),assert=require('assert');
const root=path.join(__dirname,'../..');
const p=fs.readFileSync(path.join(root,'drivers/display/panel/hakios.s6e3ha8.c'),'utf8').replace(/\r\n/g,'\n');
const t=fs.readFileSync(path.join(root,'drivers/power/hakios.thermal_provider.c'),'utf8').replace(/\r\n/g,'\n');
const stock=fs.readFileSync(path.join(root,'.p545-tools/p1278-reference/s6e3ha8_star_a3_s0_panel.h'),'utf8').replace(/\r\n/g,'\n');
function cut(s,a,b){const i=s.indexOf(a),j=s.indexOf(b,i+1);assert(i>=0&&j>i,a);return s.slice(i,j)}

assert(p.includes('enum { P1468_STOCK_SHORT=0,P1468_LEGACY_REPRIME=1,P1468_STOCK_LONG2=2 }'));
assert(p.includes('static uint32_t p1468_variant=P1468_STOCK_SHORT,p1468_selected=P1468_STOCK_SHORT'));

const selector=cut(p,'static int p1468_variant_sysctl','/* Rev14.6.7: direct Deep recovery');
assert(selector.includes('p1271468_variant'));
assert(selector.includes('if(v<P1468_STOCK_SHORT || v>P1468_STOCK_LONG2)return EINVAL;'));
assert(selector.includes('p1467_direct_armed || p1463_attempted'));
assert(selector.includes('p1468_variant=(uint32_t)v;p1468_selected=p1468_variant;'));

const choose=cut(p,'static uint32_t p1464_choose_profile(void)','static bool p1462_frame_same');
assert(choose.includes('uint32_t profile=P146_DSU|P146_SHORT;'));
assert(choose.includes('p1468_selected==P1468_STOCK_LONG2'));
assert(choose.includes('profile&=~P146_SHORT'));

const power=cut(p,'int\nhakios_s6e3ha8_power(bool on)','static int p1278_panel_mode_sysctl');
assert(power.includes('p1278_mode=2;p1468_selected=p1468_variant;p146_profile=p1464_choose_profile();'));
assert(power.includes('p1271468: direct repair admitted'));
assert(power.indexOf('p1468_selected=p1468_variant')<power.indexOf('p1464_choose_profile()'));

const area=cut(p,'static bool p1278_full_area(void)','/* Direct awake capture:');
assert(area.includes('bool direct_stock=p1463_direct && p1468_selected!=P1468_LEGACY_REPRIME;'));
assert(area.includes('if(dsu && !direct_stock)'));
assert(area.includes('p1463_direct?p1463_dsc_reprime():p1278_dsc_decoder()'));
assert(area.includes('}else if(direct_stock){\n        p1463_reprime=0;'));
const scaler=area.indexOf('dsim_send(key2,sizeof(key2)) && dsim_send(scaler,sizeof(scaler))');
const stockGeometry=area.indexOf('if(direct_stock && dsu)');
assert(scaler>=0&&stockGeometry>scaler);
assert(area.includes('if(p1468_selected==P1468_LEGACY_REPRIME)p1468_legacy_replays++;'));
assert(area.includes('else p1468_stock_replays++;'));

const wake=cut(p,'static int p1278_power_locked(bool on)','int hakios_s6e3ha8_power(bool on);');
assert(wake.includes('if(replay)replay=p1278_dsc_decoder(); /* COMP + PPS before 11 */'));
assert(wake.indexOf('p1278_dsc_decoder()')<wake.indexOf('dsim_send(out,sizeof(out))'));
assert(wake.indexOf('IOSleep(120)')<wake.indexOf('p1278_full_area()'));

const init=cut(stock,'static void *star_a3_s0_init_cmdtbl[] = {','static void *star_a3_s0_metal_init_cmdtbl[]');
assert(init.indexOf('star_a3_s0_dsc')<init.indexOf('star_a3_s0_sleep_out'));
assert(init.indexOf('star_a3_s0_pps')<init.indexOf('star_a3_s0_sleep_out'));
assert(init.indexOf('star_a3_s0_sleep_out')<init.indexOf('star_a3_s0_scaler'));
assert(init.indexOf('star_a3_s0_scaler')<init.indexOf('star_a3_s0_caset'));
assert(init.indexOf('star_a3_s0_caset')<init.indexOf('star_a3_s0_paset'));

assert(p.includes('p1271468_recovery_stats'));
assert(t.includes('p1271468_revision'));
assert(p.includes('default variant0 stock-faithful post11 + SHORT'));
assert(!area.includes('0xb5')&&!area.includes('0xf4'));
console.log('Rev14.6.8 contract: runtime variant frozen before arm; stock post11 omits second COMP/PPS, legacy reprime retained, no-SHORT isolated PASS');
