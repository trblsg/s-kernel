import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8');
const cut=(s,a,b)=>{const i=s.indexOf(a),j=s.indexOf(b,i+1);assert(i>=0&&j>i);return s.slice(i,j);};
const hsi=read('drivers/soc/exynos/hakios.exynos_hsi2c.c'),spi=read('drivers/soc/exynos/hakios.exynos_spi.c');
const gov=read('drivers/power/exynos/hakios.exynos_cpufreq.c');
assert(gov.includes('ms<125000u?1:')&&gov.includes('p1598-idle-refuse:')&&gov.includes('clusters[1].temp_mc<64000&&clusters[0].temp_mc<64000'));
assert(hsi.includes('deadline_us(1000000)')&&hsi.includes('deadline_us(100000)'));
assert(spi.includes('deadline_us(10000)')&&spi.includes('n = bus->fifo_bytes / 2'));
const c=`#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
typedef uintptr_t vm_offset_t;
static uint64_t clock_now;
static uint64_t mach_absolute_time(void){clock_now+=26;return clock_now;}
static uint64_t deadline_us(uint64_t us){return clock_now+26*us;}
static unsigned sleeps,profile1601;
unsigned hakios_p1568_requested(void){return profile1601;}
void IOSleep(unsigned ms){sleeps++;clock_now+=26000ull*ms;}
${cut(hsi,'#define CTL ','/* a moment')}
struct hakios_hsi2c {vm_offset_t regs,pins;uint64_t regs_pa,transfers,errors;uint32_t last_error;const char *name;};
static unsigned hread,hwrite,hfifo,hreset,hstop,hcount,hfail;
static uint64_t hbusy_until;
static uint32_t hrd(vm_offset_t r,uint32_t off){
 (void)r;
 if(off==FIFO_STAT){hfifo++;return hread>=hcount?RX_EMPTY|TX_EMPTY:TX_EMPTY;}
 if(off==INT_STAT)return hfail==1?INT_ERRORS:hfail==2?0:INT_DONE;
 if(off==RX_DATA){assert(hread<hcount);return ++hread;}
 if(off==TRANS_STATUS){hstop++;return clock_now<hbusy_until?MASTER_BUSY:0;}
 return 0;
}
static void hwr(vm_offset_t r,uint32_t off,uint32_t val){(void)r;(void)val;if(off==TX_DATA)hwrite++;}
static void hakios_hsi2c_reset(struct hakios_hsi2c *bus){(void)bus;hreset++;}
#define rd hrd
#define wr hwr
${cut(hsi,'struct p1598_hsi_row','uint32_t\nhakios_hsi2c_read_reg(')}
#undef rd
#undef wr
#undef CTL
#undef INT_EN
#undef RX_DATA
#undef TX_DATA
#undef USI_CON
${cut(spi,'#define CH_CFG ','static inline uint32_t\nrd(')}
struct hakios_exynos_spi {vm_offset_t regs;uint32_t fifo_bytes,last_status;uint64_t regs_pa,transfers,errors;const char *name;};
${cut(spi,'static uint32_t\nlevel_mask(','bool\nhakios_exynos_spi_map(')}
static unsigned sn,si,spolls,sflush,sbad,sfail,sempty;
static uint8_t stx[256];
static uint32_t srd(vm_offset_t r,uint32_t off){
 (void)r;
 if(off==STATUS){spolls++;if(sfail)return 0;if(sempty){--sempty;return 0;}if(sbad&&si==0&&sn)return 127u<<15;return (sn-si)<<15;}
 if(off==RX_DATA){assert(si<sn);return stx[si++]^0xa5;}
 return 0;
}
static void swr(vm_offset_t r,uint32_t off,uint32_t val){(void)r;if(off==TX_DATA){assert(sn<32);stx[sn++]=(uint8_t)val;}}
static void flush(struct hakios_exynos_spi *bus){(void)bus;sn=si=0;sflush++;}
#define rd srd
#define wr swr
${cut(spi,'static inline uint32_t p1598_spi_batch','void\nhakios_exynos_spi_report(')}
#undef rd
#undef wr
int main(void){
 struct hakios_hsi2c h={.regs_pa=0x1234,.name="mock-hsi"};
 uint8_t buf[70]={0};hcount=4;
 assert(hakios_hsi2c_message(&h,0x48,true,buf,4,true)==0);
 assert(hread==4&&hfifo==4&&hstop==1&&p1598_hsi[0].saved==1&&buf[3]==4);
 hread=hcount=0;unsigned stop=hstop;assert(hakios_hsi2c_message(&h,0x48,false,buf,3,false)==0);
 assert(hwrite==3&&hstop==stop&&p1598_hsi[0].calls==2);
 hfail=1;h.errors=3;assert(hakios_hsi2c_message(&h,0x48,true,buf,1,true)==INT_ERRORS);
 assert(hreset==1&&p1598_hsi[0].errors==1);
 h.regs_pa=0x104b0000;hfail=2;hcount=hread=0;unsigned sl=sleeps;
 assert(hakios_p1599_touch_probe_message(&h,0x48,false,buf,1,true)==1);
 assert(sleeps>sl&&p1599_touch_sleeps>0&&hreset==2);
 sl=sleeps;assert(hakios_hsi2c_message(&h,0x48,false,buf,1,true)==1&&sleeps==sl);
 h.regs_pa=0x14360000;assert(hakios_p1599_touch_probe_message(&h,0x48,false,buf,1,true)==1&&sleeps==sl);
 h.regs_pa=0x108f0000;hfail=1;hbusy_until=clock_now+26000*20;
 assert(hakios_p1599_camera_scan_message(&h,0x10,buf)==INT_ERRORS&&sleeps>sl&&p1599_camera_stop_sleeps>0);
 hbusy_until=0;hfail=0;
 assert(!p1599_touch_pause(1,52000,0,53000)&&p1599_touch_pause(1,52000,0,104000));
 struct hakios_exynos_spi s={.fifo_bytes=64,.regs_pa=0x1234,.name="mock-spi"};assert(tx_level(&s,3u<<6)==3);
 uint8_t tx[70];for(unsigned i=0;i<70;i++)tx[i]=(uint8_t)i;
 assert(hakios_exynos_spi_transfer(&s,tx,buf,70)==0);
 for(unsigned i=0;i<70;i++)assert(buf[i]==(uint8_t)(tx[i]^0xa5));
 assert(sflush==3&&spolls==6&&p1598_spi_saved==67&&p1599_spi[0].key==0x1234&&p1599_spi[0].saved==67);
 sbad=1;assert(hakios_exynos_spi_transfer(&s,tx,buf,3)==0);assert(si==3);
 sbad=0;assert(hakios_exynos_spi_transfer(&s,NULL,NULL,8)==0&&si==8);
 profile1601=1;s.regs_pa=0x13ac0000;unsigned before=spolls;
 assert(hakios_exynos_spi_transfer(&s,tx,buf,70)==0&&spolls-before==3&&p1601_spi_final_saved==3);
 for(unsigned i=0;i<70;i++)assert(buf[i]==(uint8_t)(tx[i]^0xa5));
 s.regs_pa=0x10470000;before=spolls;
 assert(hakios_exynos_spi_transfer(&s,tx,buf,70)==0&&spolls-before==6&&p1601_spi_final_saved==3);
 profile1601=0;s.regs_pa=0x13ac0000;before=spolls;
 assert(hakios_exynos_spi_transfer(&s,tx,buf,70)==0&&spolls-before==6&&p1601_spi_final_saved==3);
 profile1601=1;sempty=16;before=spolls;unsigned long long gaps0=p1603_spi_gaps;
 assert(hakios_exynos_spi_transfer(&s,tx,buf,4)==0&&spolls-before==17&&p1603_spi_gaps-gaps0==8);
 for(unsigned i=0;i<4;i++)assert(buf[i]==(uint8_t)(tx[i]^0xa5));
 assert(p1603_spi_gap_end(100,1400,4,0)==126&&p1603_spi_gap_end(100,1399,4,0)==100&&p1603_spi_gap_end(100,1400,4,8)==100);
 profile1601=0;sfail=1;s.errors=3;assert(hakios_exynos_spi_transfer(&s,tx,buf,4)!=0&&p1598_spi_errors==1);
 for(unsigned cap=1;cap<=256;cap*=2)for(unsigned level=0;level<=2*cap;level++)for(unsigned rem=0;rem<=cap;rem++){
  unsigned n=p1598_spi_batch(level,rem,cap);assert(n<=rem&&n<=cap);if(level<=cap)assert(n==(level<rem?level:rem));else assert(n==(rem?1u:0u));
 }
 puts("PASS P1598 actual transfer paths: FIFO data, repeated start, STOP, errors, bounded reads");return 0;
}
`;
if(process.argv[2])fs.writeFileSync(process.argv[2],c);
console.log('PASS P1598 bus source contracts');
