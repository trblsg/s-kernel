import fs from 'node:fs';
import crypto from 'node:crypto';
const file=process.argv[2];
let s=fs.readFileSync(file,'utf8').replace(/\r\n/g,'\n');
const mark='/* P1562 scoped user abort witness */';
const declaration='extern void hakios_p1562_poster_fault(unsigned long long pc, unsigned long long far, unsigned long long lr, unsigned long long sp, unsigned long long fp, unsigned esr, long long code);';
const body=`
\t/* P1562 scoped user abort witness */
\t/* Only unrecovered user aborts. BSD owns process lookup and reporting;
\t * do not import BSD sys/proc.h into the OSFMK translation unit. */
\tif (is_saved_state64(state)) {
\t\thakios_p1562_poster_fault((unsigned long long)get_saved_state_pc(state),
\t\t    (unsigned long long)fault_addr,(unsigned long long)get_saved_state_lr(state),
\t\t    (unsigned long long)get_saved_state_sp(state),(unsigned long long)get_saved_state_fp(state),
\t\t    esr,(long long)codes[0]);
\t}
`;
if(s.includes(mark)){
    if(!s.includes(declaration) || !s.includes(body) || /^\s*#\s*include\s*[<"]sys\/proc\.h[>"]/m.test(s))throw Error('P1562 incompatible previous overlay; restore pinned sleh.c');
    process.exit(0);
}
const hash=crypto.createHash('sha256').update(s).digest('hex');
if(hash!=='b5fe9504aa87b1f1a923b1fe7be40fc451af9ad55eee270a80a19c8caec14d68')throw Error('P1562 unexpected pinned sleh.c '+hash);
const include='#include <sys/errno.h>';
const a=s.indexOf('handle_user_abort(arm_saved_state_t *state, uint32_t esr, vm_offset_t fault_addr,');
const b=s.indexOf('\n\texception_triage(exc, codes, numcodes);',a);
if(a<0||b<0||s.indexOf(include)!==s.lastIndexOf(include))throw Error('P1562 pinned anchors');
s=s.slice(0,b)+body+s.slice(b);
s=s.replace(include,include+'\n'+declaration);
fs.writeFileSync(file,s);
console.log('P1562 pinned user abort witness installed (BSD bridge, no BSD header)');
