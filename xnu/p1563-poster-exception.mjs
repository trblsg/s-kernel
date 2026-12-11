import fs from 'node:fs';
import crypto from 'node:crypto';
const file=process.argv[2];
let s=fs.readFileSync(file,'utf8').replace(/\r\n/g,'\n');
const mark='/* P1563 scoped exception delivery witness */';
const decl='extern unsigned hakios_p1563_requested(void);';
const body=`
	/* P1563 scoped exception delivery witness */
	/* Existing XNU trace owns the faulting thread registers and USB log.
	 * Independent of systrace; no user copyin, stack walk or signal changes. */
	if (thread == current_thread() && hakios_p1563_requested()) {
		static unsigned p1563_exception_rows;
		task_t target = get_threadtask(thread);
		const arm_saved_state_t *saved = get_user_regs(thread);
		struct proc *p = target == kernel_task ? NULL : get_bsdtask_info(target);
		const char *name = p ? proc_name_address(p) : NULL;
		if (name && (!strcmp(name,"PridePosterExtension") || !strcmp(name,"PridePosterExte")) &&
		    saved && is_saved_state64(saved) &&
		    __atomic_load_n(&p1563_exception_rows,__ATOMIC_RELAXED)<16u &&
		    __atomic_fetch_add(&p1563_exception_rows,1u,__ATOMIC_RELAXED)<16u) {
			ut_say("p1563-poster-exception: pid=%d tid=%llu exception=%d count=%u code=%llx subcode=%llx pc=%llx lr=%llx sp=%llx fp=%llx scope=exception_delivery_before_handler\\n",
			    proc_pid(p),(unsigned long long)thread_tid(thread),exception,(unsigned)count,
			    (unsigned long long)(count>0 && code?code[0]:0),(unsigned long long)(count>1 && code?code[1]:0),
			    (unsigned long long)get_saved_state_pc(saved),(unsigned long long)get_saved_state_lr(saved),
			    (unsigned long long)get_saved_state_sp(saved),(unsigned long long)get_saved_state_fp(saved));
		}
	}
`;
if(s.includes(mark)){
 if(!s.includes(decl)||!s.includes(body))throw Error('P1563 incompatible exception overlay');
 process.exit(0);
}
const hash=crypto.createHash('sha256').update(s).digest('hex');
if(hash!=='49649530466c5ffbf88e1127248b5589306dd637273a60c9a7ff52d8a5bdf0ac')throw Error('P1563 unexpected pinned user_exception_trace.c '+hash);
const anchor='extern char *proc_name_address(struct proc *p);';
const gate='\tif (!user_exception_trace_enabled || thread != current_thread()) {';
if(s.indexOf(anchor)<0 || s.indexOf(anchor)!==s.lastIndexOf(anchor) || s.indexOf(gate)<0 || s.indexOf(gate)!==s.lastIndexOf(gate))throw Error('P1563 anchors');
s=s.replace(anchor,anchor+'\n'+decl).replace(gate,body+'\n'+gate);
fs.writeFileSync(file,s);
console.log('P1563 pinned scoped exception trace installed');
