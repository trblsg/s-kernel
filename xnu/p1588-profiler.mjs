// Exact pinned XNU, after P1562 overlay for sleh.c. No policy change.
import fs from 'node:fs';
import crypto from 'node:crypto';
const [sys,irq,ipc,vfs]=process.argv.slice(2);
const sha=s=>crypto.createHash('sha256').update(s).digest('hex');
function patch(file,pin,edits,restore=[]){
 let s=fs.readFileSync(file,'utf8').replace(/\r\n/g,'\n');
 const done=s.includes(edits[0][1]);
 let base=s;
 if(done)for(const [a,b] of edits){if(base.split(b).length!==2)throw Error('incomplete P1588 '+file);base=base.replace(b,a);}
 for(const [a,b] of restore){if(base.split(b).length!==2)throw Error('missing prior overlay '+file);base=base.replace(b,a);}
 if(sha(base)!==pin)throw Error('P1588 unexpected pinned source '+file+' '+sha(base));
 if(done){console.log('P1588 already exact '+file);return;}
 for(const [a,b] of edits){if(s.split(a).length!==2)throw Error('P1588 ambiguous anchor '+file);s=s.replace(a,b);}
 fs.writeFileSync(file,s);console.log('P1588 installed '+file);
}
patch(sys,'17a6e108b75b22530a5986d06c7e6e71e5911fb0731de3565df1dc698aee43dc',[
 ['#include <sys/hakios.systrace.h>','#include <sys/hakios.systrace.h>\n#include "../hakios.p1588_profiler.h"'],
 ['\tAUDIT_SYSCALL_ENTER(code, proc, uthread);','\tunsigned long long p1588_start=0,p1588_cpu=0;\n\tunsigned p1588_slot=hakios_p1588_sys_begin(proc,syscode,&p1588_start,&p1588_cpu);\n\tunsigned p1594_kind=p1594_scalar_kind(p1588_slot,syscode);\n\tif(p1594_kind&&!proc_is64bit(proc))p1594_kind=0;\n\tuint64_t p1594_command=(p1594_kind==1||p1594_kind==2)?uthread->uu_arg[1]:0;\n\tuint64_t p1594_arg=(p1594_kind==10||(p1594_kind==1&&(unsigned)p1594_command==64))?uthread->uu_arg[2]:0;\n\tAUDIT_SYSCALL_ENTER(code, proc, uthread);'],
 ['\tHAKIOS_SYSTRACE(proc, syscode, uthread, error);','\thakios_p1588_sys_end(p1588_slot,syscode,error,p1588_start,p1588_cpu);\n\tif(p1594_kind)p1594_scalar(p1588_slot,p1594_kind,syscode,p1594_command,p1594_arg,error);\n\tHAKIOS_SYSTRACE(proc, syscode, uthread, error);'],
 ['\tarm_prepare_syscall_return(callp, regs, uthread, error);','\thakios_p1588_sys_cont(proc,code<nsysent?code:SYS_invalid,error);\n\tarm_prepare_syscall_return(callp, regs, uthread, error);']
]);
const decl='extern void hakios_p1562_poster_fault(unsigned long long pc, unsigned long long far, unsigned long long lr, unsigned long long sp, unsigned long long fp, unsigned esr, long long code);';
const prior=`
	/* P1562 scoped user abort witness */
	/* Only unrecovered user aborts. BSD owns process lookup and reporting;
	 * do not import BSD sys/proc.h into the OSFMK translation unit. */
	if (is_saved_state64(state)) {
		hakios_p1562_poster_fault((unsigned long long)get_saved_state_pc(state),
		    (unsigned long long)fault_addr,(unsigned long long)get_saved_state_lr(state),
		    (unsigned long long)get_saved_state_sp(state),(unsigned long long)get_saved_state_fp(state),
		    esr,(long long)codes[0]);
	}
`;
patch(irq,'b5fe9504aa87b1f1a923b1fe7be40fc451af9ad55eee270a80a19c8caec14d68',[
 ['void sleh_irq(arm_saved_state_t *);','extern void hakios_p1588_irq(unsigned,unsigned,unsigned long long,unsigned long long);\nvoid sleh_irq(arm_saved_state_t *);'],
 ['\tsleh_interrupt_handler_prologue(state, DBG_INTR_TYPE_OTHER);','\tsleh_interrupt_handler_prologue(state, DBG_INTR_TYPE_OTHER);\n\tif(is_saved_state64(state))hakios_p1588_irq((unsigned)cdp->cpu_number,PSR64_IS_KERNEL(get_saved_state_cpsr(state)),get_saved_state_pc(state),get_saved_state_lr(state));']
],[['#include <sys/errno.h>','#include <sys/errno.h>\n'+decl],['\n\texception_triage(exc, codes, numcodes);',prior+'\n\texception_triage(exc, codes, numcodes);']]);
patch(ipc,'e3f442e76cfa3a7fd9efb5b8c86bc460d11f20ad9ceee5d78d247873eaa4c915',[
 ['#include <mach/mach_types.h>','#include <mach/mach_types.h>\nextern void hakios_p1588_ipc(int,unsigned);\nextern unsigned hakios_p1588_sys_phase(void);\nextern void hakios_p1588_ipc_recv(int,unsigned,unsigned,unsigned);'],
 ['\tmr = ipc_kmsg_send(kmsg, option64, msg_timeout);','\tmr = ipc_kmsg_send(kmsg, option64, msg_timeout);\n\thakios_p1588_ipc((int)user_header.msgh_id,(unsigned)mr);'],
 ['\t/* MACH_MSG_SUCCESS */\n\tassert(mr == MACH_MSG_SUCCESS);','\t/* MACH_MSG_SUCCESS */\n\tassert(mr == MACH_MSG_SUCCESS);\n\tunsigned p1588_recv_phase=hakios_p1588_sys_phase(),p1588_sender=0;\n\tint p1588_id=0;\n\tif(p1588_recv_phase){\n\t\tp1588_id=ikm_header(kmsg)->msgh_id;\n\t\tp1588_sender=ipc_kmsg_get_trailer(kmsg,false)->msgh_audit.val[5];\n\t}'],
 ['\tself->ith_receiver_name = receiver_name;\n\n\treturn mr;','\tself->ith_receiver_name = receiver_name;\n\tif(p1588_recv_phase)hakios_p1588_ipc_recv(p1588_id,p1588_sender,(unsigned)mr,p1588_recv_phase);\n\n\treturn mr;']
]);

/* P1589: classify the already copied kernel pathname, never copy user
 * memory again or emit path bytes. Only the successful copy path. */
patch(vfs,'baae0e5d217b7a8ef6c38ec4627a13dac585a38447a0672f11c8478a5e060fda',[
 ['int\nnamei(struct nameidata *ndp)','extern void hakios_p1589_namei(const char *,size_t);\nint\nnamei(struct nameidata *ndp)'],
 ['\tndp->ni_pathlen = (u_int)bytes_copied;','\tif(UIO_SEG_IS_USER_SPACE(ndp->ni_segflg))hakios_p1589_namei(cnp->cn_pnbuf,bytes_copied);\n\tndp->ni_pathlen = (u_int)bytes_copied;']
]);
