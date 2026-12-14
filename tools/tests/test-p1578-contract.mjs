import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8').replace(/\r\n/g,'\n');
const patch=read('tools/metal/m2v/0014-p1578-queue-room-and-assemble.patch');
for(let i=42;i<=54;i++)assert(patch.includes('P1577Scope::new('+i+')'),i);
for(const s of ['self.command_queue78(id, vk_queue, count, false, None)','DEFAULT_MAX_COMMAND_BUFFER_COUNT, true, observer','if !defer_room {','self.take_device_sampler();','self.make_texture_pool();','self.keep_room();','room_prepared78: AtomicBool::new(!defer_room)','!crate::exit_guard::in_host_step()','self.0.device.keep_room();','self.0.room_prepared78.store(true, Ordering::Release)','let slot = self.slot()?;','primer.batch(queue_family, queues, has.timestamps)','primer.objects(queue_family, has.device_addresses)','primer.generated(commands)','primer.sparse(queues, has.sparse_binding)','device.device_wait_idle()'])assert(patch.includes(s),s);
const bridge=read('tools/metal/bridge/NativeMetalObjects.rs'),native=read('userland/src/metalvk/NativeBridgeMetalFrontend.mm');
assert(bridge.includes('new_command_queue_observed78(observer).map_err(e("queue"))?'));
assert(bridge.includes('new_command_queue().map_err(e("queue"))?'));
assert(native.includes('trace76?nmb_queue_new_observed78(gDevice,p1578QueueObserver):nmb_queue_new(gDevice)'));
assert(native.includes('unsigned trace76=p1575Collections()?++p1576QueueIds:0;if(trace76>16)trace76=0;'));
assert(native.includes('phase77[83]')&&native.includes('(stage>=32 && stage<=54) || (stage>=60 && stage<=114)')&&native.includes('p1578-native-phase'));
assert(native.includes('p1578WarmRows.fetch_add(1,std::memory_order_relaxed)>=64'));
const cc=read('drivers/power/max77705/hakios.max77705.c');
const i=cc.indexOf('static uint64_t p1578_cc_counts'),j=cc.indexOf('static void p1552_cc_observe(',i);
assert(i>=0&&j>i);
const body=cc.slice(i,j);
assert(!/locked_read\(|write8\(|read8\(|p1553_irq_drain\(/.test(body));
assert(cc.includes('if(profile68 && (watch || passive))p1578_cc_observe(raw,bc,cc,now68);'));
assert(cc.includes('p1578_cc_stats,CTLTYPE_STRING|CTLFLAG_RD'));
if(process.argv[2])fs.writeFileSync(process.argv[2],`
#include <cassert>
#include <cstdint>
#include <cstdio>
static unsigned p1553_irq_block;
`+body+`
int main(){
 const uint8_t cc[4]={0,8,0,7},other[4]={0x51,8,0,7};
 p1578_cc_observe(false,0x82,cc,1);
 p1578_cc_observe(true,0x82,cc,2);
 p1553_irq_block=1;p1578_cc_observe(true,0x82,cc,3);
 p1553_irq_block=0;p1578_cc_observe(true,0x82,cc,4);
 p1578_cc_observe(true,0x82,other,5);
 p1578_cc_observe(true,0x81,cc,6);
 assert(p1578_cc_counts[0]==1&&p1578_cc_counts[1]==5);
 assert(p1578_cc_counts[2]==3&&p1578_cc_counts[3]==1&&p1578_cc_counts[4]==2);
 assert(p1578_cc_counts[5]==1&&p1578_cc_counts[6]==2);
 assert(p1578_cc_first==2&&p1578_cc_last==4);
 puts("PASS P1578 raw CC classification, blocked/unblocked and transition accounting");
}
`);
console.log('PASS P1578 bounded queue deferral, nested observer and raw CC source contract');
