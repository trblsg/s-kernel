import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8').replace(/\r\n/g,'\n');
const cut=(s,a,b)=>{const i=s.indexOf(a),j=s.indexOf(b,i+1);assert(i>=0&&j>i);return s.slice(i,j);};
const bt=read('drivers/bluetooth/bcm4361/hakios.bcm4361_bt.c');
const hap=read('drivers/power/max77705/hakios.max77705.c');
const lx=read('drivers/wifi/lx/hakios.lx.c'),pci=read('wifi/lx/brcmfmac/lx_pci.c'),base=read('wifi/lx/src/lx_base.c');
const abox=read('drivers/audio/abox/hakios.exynos_abox.c'),ssp=read('drivers/input/ssp/hakios.ssp.c');
const gov=read('drivers/power/exynos/hakios.exynos_cpufreq.c');
for(const x of ['wanted && owner && !p127_bt_fault','p127_bt_rx_ready()','UMCON_AFC','UFSTAT_RX_FULL','rx_errors','p127_bt_fallback();sleep_ms(1)','clock_interval_to_deadline(8,NSEC_PER_MSEC','!p1600_bt_wanted()','p127_bt_detach()'])assert(bt.includes(x),x);
for(const x of ['!motor_on && !wanted && p1600_haptic_event()','thread_wakeup((event_t)&heard_us)','assert_wait_deadline((event_t)&heard_us','100ULL*NSEC_PER_MSEC','HAPTIC_MAX_MS * 1000ull','delay_for_interval(2, NSEC_PER_MSEC)'])assert(hap.includes(x),x);
assert(hap.indexOf('assert_wait_deadline((event_t)&heard_us')<hap.indexOf('uint64_t latest=__atomic_load_n(&heard_us'));
assert(lx.includes('hakios_p126_active(P126_WIFI_WORK)||hakios_p1568_requested()'));
assert(lx.includes('p1600-lx: tid=')&&lx.includes('lx_os_tell(identity1600)'));
assert(base.includes('lx_os_sleep(queue,lx_os_option("p126_worker_wait") ? 100000000ull : SLICE_NS)')&&base.includes('lx_os_wakeup(queue)'));
for(const x of ['ms==2 && lx_brcmf_reached(5)','!lx_os_option("p148_wifi_backoff")','restore_pending || __atomic_load_n(&lp.exp_fault','r==IRQ_NONE','p1600_empty=0;'])assert(pci.includes(x),x);
for(const x of ['hakios_p126_audio_get()==1','sink_head==sink_tail && !amp_running && !hp_on && !hp_want','!hakios_audio_input_wanted()','p148_capture_idle()','dma==&bypass_dma','RDMA_PROGRESS,0,DMA_STOP_US','p127_abox_resume()','area_kept=true;return false'])assert(abox.includes(x),x);
for(const x of ['if (host_req())','idle_us==500 && deadline>now && deadline-now>=52000ull','delay_for_interval(idle_us,NSEC_PER_USEC)','if(cmd!=GNSS_WAIT_READABLE || (!hakios_p126_active(P126_GNSS) && !hakios_p1568_requested()))','if(!ms || ms>100)return EINVAL','msleep(&gnss_head,&shub_lock,PZERO|PCATCH','wakeup(&gnss_head)'])assert(ssp.includes(x),x);
assert(gov.includes('for(unsigned rank=0;rank<32;rank++)'));
const c=`#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#define P127_BT 512u
#define P126_HAPTIC 1u
static unsigned mode,profile,lease;
static unsigned hakios_p127_mode(void){return mode;}
static unsigned hakios_p1568_requested(void){return profile;}
static unsigned hakios_p126_active(unsigned bit){return lease&bit;}
${cut(bt,'static bool p1600_bt_wanted(void){','void hakios_p1600_bt_report')}
${cut(hap,'static bool p1600_haptic_event(void){','void hakios_p1600_haptic_report')}
${cut(pci,'static unsigned\np1600_poll_interval(','static void\npoller(')}
int main(void){
 assert(!p1600_bt_wanted()&&!p1600_haptic_event());
 profile=1;assert(p1600_bt_wanted()&&p1600_haptic_event());profile=0;
 mode=P127_BT;assert(p1600_bt_wanted()&&!p1600_haptic_event());mode=0;lease=P126_HAPTIC;assert(!p1600_bt_wanted()&&p1600_haptic_event());
 unsigned streak=0;
 for(unsigned i=0;i<49;i++)assert(p1600_poll_interval(2,1,1,0,&streak)==2);
 assert(p1600_poll_interval(2,1,1,0,&streak)==4);
 for(unsigned i=0;i<10000;i++)assert(p1600_poll_interval(2,1,1,0,&streak)==4&&streak==50);
 assert(p1600_poll_interval(2,1,0,0,&streak)==2&&streak==0);
 streak=50;assert(p1600_poll_interval(2,1,1,1,&streak)==2&&streak==0);
 streak=50;assert(p1600_poll_interval(2,0,1,0,&streak)==2&&streak==0);
 streak=50;assert(p1600_poll_interval(7,1,1,0,&streak)==7&&streak==0);
 puts("PASS P1600 extracted profile and WiFi quiet cadence");return 0;
}
`;
if(process.argv[2])fs.writeFileSync(process.argv[2],c);
console.log('PASS P1600 driver admission and preserved fallback source contracts');
