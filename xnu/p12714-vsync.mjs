// Exact pinned software notification clock; no scanout/flip/fence changes.
import {readFileSync,writeFileSync} from 'node:fs';
const path=process.argv[2];
let s=readFileSync(path,'utf8');
const edits=[
['void\nIOMobileFramebufferUserClient::armVSync(void)','extern "C" unsigned hakios_p1546_notify_budget(void);\nextern "C" void hakios_p12714_vsync_witness(unsigned,unsigned);\n\nvoid\nIOMobileFramebufferUserClient::armVSync(void)'],
['nanoseconds_to_absolutetime(NSEC_PER_SEC / refreshHz(), &period);\n\tfVSyncTime += period;','/* P12714 notification-only budget: retain physical refresh and lock. */\n    unsigned hz=refreshHz(), budget=hakios_p1546_notify_budget();\n    if(budget && budget<hz)hz=budget;\n    nanoseconds_to_absolutetime(NSEC_PER_SEC / hz, &period);\n\tfVSyncTime += period;'],
['if (sent == kIOReturnSuccess) {\n\t\t\tOSIncrementAtomic(&gVSyncsTold);','unsigned budget=hakios_p1546_notify_budget();\n        hakios_p12714_vsync_witness(budget && budget<refreshHz(),sent==kIOReturnSuccess);\n        if (sent == kIOReturnSuccess) {\n\t\t\tOSIncrementAtomic(&gVSyncsTold);']
];
const count=(h,n)=>h.split(n).length-1;
if(s.includes('P12714 notification-only budget')){
  if(edits.some(([,b])=>count(s,b)!==1))throw Error('P12714 partial or drifted overlay');
}else{
  for(const [a,b] of edits){if(count(s,a)!==1)throw Error('P12714 pinned framebuffer anchor drift: '+a);s=s.replace(a,b);}
  writeFileSync(path,s);
}
console.log('P12714 notification-only budget verified');
