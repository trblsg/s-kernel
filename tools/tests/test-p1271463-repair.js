const fs=require('fs'),path=require('path'),assert=require('assert');
const root=path.join(__dirname,'../..');
const s=fs.readFileSync(path.join(root,'drivers/display/panel/hakios.s6e3ha8.c'),'utf8');
const a=s.indexOf('static bool p1463_dsc_reprime(void)'),b=s.indexOf('/* Exact S0/S1 init table.',a);
assert(a>=0&&b>a&&process.argv.length===3);
assert(s.includes('p1468_selected=p1468_variant;p1469_selected=p1469_restore;'));
assert(s.includes('p1463_direct && p1463_attempted'));
assert(s.includes('if(p143_review_pending || (v && p1463_direct))'));
assert(s.includes('if(!locked && (p1463_brightness_blocked || p147_shallow_blocked))'));
assert(s.includes('sleepout=started && dsim_send(out,sizeof(out));'));
assert(s.includes('!hakios_p1271463_thermal_stopped() && hakios_p1271463_power_idle()'));
assert(s.includes('p1463_direct_reason=5;p1277_panel_retire();fresh_disarm();'));
const cpu=fs.readFileSync(path.join(root,'drivers/power/exynos/hakios.exynos_cpufreq.c'),'utf8');
assert(cpu.includes('p1277_auto_permission=!p1463_repair_boot'));
fs.writeFileSync(process.argv[2],`#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hakios.p1278_panel.h"
static unsigned p1463_reprime,n,fail_at;
static bool idle;
static uint32_t cmds[8];
static bool note(uint32_t c){assert(n<8);cmds[n++]=c;return n!=fail_at;}
static bool p1278_fifo_idle(void){return idle;}
static bool dsim_send(const uint8_t *p,unsigned len){assert(len==3&&p[0]==0x9f);return note(p[1]);}
static bool dsim_packet(uint32_t h,const uint8_t *p,unsigned len){
 if((h&255)==0x0a){assert(len==128&&p==p1278_wqhd_pps&&h==(0x0au|(128u<<8)));}
 else assert(!p&&!len);
 return note(h);
}
`+s.slice(a,b)+`
static void reset(unsigned fail,bool f){n=0;fail_at=fail;idle=f;p1463_reprime=0;}
int main(void){
 const uint32_t want[]={0xa5,0x07,0x107,0x800a,0x5a};
 reset(0,true);assert(p1463_dsc_reprime()&&p1463_reprime==1&&n==5&&!memcmp(cmds,want,sizeof(want)));
 for(unsigned i=1;i<=5;i++){reset(i,true);assert(!p1463_dsc_reprime()&&p1463_reprime==2);}
 reset(0,false);assert(!p1463_dsc_reprime()&&p1463_reprime==2&&n==4);
 puts("Rev1463 actual DSC disable/enable/PPS sequence, failure propagation and direct admission contracts PASS");
 return 0;
}
`);
