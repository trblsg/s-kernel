import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8').replace(/\r\n/g,'\n');
const sys=read('drivers/core/hakios.p1588_profiler.h'),irq=read('xnu/files/hakios_p1588_impl.h');
const ov=read('xnu/p1588-profiler.mjs'),gov=read('drivers/power/exynos/hakios.exynos_cpufreq.c');
assert(ov.includes('hakios_p1588_sys_begin')&&ov.includes('hakios_p1588_sys_end')&&ov.includes('hakios_p1588_ipc_recv'));
assert(ov.includes('hakios_p1588_irq')&&read('xnu/fork.sh').includes('p1588-profiler.mjs'));
assert(sys.includes('recount_current_thread_time_mach()')&&sys.includes('backtrace_user(r->frames'));
assert(gov.includes('hakios_p1588_dump_pc(2,now,15600000ull,say)'));
assert(gov.indexOf('if(event_until && ms>=event_until)')<gov.indexOf('if(clusters[1].temp_mc>=68000 || clusters[0].temp_mc>=66000)return;',gov.indexOf('static void p1588_tick')));
assert(read('userland/src/inject_profiler.c').includes('p1588_task_identity'));
const fixture=`
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <assert.h>
#include <errno.h>
#define MAXCOMLEN 16
#define FALSE 0
#define TH_IDLE 1
#ifndef ERESTART
#define ERESTART -1
#endif
#define EJUSTRETURN -2
#ifndef ENOATTR
#define ENOATTR 93
#endif
typedef bool boolean_t;
struct proc { char p_comm[17]; unsigned pid; };
static struct proc proc={"locationd",42};
static struct proc *current_proc(void){return &proc;}
static unsigned proc_getpid(struct proc *p){return p->pid;}
struct task {uint64_t task_uniqueid;};
typedef struct task *task_t;
static struct task task={123},kt={0};
static task_t kernel_task=&kt;
struct thread {unsigned state;uint64_t thread_id;};
typedef struct thread *thread_t;
static struct thread th={0,3};
static thread_t current_thread(void){return &th;}
static task_t current_task(void){return &task;}
static task_t get_threadtask(thread_t t){assert(t==&th);return &task;}
static unsigned task_pid(task_t t){assert(t==&task);return proc.pid;}
/* P1589 uses the exact OSFMK task serial bridge defined below. */
static uint64_t thread_tid(thread_t t){return t->thread_id;}
static bool interrupts=true;
static bool ml_set_interrupts_enabled(bool v){bool old=interrupts;interrupts=v;return old;}
static bool ml_get_interrupts_enabled(void){return interrupts;}
static uint64_t wall=1000000,cpu_ticks=100;
static volatile uint32_t hakios_p1596_idle_active;
static volatile uint64_t hakios_p1596_idle_end;
static uint64_t mach_absolute_time(void){return wall;}
static uint64_t recount_current_thread_time_mach(void){assert(!interrupts);return cpu_ticks;}
struct backtrace_user_info {unsigned btui_info;int btui_error;};
#define BTUINFO_INIT {0,0}
static unsigned backtrace_user(uintptr_t *f,unsigned n,void *x,struct backtrace_user_info *i){assert(interrupts&&n>=2&&!x&&!i->btui_error);f[0]=0x1024;f[1]=0x4128;wall+=5;return 2;}
static uint64_t hakios_p125_code(uintptr_t x){return x;}
const unsigned int nsysent=2;
const char *syscallnames[]={"zero","read"};
`+sys.slice(sys.indexOf('#define P1588_CODES'),sys.indexOf('SYSCTL_DECL(_kern_hakios);'))+sys.slice(sys.indexOf('static unsigned p1593_target'))+'\n'+irq+`
static unsigned lines=0,stacklines=0,pclines=0;
static int emit(const char *fmt,...){char line[1024];va_list v;va_start(v,fmt);int n=vsnprintf(line,sizeof(line),fmt,v);va_end(v);assert(n>0&&n<320);lines++;if(strstr(line,"p1588-stack:"))stacklines++;if(strstr(line,"p1588-pc:"))pclines++;return n;}
int main(void){
 /* Check exact old target semantics, including truncated names. */
 for(unsigned i=0;i<P1588_TARGETS;i++){
  char name[MAXCOMLEN+1]={0};size_t n=strlen(p1588_names[i]);if(n>MAXCOMLEN)n=MAXCOMLEN;memcpy(name,p1588_names[i],n);
  unsigned old=P1588_TARGETS;for(unsigned j=0;j<P1588_TARGETS;j++)if(!strncmp(name,p1588_names[j],MAXCOMLEN)){old=j;break;}
  assert(p1593_target(name)==old&&old==i);
 }
 assert(p1593_target("PosterBoard2")==P1588_TARGETS&&p1593_target("SpringBoardX")==P1588_TARGETS&&p1593_target("")==P1588_TARGETS);
 unsigned long long w,c;assert(!hakios_p1588_sys_begin(&proc,1,&w,&c));
 hakios_p1588_set_phase(1);
 for(unsigned i=0;i<128;i++){unsigned s=hakios_p1588_sys_begin(&proc,1,&w,&c);assert(s==1);wall+=50;cpu_ticks+=10;hakios_p1588_sys_end(s,1,i==0?ENOENT:i==1?EAGAIN:0,w,c);}
 struct p1588_cohort *co=&p1588_cohorts[0][0];struct p1588_sys_row *r=&co->sys[1];
 assert(r->calls==128&&r->returned==128&&r->timed==2&&r->cpu==20&&r->wall==100&&r->errors==2&&r->enoent==1&&r->eagain==1&&interrupts);
 assert(co->stack_reserved==1&&co->stack[0].valid&&co->stack[0].n==2&&co->stack[0].identity==123);
 hakios_p1588_sys_cont(&proc,1,0);assert(r->continuation==1);
 hakios_p1588_ipc(99,0);hakios_p1588_ipc_recv(99,12,1,1);
 unsigned found=0;for(unsigned i=0;i<P1588_IPC;i++)if(co->recv[i].count){assert(co->recv[i].key==(((uint64_t)12<<32)|99)+1&&co->recv[i].errors==1);found++;}assert(found==1);
 hakios_p1588_dump_sys(1,0,0,emit);assert(lines>=5&&stacklines==1);
 wall=27ull*26000000ull; p1588_stack(co,&proc,1);assert(co->stack_reserved_late==1&&co->stack[16].valid&&co->stack[16].identity==123);
 struct p1588_cohort *poster=&p1588_cohorts[4][4];
 p1588_stack(poster,&proc,515);p1588_stack(poster,&proc,3);
 assert(poster->stack_reserved==1&&poster->stack_reserved_late==1&&poster->stack[0].code==515&&poster->stack[16].code==3);
 p1588_stack(poster,&proc,128);assert(poster->stack[17].code==128);
 poster->sys[515].calls=100;poster->sys[515].cpu=100;poster->sys[3].calls=10;poster->sys[128].calls=1;
 unsigned before_stacks=stacklines;hakios_p1588_dump_sys(5,4,1,emit);assert(stacklines-before_stacks==3);
 hakios_p1588_set_phase(2);assert(hakios_p1588_sys_begin(&proc,1,&w,&c)==P1588_TARGETS+1);
 hakios_p1588_set_event(1);assert(hakios_p1588_sys_begin(&proc,1,&w,&c)==2*P1588_TARGETS+1);
 hakios_p1588_set_event(2);assert(hakios_p1588_sys_phase()==4);
 assert(hakios_p1588_sys_begin(&proc,1,&w,&c)==3*P1588_TARGETS+1);
 assert(p1588_cohorts[2][0].sys[1].calls==1&&p1588_cohorts[3][0].sys[1].calls==1);
 hakios_p1588_set_event(4);assert(hakios_p1588_sys_phase()==6);
 hakios_p1588_set_event(5);assert(hakios_p1588_sys_phase()==2);
 hakios_p1588_set_event(0);assert(hakios_p1588_sys_phase()==2);
 hakios_p1588_set_phase(1);
 hakios_p1589_namei("/etc/passwd",sizeof("/etc/passwd"));
 hakios_p1589_namei("/private/var/db/dslocal/test",sizeof("/private/var/db/dslocal/test"));
 hakios_p1589_namei("/private/var/mobile/Library/Preferences/test",sizeof("/private/var/mobile/Library/Preferences/test"));
 assert(co->path_classes[2]==1&&co->path_classes[3]==1&&co->path_classes[5]==1);
 assert(p1589_path_class("/private/etc/master.passwd",sizeof("/private/etc/master.passwd"))==13);
 assert(p1589_path_class("/etc/pwd.db",sizeof("/etc/pwd.db"))==14);
 assert(p1589_path_class("/private/var/mobile/Library/PosterBoard/test",sizeof("/private/var/mobile/Library/PosterBoard/test"))==18);
 assert(p1589_path_class("/var/mobile/Containers/Data/test",sizeof("/var/mobile/Containers/Data/test"))==20);
 assert(p1589_path_class("/private/var/mobile/Library/Caches/test",sizeof("/private/var/mobile/Library/Caches/test"))==6);
 assert(p1589_path_class("/private/var/mobile/Library/Application Support/test",sizeof("/private/var/mobile/Library/Application Support/test"))==26);
 assert(p1589_path_class("/private/var/mobile/Library/Application Support/com.apple.PosterBoard/test",sizeof("/private/var/mobile/Library/Application Support/com.apple.PosterBoard/test"))==35);
 assert(p1589_path_class("/var/mobile/Library/Application Support/com.apple.PosterBoardXYZ",sizeof("/var/mobile/Library/Application Support/com.apple.PosterBoardXYZ"))==26);
 assert(p1589_path_class("/var/mobile/Library/Application Support/unknown/test.sqlite-wal",sizeof("/var/mobile/Library/Application Support/unknown/test.sqlite-wal"))==43);
 assert(p1589_path_class("/var/mobile/Library/Application Support/unknown/test.heic",sizeof("/var/mobile/Library/Application Support/unknown/test.heic"))==44);
 assert(p1589_path_class("/private/var/mobile/Library/Application Support/PRBPosterExtensionDataStore",sizeof("/private/var/mobile/Library/Application Support/PRBPosterExtensionDataStore"))==46);
 assert(p1589_path_class("/var/mobile/Library/Application Support/PRBPosterExtensionDataStore/a/file.plist",sizeof("/var/mobile/Library/Application Support/PRBPosterExtensionDataStore/a/file.plist"))==48);
 assert(p1589_path_class("/var/mobile/Library/Application Support/PRBPosterExtensionDataStore/a/file.sqlite-wal",sizeof("/var/mobile/Library/Application Support/PRBPosterExtensionDataStore/a/file.sqlite-wal"))==49);
 assert(p1589_path_class("/var/mobile/Library/Application Support/PRBPosterExtensionDataStoreBak/a",sizeof("/var/mobile/Library/Application Support/PRBPosterExtensionDataStoreBak/a"))==26);
 assert(!co->mixed&&co->pid==42&&co->identity_first==123);
 task.task_uniqueid=124;assert(p1588_find(&proc,1)==1&&co->mixed&&co->identity_first==123);
 task.task_uniqueid=123;assert(p1588_find(&proc,1)==1&&co->mixed);
 proc.pid=43;assert(p1588_find(&proc,1)==1&&co->pid==42);proc.pid=42;
 hakios_p1588_set_phase(2);
 strcpy(proc.p_comm,"PosterBoard");hakios_p1588_ipc_recv(99,12,0,2);
 assert(p1589_edge_head==1&&p1589_edges[0].identity==123);
 assert(hakios_p1591_poster_work()==1);unsigned poster_slot=hakios_p1588_sys_begin(&proc,1,&w,&c);assert(hakios_p1591_poster_work()==2);
 p1593_fs_error(poster_slot,1,ENOTSUP);p1593_fs_error(poster_slot,1,EACCES);p1593_fs_error(poster_slot,1,EINVAL);p1593_fs_error(poster_slot,1,EIO);
 p1593_fs_error(1,1,EACCES);assert(p1593_fs_errors[1][1].unsupported==1&&p1593_fs_errors[1][1].denied==1&&p1593_fs_errors[1][1].invalid==1&&p1593_fs_errors[1][1].io==1&&!p1593_fs_errors[0][1].denied);
 assert(hakios_p1594_phase()==2);
 p1593_fs_error(poster_slot,1,ENOATTR);p1593_fs_error(poster_slot,1,ENOENT);p1593_fs_error(poster_slot,1,ERESTART);
 assert(p1604_errno[1][1][0]==1&&p1604_errno[1][1][1]==1&&p1604_errno[1][1][2]==4&&p1604_errno[1][1][3]==1);
 const char a4[]="/var/mobile/Library/Application Support/PRBPosterExtensionDataStore/a";
 const char b4[]="/var/mobile/Library/Application Support/PRBPosterExtensionDataStore/b";
 for(unsigned z=0;z<32;z++)p1604_path_note(1,47,a4,sizeof(a4));
 for(unsigned z=0;z<16;z++)p1604_path_note(1,47,b4,sizeof(b4));
 p1604_path_note(1,7,a4,sizeof(a4));p1604_path_note(2,47,a4,sizeof(a4));
 unsigned distinct4=0,total4=0;for(unsigned z=0;z<P1604_PATH_BINS;z++)if(p1604_paths[0][z].state==2){distinct4++;total4+=p1604_paths[0][z].count;}
 assert(distinct4==2&&total4==3&&p1604_path_seen[0]==48&&p1604_path_sampled[0]==3&&!p1604_path_seen[1]);
 for(unsigned z=0;z<32;z++)hakios_p1604_xattr(1,0x1000,1,7,"com.apple.a",ENOATTR);
 for(unsigned z=0;z<16;z++)hakios_p1604_xattr(1,0x1000,2,7,"com.apple.a",0);
 for(unsigned z=0;z<16;z++)hakios_p1604_xattr(1,0x1000,1,7,"com.apple.b",EIO);
 unsigned xd=0,xc=0,xn=0,xe=0;for(unsigned z=0;z<P1604_PATH_BINS;z++)if(p1604_xattrs[0][z].state==2){xd++;xc+=p1604_xattrs[0][z].count;xn+=p1604_xattrs[0][z].noattr;xe+=p1604_xattrs[0][z].errors;}
 assert(xd==3&&xc==4&&xn==2&&xe==3&&p1604_xattr_sampled[0]==4);
 assert(p1594_scalar_kind(poster_slot,92)==1&&p1594_scalar_kind(poster_slot,406)==1&&p1594_scalar_kind(poster_slot,242)==2&&p1594_scalar_kind(poster_slot,245)==2);
 assert(!p1594_scalar_kind(1,92)&&!p1594_scalar_kind(poster_slot,220)&&p1594_scalar_kind(poster_slot,216)==10);
 p1594_scalar(poster_slot,1,92,63,0,ENOTSUP);
 p1594_scalar(poster_slot,1,92,63,0,0);
 p1594_scalar(poster_slot,1,92,64,4,EINVAL);
 hakios_p1594_record(2,3,0x40000000,0,0,0,0,5,EINVAL);
 hakios_p1594_record(2,6,1,0,0,0,0,0,ENOATTR);
 unsigned calls94=0,errors94=0,unsupported94=0,invalid94=0,noattr94=0;
 for(unsigned k=0;k<P1594_KINDS;k++)for(unsigned z=0;z<P1594_BINS;z++){
    struct p1594_bin *r94=&p1594_bins[1][k][z];
    if(r94->state==2){calls94+=r94->calls;errors94+=r94->errors;unsupported94+=r94->unsupported;invalid94+=r94->invalid;noattr94+=r94->noattr;}
 }
 assert(calls94==5&&errors94==4&&unsupported94==1&&invalid94==2&&noattr94==1);
 p1594_scalar(poster_slot,10,216,0,4,0);
 p1594_scalar(poster_slot,10,216,0,999,EINVAL);
 unsigned class94=0;for(unsigned z=0;z<P1594_BINS;z++){struct p1594_bin *r94=&p1594_bins[1][9][z];if(r94->state==2){assert(r94->key[0]==4||r94->key[0]==7);class94+=r94->calls;}}assert(class94==2);
 for(unsigned z=0;z<P1594_BINS+1;z++)hakios_p1594_record(2,2,z,242,0,0,0,0,ENOTTY);
 assert(p1594_drops[1][1]==1);
 unsigned edge_lines=lines;hakios_p1589_dump_edges(1,wall,wall,emit);assert(lines==edge_lines+3);
 strcpy(proc.p_comm,"locationd");
 wall+=260000;hakios_p1588_irq(0,0,0x1024,0x4128);hakios_p1588_irq(0,0,0x1024,0x4128);assert(p1588_kept[0]==1);
 wall+=260000;th.state=TH_IDLE;hakios_p1588_irq(0,0,0x1024,0x4128);assert(p1588_idle[0]==1);th.state=0;
 for(unsigned i=0;i<300;i++){wall+=260000;hakios_p1588_irq(0,0,0x1024,0x4128);}
 assert(p1588_head[0]==301);hakios_p1588_dump_pc(2,wall,52000000,emit);assert(pclines==1);
 puts("PASS P1588 portable syscall CPU/wall, stacks, IPC, phase and IRQ ring");return 0;
}
`;
if(process.argv[2])fs.writeFileSync(process.argv[2],fixture);
console.log('PASS P1588 pinned hook, bounded capture and governor contract');
