const fs=require('fs'),path=require('path'),assert=require('assert');
const root=path.join(__dirname,'../..'),src=fs.readFileSync(path.join(root,'drivers/display/panel/hakios.s6e3ha8.c'),'utf8');
const a=src.indexOf('static bool p1278_full_area(void)'),b=src.indexOf('/* Rev14.6.9: replay the exact live PANEL_SET_BL state',a);assert(a>=0&&b>a&&process.argv.length===3);
fs.writeFileSync(process.argv[2],String.raw`
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
enum {P146_FFC=1,P146_CA=2,P146_SHORT=4,P146_DSU=8};
enum {P1468_STOCK_SHORT=0,P1468_LEGACY_REPRIME=1,P1468_STOCK_LONG2=2};
static uint32_t p146_profile,p146_applied,p1463_reprime,p1468_selected;
static uint32_t p1468_stock_replays,p1468_legacy_replays;
static unsigned n,fail_at,short_calls;
static uint8_t cmds[40];
static bool note(unsigned c){assert(n<sizeof(cmds));cmds[n++]=(uint8_t)c;return n!=fail_at;}
static bool p1463_direct;
static bool p1463_dsc_reprime(void){p1463_reprime=1;return note(0x07)&&note(0x07)&&note(0x0a);}
static bool p1278_dsc_decoder(void){return note(0x07)&&note(0x0a);}
static bool dsim_send(const uint8_t *p,unsigned len){assert(len);return note(p[0]);}
static bool p146_init_send(const uint8_t *p,unsigned len){assert(len==2);if(p146_profile&P146_SHORT)short_calls++;return note(p[0]);}
static bool p144_sync_replay(void){return note(0xee);}
`+src.slice(a,b)+String.raw`
static void reset(unsigned profile,unsigned variant,unsigned fail,bool direct){
 n=0;fail_at=fail;short_calls=0;p146_profile=profile;p146_applied=0;p1463_reprime=0;
 p1468_selected=variant;p1468_stock_replays=p1468_legacy_replays=0;p1463_direct=direct;memset(cmds,0,sizeof(cmds));
}
int main(void){
 static const uint8_t init[]={0xf0,0xba,0xf0,0x2a,0x2b,0x9f,0x1a,0x35,0x9f,0xee};
 static const uint8_t dsu[]={0x07,0x0a,0x2a,0x2b,0xf0,0xba,0xf0,0x9f,0x1a,0x35,0x9f,0xee};
 static const uint8_t stock[]={0xf0,0xba,0xf0,0x2a,0x2b,0x9f,0x1a,0x35,0x9f,0xee};
 static const uint8_t legacy[]={0x07,0x07,0x0a,0x2a,0x2b,0xf0,0xba,0xf0,0x9f,0x1a,0x35,0x9f,0xee};

 reset(0,0,0,false);assert(p1278_full_area()&&n==sizeof(init)&&!memcmp(cmds,init,n)&&!p146_applied);
 reset(8,0,0,false);assert(p1278_full_area()&&n==sizeof(dsu)&&!memcmp(cmds,dsu,n)&&p146_applied==8);

 reset(12,P1468_STOCK_SHORT,0,true);
 assert(p1278_full_area()&&n==sizeof(stock)&&!memcmp(cmds,stock,n)&&p146_applied==12);
 assert(p1463_reprime==0&&p1468_stock_replays==1&&p1468_legacy_replays==0&&short_calls==1);

 reset(12,P1468_LEGACY_REPRIME,0,true);
 assert(p1278_full_area()&&n==sizeof(legacy)&&!memcmp(cmds,legacy,n)&&p146_applied==12);
 assert(p1463_reprime==1&&p1468_stock_replays==0&&p1468_legacy_replays==1&&short_calls==1);

 reset(8,P1468_STOCK_LONG2,0,true);
 assert(p1278_full_area()&&n==sizeof(stock)&&!memcmp(cmds,stock,n)&&p146_applied==8);
 assert(p1463_reprime==0&&p1468_stock_replays==1&&p1468_legacy_replays==0&&short_calls==0);

 for(unsigned i=1;i<=sizeof(stock);i++){
  reset(12,P1468_STOCK_SHORT,i,true);
  assert(!p1278_full_area()&&p1468_stock_replays==0&&p1468_legacy_replays==0);
 }
 for(unsigned i=1;i<=sizeof(legacy);i++){
  reset(12,P1468_LEGACY_REPRIME,i,true);
  assert(!p1278_full_area()&&p1468_stock_replays==0&&p1468_legacy_replays==0);
 }
 puts("Rev14.6.8 area replay: stock post11 has no second COMP/PPS; legacy reprime and no-SHORT variants isolated PASS");
 return 0;
}
`);
