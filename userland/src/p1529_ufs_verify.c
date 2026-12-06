/* Explicit userland scratch test. Never writes raw UFS or SYSTEM.
 * Mode is read-only; the external guarded host owns IRQ mode transitions.
 * No automatic launch or background activity. */
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/mount.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mach/mach_time.h>
#include "p1530_work_guard.h"
#define N 16384u
#define ROUNDS 32u
static int p1529_get_irq_mode(void){
    int mode=-1;size_t n=sizeof(mode);
    return sysctlbyname("kern.hakios.p1522_ufs_irq",&mode,&n,NULL,0)==0 && n==sizeof(mode)?mode:-1;
}
static int transfer(int fd,void *buf,int write){
    size_t done=0;
    while(done<N){
        ssize_t n=write?pwrite(fd,(char*)buf+done,N-done,(off_t)done):pread(fd,(char*)buf+done,N-done,(off_t)done);
        if(n<0 && errno==EINTR)continue;
        if(n<=0)return -1;
        done+=(size_t)n;
    }
    return 0;
}
static uint64_t us(uint64_t ticks,mach_timebase_info_data_t tb){
    return ticks/tb.denom*tb.numer/1000u+(ticks%tb.denom)*tb.numer/tb.denom/1000u;
}
int main(int argc,char **argv){
    if((argc!=2 && argc!=3) || (strcmp(argv[1],"0") && strcmp(argv[1],"100"))){
        fprintf(stderr,"usage: p1529_ufs_verify 0|100 (already selected IRQ mode)\n");return 2;
    }
    int mode=atoi(argv[1]),rc=1,fd=-1,rd=-1;unsigned complete=0;
    int ticket=argc==3?p1530_ticket_parse(argv[2]):0;
    if(ticket<0 || (ticket && ticket%8!=(mode==0?3:4)))return 2;
    uint64_t start=p1530_now_ms();
    struct statfs fs;
    if(!p1530_work_safe(ticket,start) || p1529_get_irq_mode()!=mode || statfs("/private/var/tmp",&fs) || (fs.f_flags&MNT_RDONLY)){
        fprintf(stderr,"p1529-ufs-verify: refused mode or scratch volume\n");return 2;
    }
    mach_timebase_info_data_t tb={0};
    if(mach_timebase_info(&tb)!=0 || !tb.denom)return 2;
    char dir[]="/private/var/tmp/p1529-ufs.XXXXXX",file[sizeof(dir)+8];
    if(!mkdtemp(dir)){perror("mkdtemp");return 2;}
    snprintf(file,sizeof(file),"%s/data",dir);
    uint8_t *want=malloc(N),*got=malloc(N);
    if(!want || !got)goto done;
    fd=open(file,O_RDWR|O_CREAT|O_EXCL|O_NOFOLLOW,0600);
    if(fd<0 || fcntl(fd,F_NOCACHE,1)<0)goto done;
    struct stat st,check;
    if(fstat(fd,&st) || !S_ISREG(st.st_mode))goto done;
    for(unsigned r=0;r<ROUNDS;r++){
        if(!p1530_work_safe(ticket,start) || p1529_get_irq_mode()!=mode)goto done;
        uint32_t seed=0x15290000u+r;
        for(unsigned i=0;i<N;i++){seed=seed*1664525u+1013904223u;want[i]=(uint8_t)(seed>>24);}
        uint64_t t0=mach_absolute_time();
        if(transfer(fd,want,1))goto done;
        uint64_t t1=mach_absolute_time();
        if(fcntl(fd,F_FULLFSYNC)<0)goto done;
        uint64_t t2=mach_absolute_time();
        rd=open(file,O_RDONLY|O_NOFOLLOW);
        if(rd<0 || fstat(rd,&check) || check.st_dev!=st.st_dev || check.st_ino!=st.st_ino ||
           check.st_size!=N || fcntl(rd,F_NOCACHE,1)<0)goto done;
        memset(got,0,N);
        uint64_t t3=mach_absolute_time();
        if(transfer(rd,got,0))goto done;
        uint64_t t4=mach_absolute_time();
        if(memcmp(want,got,N) || !p1530_work_safe(ticket,start) || p1529_get_irq_mode()!=mode)goto done;
        if(close(rd)<0){rd=-1;goto done;}rd=-1;
        complete++;
        printf("p1529-ufs-verify: ticket=%d mode=%d round=%u bytes=%u write_us=%llu flush_us=%llu read_us=%llu match=1\n",
            ticket,mode,r+1,N,(unsigned long long)us(t1-t0,tb),(unsigned long long)us(t2-t1,tb),(unsigned long long)us(t4-t3,tb));
        fflush(stdout);
    }
    rc=0;
done:
    if(rd>=0)close(rd);
    if(fd>=0 && close(fd)<0)rc=1;
    if(unlink(file)<0 && errno!=ENOENT)rc=1;
    if(rmdir(dir)<0)rc=1;
    free(want);free(got);
    printf("p1529-ufs-verify: ticket=%d mode=%d completed=%u expected=%u result=%s scope=scratch_file_fullfsync_reopen_not_power_loss\n",
        ticket,mode,complete,ROUNDS,rc?"FAIL":"PASS");
    return rc;
}
