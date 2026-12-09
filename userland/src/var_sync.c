/* Preserve the HFS /private/var journal and device cache across hard resets.
 * Rev12 optional screen-OFF coalescing; no claim that a lack of UFS writes
 * proves the filesystem clean. Never skip an explicit filesystem fsync.
 * Default 5s, opt-in 15/30s increases possible reset-loss window. */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdint.h>
#include <time.h>
#include <mach/mach_time.h>
#include <sys/sysctl.h>
#include <signal.h>
#include <errno.h>
#include "p127142_var_policy.h"
static volatile sig_atomic_t terminating;
static void terminate(int sig){(void)sig;terminating=1;}
static int getint(const char *key,int def){
    int v=def;size_t n=sizeof(v);
    return sysctlbyname(key,&v,&n,NULL,0)==0 && n==sizeof(v)?v:def;
}
static uint64_t mono_ms(void){
    struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t)!=0)return 0;
    return (uint64_t)t.tv_sec*1000u+(uint64_t)t.tv_nsec/1000000u;
}
#include "p1530_work_dispatch.h"
int main(int argc,char **argv){
    long every=argc>1?strtol(argv[1],NULL,10):5;
    unsigned long rounds=0,failed=0;
    if(every<1 || every>600)every=5;
    printf("var_sync: /private/var to the flash every %ld s\n",every);fflush(stdout);
    unsigned elapsed=0;int retired=0,last_policy=0;
    uint64_t last_complete=mono_ms();
    (void)signal(SIGTERM,terminate);(void)signal(SIGINT,terminate);
    for(;;){
        /* Poll only at the original 5s cadence, and never wait longer
         * than the selected maximum. Unknown/read failure => stock. */
        if(!terminating)sleep((unsigned)every);elapsed+=(unsigned)every;
        int requested=getint("kern.hakios.p12712_var_sync",0);
        int display=getint("kern.hakios.hi_display_requested",-1);
        int policy=!retired && every==5 && display==0 &&
            (requested==15 || requested==30)?requested:0;
        int previous=last_policy;
        if(policy!=last_policy){printf("p12712-var-sync: requested=%d effective=%d on=%d retired=%d\n",requested,policy?policy:(int)every,display,retired);fflush(stdout);last_policy=policy;}
        uint64_t at=mono_ms(),gap=at>=last_complete && last_complete?at-last_complete:0;
        if(!terminating && p142_var_wait(elapsed,(unsigned)policy,previous,at,last_complete))continue;
        /* A due flush is never deferred for the governor. The optional
         * hint may release a clean lease; it is not a durability or I/O ACK.
         * No new timer and no wait for hardware, even on refusal. */
        unsigned coord=0;int coord_errno=0;
        uint64_t hint_begin=mach_absolute_time(),hint_end=hint_begin;
        if(!terminating && every==5 && !requested && display==0 &&
           getint("kern.hakios.p1530_var_ready",0)==1){
            int hint=1;
            int rc=sysctlbyname("kern.hakios.p1529_var_flush_hint",NULL,NULL,&hint,sizeof(hint));
            coord_errno=rc==0?0:errno;coord=rc==0?1u:2u;
        }
        hint_end=mach_absolute_time();
        /* Observe the already due flush only; a refusal never delays sync. */
        int fresh_ticket=(!terminating && every==5 && !requested && display==1)?getint("kern.hakios.p1545_flush_ticket",0):0;
        uint64_t tick0=mach_absolute_time();
        sync();
        int fd=open("/private/var",O_RDONLY);
        int ok=fd>=0 && fcntl(fd,F_FULLFSYNC)==0;
        if(fd>=0)close(fd);
        if(!ok){failed++;if(requested)retired=1;}
        uint64_t end=mono_ms(),tick1=mach_absolute_time();
        if(every==5 || requested || !ok){printf("p12712-var-flush: begin_ms=%llu end_ms=%llu interval=%u on=%d ok=%d retired=%d begin_ticks=%llu end_ticks=%llu\n",(unsigned long long)at,(unsigned long long)end,elapsed,display,ok,retired,(unsigned long long)tick0,(unsigned long long)tick1);fflush(stdout);}
        printf("p127142-var: gap_ms=%llu previous=%d policy=%d display=%d terminating=%u ok=%d end_ticks=%llu coord=%u coord_errno=%d hint_ticks=%llu\n",(unsigned long long)gap,previous,policy,display,terminating?1u:0u,ok,(unsigned long long)tick1,coord,coord_errno,(unsigned long long)(hint_end-hint_begin));fflush(stdout);
        last_complete=end;elapsed=0;
        p1530_dispatch(display,terminating,ok);
        /* Only after the original successful flush AND log/dispatch work.
         * Do not defer the next flush, add timers, or wait for the governor. */
        if(!terminating && every==5 && !requested && display==1 && ok && (!p1530_active_ticket || p1530_active_ticket%8==5)){
            if(fresh_ticket>0){
                struct {uint64_t ticket,begin,end;} witness={(uint64_t)fresh_ticket,tick0,tick1};
                (void)sysctlbyname("kern.hakios.p1545_flush_witness",NULL,NULL,&witness,sizeof(witness));
            }
            int ticket=getint("kern.hakios.p1534_flush_pending",0);
            if(ticket>0)(void)p1530_send("kern.hakios.p1534_flush_done",ticket);
        }
        if(terminating)return ok?0:1;
        if(++rounds%(unsigned long)(3600/every)==0){printf("var_sync: %lu flushes, %lu without F_FULLFSYNC\n",rounds,failed);fflush(stdout);}
    }
}
