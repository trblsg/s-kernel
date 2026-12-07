#ifndef P1530_WORK_DISPATCH_H
#define P1530_WORK_DISPATCH_H
#include <spawn.h>
#include <sys/wait.h>
#include <sys/types.h>
/* One explicitly claimed fixed command, only after a normal flush.
 * Do not wait on the child; reap at the existing cadence. */
static pid_t p1530_child;
static int p1530_active_ticket,p1530_done_value;
static unsigned p1530_done_attempts;
static int p1530_send(const char *key,int v){
    return sysctlbyname(key,NULL,NULL,&v,sizeof(v));
}
static void p1530_dispatch(int display,int ending,int flush_ok){
    if(p1530_child>0){
        int status=0;pid_t r=waitpid(p1530_child,&status,WNOHANG);
        if(r==0 || (r<0 && errno==EINTR))return;
        if(r!=p1530_child && (r>=0 || errno!=ECHILD))return;
        int failed=r!=p1530_child || !WIFEXITED(status) || WEXITSTATUS(status)!=0;
        p1530_done_value=p1530_active_ticket*2+failed;
        p1530_child=0;
        printf("p1530-work: ticket=%d exit=%s\n",p1530_active_ticket,failed?"FAIL":"PASS");fflush(stdout);
    }
    if(p1530_done_value){
        if(p1530_send("kern.hakios.p1530_work_done",p1530_done_value)==0){
            p1530_done_value=0;p1530_active_ticket=0;p1530_done_attempts=0;
        }else if(errno!=EBUSY || ++p1530_done_attempts>=3){
            printf("p1530-work: ticket=%d completion_unverified=1 errno=%d\n",p1530_active_ticket,errno);fflush(stdout);
            p1530_done_value=0; /* retain active ticket; never start another child */
        }
        return;
    }
    if(ending || display!=1 || !flush_ok || p1530_active_ticket)return;
    int ticket=getint("kern.hakios.p1530_work_pending",0),cmd=ticket%8;
    if(ticket<9 || ticket>517 || cmd<1 || cmd>5)return;
    if(p1530_send("kern.hakios.p1530_work_claim",ticket))return;
    p1530_active_ticket=ticket;
    char tag[16];snprintf(tag,sizeof(tag),"%d",ticket);
    char *const args[]={cmd==5?"/redwood/bin/p1536_ufs_write":cmd<=2?"/redwood/bin/p1530_apfs_verify":"/redwood/bin/p1529_ufs_verify",
        cmd==5?"949":cmd==1 || cmd==3?"0":cmd==2?"3":"100",tag,NULL};
    char *const env[]={"PATH=/redwood/bin:/usr/bin:/bin",NULL};
    printf("p1530-work: ticket=%d cmd=%d launch=1\n",ticket,cmd);fflush(stdout);
    pid_t child=0;int err=posix_spawn(&child,args[0],NULL,NULL,args,env);
    if(err || child<=0){
        p1530_done_value=ticket*2+1;
        printf("p1530-work: ticket=%d spawn_errno=%d exit=FAIL\n",ticket,err);fflush(stdout);
    }else p1530_child=child;
}
#endif
