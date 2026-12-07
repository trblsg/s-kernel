/* Explicit one-shot scratch worker, launched by the existing var_sync ticket.
 * Never opens a raw device. F_NOCACHE is a request, not native exposure proof.
 * Native payload/identity/epoch witnesses are independently checked by kernel. */
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/mount.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "p1530_work_guard.h"
#define N 16384u
struct floor {unsigned state,seq,mode,used,pass,reason,samples,stock,low,restore,restore_khz,span,cur,refs,abort,overlap,transition,error,gate;};
static int getfloor(struct floor *f){
    char s[512]={0};size_t n=sizeof(s);
    if(sysctlbyname("kern.hakios.p1533_floor_stats",s,&n,NULL,0) || n>=sizeof(s))return 0;
    return sscanf(s,"version=1 state=%u seq=%u mode=%u used=%u pass949=%u reason=%u samples=%u stock_mhz=%u low_mhz=%u restore_mhz=%u restore_khz=%u sample_span_ms=%u cur=%u refs=%u io_abort=%u overlap=%u transition=%u dvfs_error=%u gate=%u",
        &f->state,&f->seq,&f->mode,&f->used,&f->pass,&f->reason,&f->samples,&f->stock,&f->low,&f->restore,&f->restore_khz,&f->span,&f->cur,&f->refs,&f->abort,&f->overlap,&f->transition,&f->error,&f->gate)==19;
}
static int set(const char *name,int v){return sysctlbyname(name,NULL,NULL,&v,sizeof(v));}
static uint64_t pattern(uint8_t *buf,unsigned ticket,unsigned leg){
    uint32_t seed=0x15360000u^(ticket*3u+leg);uint64_t h=0xcbf29ce484222325ULL;
    for(unsigned i=0;i<N;i++){seed=seed*1664525u+1013904223u;buf[i]=(uint8_t)(seed>>24);h=(h^buf[i])*0x100000001b3ULL;}
    return h;
}
static int stock(const struct floor *f,unsigned seq){
    if(f->cur!=1053000 || f->error || f->transition || f->refs)return 0;
    if(!seq)return f->state==0;
    if(f->seq!=seq || f->mode!=1 || (f->state!=4 && f->state!=5))return 0;
    if(!f->stock)return f->state==5 && !f->samples && !f->overlap;
    return f->restore_khz==1053000 && f->restore>=1022 && f->restore<=1084;
}
static int verify(int fd,const char *file,const struct stat *st,const uint8_t *want,uint8_t *got){
    /* Explicit fullfsync, close/reopen a second descriptor, check same inode. */
    if(fcntl(fd,F_FULLFSYNC)<0)return 0;
    int rd=open(file,O_RDONLY|O_NOFOLLOW);if(rd<0)return 0;
    struct stat z;
    int ok=!fstat(rd,&z) && z.st_dev==st->st_dev && z.st_ino==st->st_ino &&
        z.st_size==N && fcntl(rd,F_NOCACHE,1)==0 &&
        pread(rd,got,N,0)==N && !memcmp(want,got,N);
    if(close(rd)<0)ok=0;return ok;
}
int main(int argc,char **argv){
    int ticket=argc==3?p1530_ticket_parse(argv[2]):-1;
    if(argc!=3 || strcmp(argv[1],"949") || ticket<0 || ticket%8!=5)return 2;
    uint64_t start=p1530_now_ms(),hashA=0,hashB=0,hashZ=0;
    int fd=-1,rc=1,claimed=0,wrote=0,durable=0,after=0,baseline=0,armed=0;
    unsigned seq=0;struct floor f={0};struct statfs fs;struct stat st;
    char dir[]="/private/var/tmp/p1536-ufs.XXXXXX",file[sizeof(dir)+8]={0};
    uint8_t *want=malloc(N),*got=malloc(N);
    if(!want || !got || !p1530_work_safe(ticket,start) || p1530_read_int("kern.hakios.p1522_ufs_irq")!=0 ||
       statfs("/private/var/tmp",&fs) || (fs.f_flags&MNT_RDONLY) ||
       strcmp(fs.f_mntfromname,"/dev/ufs_USERDATA_data") ||
       !getfloor(&f) || !stock(&f,0))goto done;
    if(!mkdtemp(dir))goto done;
    snprintf(file,sizeof(file),"%s/data",dir);
    fd=open(file,O_RDWR|O_CREAT|O_EXCL|O_NOFOLLOW,0600);
    if(fd<0 || fcntl(fd,F_NOCACHE,1)<0 || fstat(fd,&st) || !S_ISREG(st.st_mode))goto done;
    hashA=pattern(want,(unsigned)ticket,1);
    if(pwrite(fd,want,N,0)!=N || !verify(fd,file,&st,want,got))goto done;
    baseline=1;
    hashB=pattern(want,(unsigned)ticket,2);
    /* No setter retry, even on EBUSY. Ordinary floor guards are unchanged. */
    if(!p1530_work_safe(ticket,start))goto done;
    if(set("kern.hakios.p1533_floor_ctl",1)){
        /* A refused pre-arm may close safely only after readback of state0.
         * Do not resend a setter or infer a result from its error code. */
        if(!getfloor(&f) || !stock(&f,0))goto done;
        goto stock_after;
    }
    armed=1;seq=1; /* this worker is admitted only on unused state0 */
    for(unsigned j=0;j<110 && p1530_now_ms()-start<14000;j++){
        if(!p1530_work_safe(ticket,start))break;
        if(getfloor(&f)){
            if(f.seq!=seq || f.mode!=1)goto done;
            if(f.state>=3)break;
            if(f.state==2 && f.samples && f.cur==949000 && !f.transition){
                if(set("kern.hakios.p1536_write_claim",ticket)==0){
                    claimed=1;
                    /* Exactly one userland write; partial writes are failures. */
                    ssize_t n=pwrite(fd,want,N,0);wrote=n==N;
                    if(!wrote){(void)fcntl(fd,F_FULLFSYNC);goto done;}
                }
                break;
            }
        }
        usleep(100000);
    }
    /* Await ordinary abort/restore. Never hold a filesystem/controller lock
     * across this wait, and never suppress an already-due flush. */
    for(unsigned j=0;j<145 && p1530_now_ms()-start<19500;j++){
        if(getfloor(&f) && stock(&f,seq))break;
        if(f.state==6 || f.error)break;
        usleep(100000);
    }
    if(!getfloor(&f) || !stock(&f,seq)){
        if(wrote)(void)fcntl(fd,F_FULLFSYNC); /* preserve an issued write even on fault */
        goto done;
    }
    if(wrote){
        durable=verify(fd,file,&st,want,got);
        if(!durable)goto done;
    }
stock_after:
    if(!p1530_work_safe(ticket,start) || p1530_read_int("kern.hakios.p1522_ufs_irq")!=0)goto done;
    hashZ=pattern(want,(unsigned)ticket,3);
    after=pwrite(fd,want,N,0)==N && verify(fd,file,&st,want,got);
    if(!after)goto done;
    if(close(fd)<0){fd=-1;goto done;}fd=-1;
    if(unlink(file)<0 || rmdir(dir)<0)goto done;
    if(set("kern.hakios.p1536_write_finish",ticket))goto done;
    rc=0;
done:
    /* Retain only this private scratch directory on failure, for diagnosis.
     * Do not retry writes, change rates, or touch user files. */
    if(fd>=0){if(!rc || wrote)(void)fcntl(fd,F_FULLFSYNC);if(close(fd)<0)rc=1;}
    free(want);free(got);
    printf("p1536-write: ticket=%d seq=%u armed=%d claimed=%d wrote=%d durable=%d baseline=%d after=%d bytes=%u hashA=%016llx hashB=%016llx hashZ=%016llx result=%s scope=scratch_fullfsync_reopen_not_power_loss\n",
        ticket,seq,armed,claimed,wrote,durable,baseline,after,N,(unsigned long long)hashA,(unsigned long long)hashB,(unsigned long long)hashZ,rc?"FAIL":"PASS");
    fflush(stdout);return rc;
}
