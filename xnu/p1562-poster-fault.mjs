import fs from 'node:fs';
import crypto from 'node:crypto';
const file=process.argv[2];
let s=fs.readFileSync(file,'utf8').replace(/\r\n/g,'\n');
const mark='/* P1562 scoped user abort witness */';
if(s.includes(mark))process.exit(0);
const hash=crypto.createHash('sha256').update(s).digest('hex');
if(hash!=='b5fe9504aa87b1f1a923b1fe7be40fc451af9ad55eee270a80a19c8caec14d68')throw Error('P1562 unexpected pinned sleh.c '+hash);
const include='#include <sys/errno.h>';
const a=s.indexOf('handle_user_abort(arm_saved_state_t *state, uint32_t esr, vm_offset_t fault_addr,');
const b=s.indexOf('\n\texception_triage(exc, codes, numcodes);',a);
if(a<0||b<0||s.indexOf(include)!==s.lastIndexOf(include))throw Error('P1562 pinned anchors');
const body=`
\t/* P1562 scoped user abort witness */
\t/* Only an unrecovered user abort, never ordinary resolved VM faults.
\t * No copyin, unwind, signal override, task modification or recovery. */
\tif (hakios_p1562_requested()) {
\t\tstatic unsigned p1562_fault_rows;
\t\tchar name[64] = {0};
\t\tproc_selfname(name, sizeof(name));
\t\tif ((!strcmp(name,"PridePosterExtension") || !strcmp(name,"PridePosterExte")) &&
\t\t    __atomic_fetch_add(&p1562_fault_rows,1u,__ATOMIC_RELAXED)<16u) {
\t\t\tprintf("p1562-poster-fault: pid=%d pc=%llx far=%llx lr=%llx sp=%llx fp=%llx esr=%x code=%lld scope=user_abort_before_exception\\n",
\t\t\t    proc_selfpid(),(unsigned long long)get_saved_state_pc(state),
\t\t\t    (unsigned long long)fault_addr,(unsigned long long)get_saved_state_lr(state),
\t\t\t    (unsigned long long)get_saved_state_sp(state),(unsigned long long)get_saved_state_reg(state,29),
\t\t\t    esr,(long long)codes[0]);
\t\t}
\t}
`;
s=s.slice(0,b)+body+s.slice(b);
s=s.replace(include,include+'\n#include <sys/proc.h>\nextern unsigned hakios_p1562_requested(void);');
fs.writeFileSync(file,s);
console.log('P1562 pinned user abort witness installed');
