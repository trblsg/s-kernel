import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
import {spawnSync} from 'node:child_process';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const [source,out]=process.argv.slice(2);
assert(source&&out);
const read=p=>fs.readFileSync(p,'utf8').replace(/\r\n/g,'\n');
const orig=read(source),patched=out+'-trace.c';
const apply=()=>spawnSync(process.execPath,[path.join(root,'xnu/p1563-poster-exception.mjs'),patched],{encoding:'utf8'});
fs.writeFileSync(patched,orig);
let r=apply();assert.equal(r.status,0,r.stderr);
const s=read(patched);r=apply();assert.equal(r.status,0,r.stderr);assert.equal(read(patched),s);
const a=s.indexOf('\t/* P1563 scoped exception delivery witness */'),b=s.indexOf('\tif (!user_exception_trace_enabled || thread != current_thread()) {',a);
assert(a>=0&&b>a);
const body=s.slice(a,b);
const decl='extern unsigned hakios_p1563_requested(void);';
assert.equal(s.replace('\n'+decl,'').replace('\n'+body,''),orig,'preserve existing trace and exception delivery');
assert(!body.includes('copyin(')&&!body.includes('copyinstr(')&&!body.includes('thread_set_state('));
fs.writeFileSync(out+'.c',`
#include <stdio.h>
#include <stdint.h>
#include <assert.h>
#include <string.h>
#include <stdarg.h>
typedef struct {unsigned long long pc,lr,sp,fp;int is64;} arm_saved_state_t;
struct proc {const char *name;int pid;};
static struct proc p={"PridePosterExtension",136};
struct mock_task {struct proc *p;};
typedef struct mock_task *task_t;
static struct mock_task unused_task,process_task;
struct mock_thread {task_t task;arm_saved_state_t *saved;unsigned long long tid;};
typedef struct mock_thread *thread_t;
static task_t kernel_task;
static thread_t cur;
static unsigned enabled,rows;
unsigned hakios_p1563_requested(void){return enabled;}
static thread_t current_thread(void){return cur;}
static task_t get_threadtask(thread_t t){return t->task;}
static const arm_saved_state_t *get_user_regs(thread_t t){return t->saved;}
static int is_saved_state64(const arm_saved_state_t *s){return s->is64;}
static struct proc *get_bsdtask_info(task_t t){return t->p;}
static const char *proc_name_address(struct proc *pr){return pr->name;}
static int proc_pid(struct proc *pr){return pr->pid;}
static unsigned long long thread_tid(thread_t t){return t->tid;}
static unsigned long long get_saved_state_pc(const arm_saved_state_t *s){return s->pc;}
static unsigned long long get_saved_state_lr(const arm_saved_state_t *s){return s->lr;}
static unsigned long long get_saved_state_sp(const arm_saved_state_t *s){return s->sp;}
static unsigned long long get_saved_state_fp(const arm_saved_state_t *s){return s->fp;}
static void ut_say(const char *fmt,...){
 char line[512];va_list ap;va_start(ap,fmt);int n=vsnprintf(line,sizeof(line),fmt,ap);va_end(ap);
 assert(n>0&&(size_t)n<sizeof(line));
 assert(strstr(line,"pid=136 tid=1330 exception=1"));
 assert(strstr(line,"pc=100000001 lr=200000002 sp=300000003 fp=400000004"));
 if(rows==0)assert(strstr(line,"count=2 code=1 subcode=500000005"));
 if(rows==1)assert(strstr(line,"count=1 code=1 subcode=0"));
 rows++;
}
static void witness(thread_t thread,int exception,unsigned count,const long long *code){
`+body+`
}
int main(void){
 arm_saved_state_t saved={0x100000001ull,0x200000002ull,0x300000003ull,0x400000004ull,1};
 process_task.p=&p;kernel_task=(task_t)&unused_task;
 struct mock_thread t={&process_task,&saved,1330},other=t;
 cur=(thread_t)&t;long long codes[]={1,0x500000005ll};
 witness(cur,1,2,codes);assert(!rows);
 enabled=1;witness((thread_t)&other,1,2,codes);assert(!rows);
 p.name="backboardd";witness(cur,1,2,codes);assert(!rows);
 p.name="PridePosterExtension";saved.is64=0;witness(cur,1,2,codes);assert(!rows);saved.is64=1;
 t.task=kernel_task;witness(cur,1,2,codes);assert(!rows);t.task=(task_t)&process_task;
 t.saved=NULL;witness(cur,1,2,codes);assert(!rows);t.saved=&saved;
 witness(cur,1,2,codes);assert(rows==1);
 p.name="PridePosterExte";witness(cur,1,1,codes);assert(rows==2);
 for(int i=0;i<30;i++)witness(cur,1,0,NULL);
 assert(rows==16);
 puts("PASS P1563 scoped exception delivery: exact current thread and process, full registers, code count, bounded rows");
 return 0;
}
`);
console.log('PASS P1563 pinned exception overlay and unchanged legacy path');
