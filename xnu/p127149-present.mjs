// Exact overlay of pinned cb31ff1, after p12714-vsync. No queue/fence
// semantics changed. Only idle flip poll wait; a queued swap is still
// retired by the existing phase2 cancellation code.
import {readFileSync,writeFileSync} from 'node:fs';
const path=process.argv[2];
let s=readFileSync(path,'utf8').replace(/\r\n/g,'\n');
const edits=[
['extern "C" unsigned hakios_p1271462_xnu_api(void){return 1462;}',
'extern "C" unsigned hakios_p149_present_token(void);\nextern "C" void hakios_p149_present_signal(void);\nextern "C" bool hakios_p149_present_wait(unsigned);\nextern "C" unsigned hakios_p1271462_xnu_api(void){return 1462;}'],
['\tfSwapsWaiting++;\n\tIOLockWakeup(fSwapLock, fSwap, true);',
'\tfSwapsWaiting++;\n\thakios_p149_present_signal();\n\tIOLockWakeup(fSwapLock, fSwap, true);'],
['\t\t\t\t\tIOLockUnlock(fSwapLock);\n                    {\n                        P1462PresentLease lease;',
'\t\t\t\t\tunsigned p149token=hakios_p149_present_token();\n\t\t\t\t\tIOLockUnlock(fSwapLock);\n                    {\n                        P1462PresentLease lease;'],
['}else IOSleep(50);\n                    }\n\t\t\t\t\tIOLockLock(fSwapLock);',
'}else if(!hakios_p149_present_wait(p149token)) IOSleep(50);\n                    }\n\t\t\t\t\tIOLockLock(fSwapLock);']
];
// declarations must also be visible at swap enqueue (before presenter).
edits[0]=['void\nIOMobileFramebuffer::presenterMain(void * self, wait_result_t result __unused)', 'void\nIOMobileFramebuffer::presenterMain(void * self, wait_result_t result __unused)'];
// Use a single declaration before the early enqueue function.
edits[0]=['/* the refresh notifications sent (vsync()), all user clients together: for fps_log */','extern "C" unsigned hakios_p149_present_token(void);\nextern "C" void hakios_p149_present_signal(void);\nextern "C" bool hakios_p149_present_wait(unsigned);\n/* the refresh notifications sent (vsync()), all user clients together: for fps_log */'];
const count=(h,n)=>h.split(n).length-1;
if(s.includes('unsigned p149token=')){
 if(edits.some(([,b])=>count(s,b)!==1))throw Error('P127149 partial/drifted overlay');
}else{
 for(const [a,b] of edits){if(count(s,a)!==1)throw Error('P127149 pinned anchor drift: '+a);s=s.replace(a,b);}
 writeFileSync(path,s);
}
console.log('P127149 idle flip event wait overlay verified');
