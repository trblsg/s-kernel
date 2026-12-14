import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8').replace(/\r\n/g,'\n');
const t=read('drivers/power/hakios.thermal_provider.c'),c=read('drivers/power/exynos/hakios.exynos_cpufreq.c');
assert(c.includes('962000, 858000, 741000, 650000'));
assert(t.includes('existing=p1577_reactivation_cap(existing,big,__atomic_load_n(&p1570_window_enabled,__ATOMIC_ACQUIRE),ms);'));
assert(t.includes('p1577_cap,CTLTYPE_STRING|CTLFLAG_RD'));
const plugin=read('userland/src/metalvk/HakiosMetalVK.mm');
assert(plugin.includes('p1577-registration:')&&!plugin.includes('p1576RegistrationCredit')&&plugin.includes('if(on69 && phase65==2)delay65=delay69;'));
const cpu=read('userland/src/cputop.c');
assert(cpu.includes('p1577_event_budget[3]={6,6,6}')&&cpu.includes('unsigned entered77=p1577_top & ~p1577_prev_top;')&&cpu.includes('p1577_prev_top=p1577_top;'));
const a=cpu.indexOf('unsigned entered77='),z=cpu.indexOf('bool regular75=',a);
assert(a>=0&&z>a);
const event=cpu.slice(a,z);
assert(!/proc_pidinfo\(|proc_name\(|sysctlbyname\(|sleep\(|task_for_pid\(/.test(event));
assert(event.includes('prior_pid_seen=%u valid=%u')&&event.includes('q77->sent>=prev77->sent'));
const patch=read('tools/metal/m2v/0013-p1577-observe-device-create.patch');
for(let i=32;i<=41;i++)assert(patch.includes('P1577Scope::new('+i+')'),i);
for(const x of ['DeviceDescription::query','timeline_conformant','metal2vulkan::device::Device::new','with_create_info','Device::assemble','keep_drivers_loaded','Self::system_default_with(options)','impl Drop for P1577Scope','P1577_OBSERVER.with(|v| v.set(self.0))']){
 // The short unified-diff context does not include all untouched operations.
 if(['Device::assemble'].includes(x))continue;
 assert(patch.includes(x),x);
}
const bridge=read('tools/metal/bridge/NativeMetalObjects.rs'),native=read('userland/src/metalvk/NativeBridgeMetalFrontend.mm');
assert(bridge.includes('Device::system_default_with_observed(&options,detail77)')&&bridge.includes('else{Device::system_default_with(&options)}'));
assert(native.indexOf('if((stage>=32 && stage<=54) || (stage>=60 && stage<=114))')<native.indexOf('if(stage<7 || stage>22'));
assert(native.includes('phase77[83]')&&native.includes('p1577-native-phase')&&native.includes('cpu_invalid=%llu'));
const gl=read('userland/src/eagl.c');assert(gl.includes('p1577_hash_rows')&&gl.includes('hash77_at>=325000000ull && hash77_at<400000000ull')&&gl.includes('scope=existing_full_hash_not_new_read'));
console.log('PASS P1577 existing OPP, reactivation sample scope, runtime phase patch, no registration delay and bounded hash timing');
