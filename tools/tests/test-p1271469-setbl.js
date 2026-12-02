const fs=require('fs'),path=require('path'),assert=require('assert');
const root=path.join(__dirname,'../..');
const src=fs.readFileSync(path.join(root,'drivers/display/panel/hakios.s6e3ha8.c'),'utf8');
assert(process.argv.length===3);
const a=src.indexOf('static bool p1469_setbl_step');
const b=src.indexOf('/* Direct awake capture:',a);
assert(a>=0&&b>a);
const fn=src.slice(a,b);
const pre=String.raw`
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define HA8_CA 34
#define REG_GAMMA 0xca
#define REG_AOR 0xb1
enum {P146_FFC=1,P146_CA=2,P146_SHORT=4,P146_DSU=8,P146_BL=16};
enum {P1469_BL_B5=1u<<0,P1469_BL_ELVSS_T=1u<<1,P1469_BL_F4=1u<<2,P1469_BL_B4=1u<<3,P1469_BL_ACL_DIM=1u<<4,P1469_BL_ACL_ON=1u<<5,P1469_BL_IRC=1u<<6,P1469_BL_IRC_ON=1u<<7,P1469_BL_POC1=1u<<8,P1469_BL_POC2=1u<<9,P1469_BL_ALL=(1u<<10)-1};
enum {P1469_BASELINE=0,P1469_CAPTURED_SETBL=1};
struct p146_ddic {uint32_t valid,bl_valid;uint8_t status[5],ca[HA8_CA],aor[2],ffc[5];uint8_t b5[3],elvss_t,f4[2],b4[6],acl_dim,acl_on,irc[17],irc_on,poc1[10],poc2[2];};
static struct p146_ddic p146_base;
static uint32_t p1469_selected,p146_profile,p146_ready,p146_applied,p1469_setbl_runs,p1469_setbl_steps,p1469_setbl_failed;
static int p146_base_level;
static bool p144_ddic_fenced;
struct op {uint8_t kind,cmd,off,len;uint8_t data[40];};
static struct op ops[64];static unsigned nop;
static void rec(uint8_t kind,uint8_t cmd,uint8_t off,const uint8_t *p,unsigned n){
 assert(nop<64);ops[nop].kind=kind;ops[nop].cmd=cmd;ops[nop].off=off;ops[nop].len=(uint8_t)n;
 if (p && n) {
  memcpy(ops[nop].data, p, n);
 }
 nop++;
}
static bool dsim_packet(uint32_t h,const uint8_t *p,unsigned n){
 assert(!p&&!n);assert((h&255u)==0x15u);assert(((h>>8)&255u)==0xb0u);
 rec(1,0xb0,(uint8_t)(h>>16),NULL,0);return true;
}
static bool dsim_send(const uint8_t *p,uint32_t n){assert(p&&n);rec(2,p[0],0,p,n);return true;}
static void say(const char *f,...){(void)f;}
`;
const post=String.raw`
static void fill(void){
 memset(&p146_base,0,sizeof(p146_base));memset(ops,0,sizeof(ops));nop=0;
 p1469_selected=P1469_CAPTURED_SETBL;p146_profile=P146_BL|P146_CA|P146_FFC|P146_DSU|P146_SHORT;
 p146_ready=P146_BL|P146_CA|P146_FFC;p146_applied=0;p146_base.bl_valid=P1469_BL_ALL;p146_base_level=70;
 for(unsigned i=0;i<HA8_CA;i++)p146_base.ca[i]=(uint8_t)(0x20+i);
 p146_base.aor[0]=0x0a;p146_base.aor[1]=0x9a;
 p146_base.b5[0]=0x19;p146_base.b5[1]=0xdc;p146_base.b5[2]=0x22;p146_base.elvss_t=0x0c;
 p146_base.f4[0]=0xeb;p146_base.f4[1]=0x17;
 for(unsigned i=0;i<6;i++)p146_base.b4[i]=(uint8_t)(0x40+i);
 p146_base.acl_dim=0x20;p146_base.acl_on=0;
 for(unsigned i=0;i<17;i++)p146_base.irc[i]=(uint8_t)(0x60+i);
 p146_base.irc_on=0x15;
 for(unsigned i=0;i<10;i++)p146_base.poc1[i]=(uint8_t)(0x80+i);
 p146_base.poc2[0]=0x0f;p146_base.poc2[1]=0xff;
 p1469_setbl_runs=p1469_setbl_steps=p1469_setbl_failed=0;p144_ddic_fenced=false;
}
int main(void){
 fill();assert(p1469_set_bl_replay());
 assert(p1469_setbl_runs==1&&p1469_setbl_steps==0x1fff&&p1469_setbl_failed==0);
 assert((p146_applied&(P146_CA|P146_BL))==(P146_CA|P146_BL)&&!p144_ddic_fenced);
 /* key2, then 13*(B0+command), origin B0, close2 */
 assert(nop==29);assert(ops[0].kind==2&&ops[0].cmd==0xf0);
 static const uint8_t off[]={0,0,0,22,0,0,0x0f,0,18,0,0x06,0x53,0};
 static const uint8_t cmd[]={0xca,0xb1,0xb5,0xb5,0xf4,0xb4,0xb4,0x55,0xb8,0xb8,0xb1,0xb8,0xf7};
 for(unsigned i=0;i<13;i++){
  unsigned j=1+i*2;assert(ops[j].kind==1&&ops[j].off==off[i]);
  assert(ops[j+1].kind==2&&ops[j+1].cmd==cmd[i]);
 }
 assert(ops[27].kind==1&&ops[27].off==0);assert(ops[28].kind==2&&ops[28].cmd==0xf0);
 assert(ops[2].len==35&&ops[2].data[1]==0x20);
 assert(ops[4].len==3&&ops[4].data[1]==0x0a&&ops[4].data[2]==0x9a);
 assert(ops[18].len==18&&ops[18].data[1]==0x60);
 assert(ops[24].len==3&&ops[24].data[1]==0x0f&&ops[24].data[2]==0xff);
 fill();p146_base.bl_valid&=~P1469_BL_POC2;assert(!p1469_set_bl_replay()&&nop==0);
 fill();p146_ready&=~P146_BL;assert(!p1469_set_bl_replay()&&nop==0);
 puts("Rev14.6.9 full SET_BL replay: exact 13-step order/GPARA offsets, captured payloads and fail-closed admission PASS");
 return 0;
}
`;
fs.writeFileSync(process.argv[2],pre+fn+post);
