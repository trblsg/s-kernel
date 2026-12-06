#ifndef P1530_WORK_GUARD_H
#define P1530_WORK_GUARD_H
#include <sys/sysctl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
static int p1530_read_int(const char *key){
    int v=-1;size_t n=sizeof(v);
    return sysctlbyname(key,&v,&n,NULL,0)==0 && n==sizeof(v)?v:-1;
}
static uint64_t p1530_now_ms(void){
    struct timespec t;
    if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;
    return (uint64_t)t.tv_sec*1000u+(uint64_t)t.tv_nsec/1000000u;
}
static int p1530_ticket_parse(const char *s){
    char *end=NULL;long v=strtol(s,&end,10);
    return *s && end && !*end && v>=9 && v<=516?(int)v:-1;
}
static int p1530_work_safe(int ticket,uint64_t start){
    uint64_t now=p1530_now_ms();
    if(!start || now<start || now-start>20000 ||
       p1530_read_int("kern.hakios.hi_display_requested")!=1)return 0;
    char buf[320]={0};size_t n=sizeof(buf);
    int big=-1,little=-1,gpu=-1,bat=-1;unsigned age=0,valid=0,state=0;
    if(sysctlbyname("kern.hakios.p1530_temperature",buf,&n,NULL,0) ||
       n>=sizeof(buf) || sscanf(buf,"version=1 big=%d little=%d gpu=%d battery=%d age_ms=%u valid=%u state=%u",
          &big,&little,&gpu,&bat,&age,&valid,&state)!=7 ||
       !valid || age>2000 || big>=67000 || little>=66000 || gpu>=68000 || bat>=45 ||
       big<0 || little<0 || gpu<0 || bat<=0 || state>=3)return 0;
    if(ticket){
        memset(buf,0,sizeof(buf));n=sizeof(buf);
        int live=0;unsigned cmd=0,phase=0;
        if(sysctlbyname("kern.hakios.p1530_work_stats",buf,&n,NULL,0) || n>=sizeof(buf) ||
           sscanf(buf,"version=1 ticket=%d cmd=%u state=%u",&live,&cmd,&phase)!=3 ||
           live!=ticket || cmd!=(unsigned)(ticket%8) || phase!=2)return 0;
    }
    return 1;
}
#endif
