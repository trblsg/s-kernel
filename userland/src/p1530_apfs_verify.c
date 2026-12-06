/* Normal userland readdir, not a VNOP probe. No writes, no arbitrary paths. */
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/mount.h>
#include <dirent.h>
#include <unistd.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mach/mach_time.h>
#include "p1530_work_guard.h"
#define P1530_DIR_ROUNDS 3u
#define P1530_DIR_LIMIT 8192u
static uint64_t p1530_hash(uint64_t h,const void *data,size_t n){
    const unsigned char *p=data;
    for(size_t i=0;i<n;i++){h^=p[i];h*=UINT64_C(1099511628211);}
    return h;
}
static int p1530_dir(const char *path,uint64_t *hash,unsigned *count,uint64_t *ino,uint64_t *dev){
    DIR *d=opendir(path);if(!d)return -1;
    struct stat st;struct statfs fs;int fd=dirfd(d),rc=-1;
    if(fd<0 || fstat(fd,&st) || fstatfs(fd,&fs) || !S_ISDIR(st.st_mode) ||
       (fs.f_flags&(MNT_RDONLY|MNT_ROOTFS))!=(MNT_RDONLY|MNT_ROOTFS) ||
       strcmp(fs.f_fstypename,"apfs"))goto out;
    *ino=(uint64_t)st.st_ino;*dev=(uint64_t)st.st_dev;
    *hash=UINT64_C(14695981039346656037);*count=0;
    for(;;){
        errno=0;struct dirent *ent=readdir(d);
        if(!ent){if(!errno)rc=0;break;}
        if(++*count>P1530_DIR_LIMIT)break;
        size_t n=strnlen(ent->d_name,sizeof(ent->d_name));
        if(n>=sizeof(ent->d_name) || n!=ent->d_namlen)break;
        uint64_t id=(uint64_t)ent->d_ino;
        *hash=p1530_hash(*hash,&id,sizeof(id));
        *hash=p1530_hash(*hash,&ent->d_type,sizeof(ent->d_type));
        *hash=p1530_hash(*hash,ent->d_name,n+1);
    }
    if(fstat(fd,&st) || (uint64_t)st.st_ino!=*ino || (uint64_t)st.st_dev!=*dev)rc=-1;
out:
    if(closedir(d))rc=-1;
    return rc;
}
int main(int argc,char **argv){
    if(argc!=3 || (strcmp(argv[1],"0") && strcmp(argv[1],"3")))return 2;
    int mode=atoi(argv[1]),ticket=p1530_ticket_parse(argv[2]);
    if(ticket<0 || ticket%8!=(mode==0?1:2))return 2;
    const char *const paths[]={"/System/Library/Frameworks","/System/Library/PrivateFrameworks"};
    mach_timebase_info_data_t tb={0};if(mach_timebase_info(&tb) || !tb.denom)return 2;
    uint64_t start=p1530_now_ms();unsigned complete=0;
    for(unsigned slot=0;slot<2;slot++){
        uint64_t basehash=0,baseino=0,basedev=0;unsigned basecount=0;
        for(unsigned r=0;r<P1530_DIR_ROUNDS;r++){
            if(!p1530_work_safe(ticket,start) || p1530_read_int("kern.hakios.p1523_apfs_cursor")!=mode)goto out;
            uint64_t h=0,ino=0,dev=0,t0=mach_absolute_time();unsigned n=0;
            if(p1530_dir(paths[slot],&h,&n,&ino,&dev))goto out;
            uint64_t dt=mach_absolute_time()-t0;
            if(n<128 || !p1530_work_safe(ticket,start) || p1530_read_int("kern.hakios.p1523_apfs_cursor")!=mode)goto out;
            if(!r){basehash=h;baseino=ino;basedev=dev;basecount=n;}
            else if(h!=basehash || ino!=baseino || dev!=basedev || n!=basecount)goto out;
            complete++;
            printf("p1530-apfs-user: ticket=%d mode=%d slot=%u round=%u entries=%u hash=%016llx ino=%llu dev=%llu us=%llu\n",
                ticket,mode,slot,r+1,n,(unsigned long long)h,(unsigned long long)ino,(unsigned long long)dev,
                (unsigned long long)(dt/tb.denom*tb.numer/1000u+(dt%tb.denom)*tb.numer/tb.denom/1000u));
            fflush(stdout);
        }
    }
out:
    printf("p1530-apfs-user: ticket=%d mode=%d complete=%u result=%s scope=normal_userland_readdir\n",ticket,mode,complete,complete==6?"PASS":"FAIL");
    fflush(stdout);return complete==6?0:1;
}
