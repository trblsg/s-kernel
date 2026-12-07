// Compile the actual patched eligibility and two-stream comparison logic.
const fs=require('fs'),path=require('path'),assert=require('node:assert/strict');
const v=fs.readFileSync(path.join(process.argv[2],'bsd/miscfs/apfs/apfs_vnops.c'),'utf8').replace(/\r\n/g,'\n');
for(const name of ['p1534_apfs_lease','p15371_apfs_lease'])
 assert(v.includes('SYSCTL_PROC(_kern_hakios,OID_AUTO,'+name+',CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL'),name+' generated XNU USB ABI');
function cut(a,b){const i=v.indexOf(a),j=v.indexOf(b,i+1);assert(i>=0&&j>i,a);return v.slice(i,j);}
const pre=String.raw`
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <errno.h>
#include <string.h>
#include <sys/types.h>
#define MNT_RDONLY 1u
#define MNT_ROOTFS 2u
#define os_atomic_load(p,order) __atomic_load_n(p,__ATOMIC_ACQUIRE)
#define UIO_SYSSPACE 0
#define UIO_READ 0
typedef void *thread_t,*vnode_t,*vfs_context_t;
typedef uintptr_t user_addr_t;
typedef long user_ssize_t;
struct apfs_mount {unsigned am_mp;struct {struct {uint64_t root;} tree;uint64_t integrity_meta_oid;} am_vol;struct {uint64_t xid;} am_nx;};
struct apfs_node {vnode_t an_vp;uint64_t an_p1529_gen,an_p1529_root,an_p1529_xid,an_p1529_integrity;unsigned an_p15371_slot;};
static unsigned p1523_apfs_cursor_opt,p1529_probe_trial;
static uint64_t p1525_policy_gen,p1534_apfs_deadline;
static unsigned p1534_apfs_slots,p15371_independent;
static uint64_t time_now;
static uint64_t mach_absolute_time(void){return time_now;}
static thread_t p1525_probe_thread,thread;
static vnode_t p1525_probe_vp;
static thread_t current_thread(void){return thread;}
static unsigned vfs_flags(unsigned f){return f;}
struct mock_uio{off_t off;unsigned cap;long resid;uint8_t *buf;};
typedef struct mock_uio *uio_t;
static uio_t uio_create(int n,off_t o,int s,int d){(void)n;(void)s;(void)d;uio_t u=calloc(1,sizeof(*u));if(u)u->off=o;return u;}
static int uio_addiov(uio_t u,user_addr_t a,unsigned cap){u->buf=(uint8_t*)a;u->cap=cap;u->resid=cap;return 0;}
static user_ssize_t uio_resid(uio_t u){return u->resid;}
static off_t uio_offset(uio_t u){return u->off;}
static void uio_free(uio_t u){free(u);}
static bool corrupt,stall;
static int VNOP_READDIR(vnode_t vp,uio_t u,int flags,int *eof,int *n,vfs_context_t c){
    (void)vp;(void)flags;(void)c;assert(u->off>=0 && u->off%32==0);
    unsigned entry=(unsigned)(u->off/32),max=u->cap/32;
    *n=0;*eof=0;if(stall)return 0;
    while(entry<200 && (unsigned)*n<max){
        for(unsigned k=0;k<32;k++)u->buf[(unsigned)*n*32+k]=(uint8_t)(entry+k+(corrupt && entry==77));
        entry++;(*n)++;
    }
    u->off=(off_t)entry*32;u->resid=u->cap-(unsigned)*n*32;*eof=entry==200;return 0;
}
`;
const post=String.raw`
int main(void){
    struct apfs_mount am={.am_mp=MNT_RDONLY|MNT_ROOTFS,.am_vol={.tree={.root=7}},.am_nx={.xid=9}};
    int a=1,b=2;thread=&a;p1525_probe_thread=&a;p1525_probe_vp=&b;
    struct apfs_node an={.an_vp=&b};p1525_policy_gen=5;
    assert(!p1523_apfs_eligible(&am,&an));
    p1523_apfs_cursor_opt=2;assert(p1523_apfs_eligible(&am,&an));thread=&b;assert(!p1523_apfs_eligible(&am,&an));
    p1523_apfs_cursor_opt=3;assert(!p1523_apfs_eligible(&am,&an));
    thread=&a;p1529_probe_trial=1;assert(!p1523_apfs_eligible(&am,&an));
    p1529_probe_trial=2;assert(p1523_apfs_eligible(&am,&an));
    an.an_vp=&a;assert(!p1523_apfs_eligible(&am,&an));an.an_vp=&b;
    thread=&b;p1529_probe_trial=0;
    an.an_p1529_gen=5;an.an_p1529_root=7;an.an_p1529_xid=9;assert(p1523_apfs_eligible(&am,&an));
    am.am_mp=MNT_RDONLY;assert(!p1523_apfs_eligible(&am,&an));am.am_mp=MNT_ROOTFS;assert(!p1523_apfs_eligible(&am,&an));am.am_mp=MNT_RDONLY|MNT_ROOTFS;
    p1525_policy_gen++;assert(!p1523_apfs_eligible(&am,&an));p1525_policy_gen--;
    am.am_vol.tree.root++;assert(!p1523_apfs_eligible(&am,&an));am.am_vol.tree.root--;
    am.am_nx.xid++;assert(!p1523_apfs_eligible(&am,&an));am.am_nx.xid--;
    am.am_vol.integrity_meta_oid++;assert(!p1523_apfs_eligible(&am,&an));am.am_vol.integrity_meta_oid--;
    p1534_apfs_deadline=100;time_now=99;p1534_apfs_slots=1;
    assert(!p1523_apfs_eligible(&am,&an));p1534_apfs_slots=3;assert(p1523_apfs_eligible(&am,&an));
    p15371_independent=1;an.an_p15371_slot=2;p1534_apfs_slots=4;
    assert(p1523_apfs_eligible(&am,&an));p1534_apfs_slots=1;assert(!p1523_apfs_eligible(&am,&an));
    p1534_apfs_slots=4;an.an_p15371_slot=4;assert(!p1523_apfs_eligible(&am,&an));
    an.an_p15371_slot=2;p1525_policy_gen++;assert(!p1523_apfs_eligible(&am,&an));p1525_policy_gen--;
    time_now=100;assert(!p1523_apfs_eligible(&am,&an));p15371_independent=0;
    thread=&a;p1529_probe_trial=2;assert(!p1523_apfs_eligible(&am,&an));
    p1534_apfs_deadline=0;p1534_apfs_slots=0;thread=&b;p1529_probe_trial=0;
    p1523_apfs_cursor_opt=0;assert(!p1523_apfs_eligible(&am,&an));
    struct p1529_walk first[2],candidate[2],last[2];
    assert(!p1529_apfs_pair(&b,NULL,first));assert(first[0].entries==200 && first[1].entries==200);
    assert(!p1529_apfs_pair(&b,NULL,candidate));assert(!p1529_apfs_pair(&b,NULL,last));
    for(unsigned j=0;j<2;j++)assert(p1529_apfs_same(&first[j],&candidate[j]) && p1529_apfs_same(&first[j],&last[j]));
    corrupt=true;assert(!p1529_apfs_pair(&b,NULL,candidate));assert(!p1529_apfs_same(&first[0],&candidate[0]));corrupt=false;
    stall=true;assert(p1529_apfs_pair(&b,NULL,candidate)==EIO);
    puts("PASS native mock P1529 root authority, generation/identity refusal, two-stream offsets, mismatch and no-progress rejection");
    return 0;
}
`;
fs.writeFileSync(process.argv[3],pre+cut('static bool p1534_apfs_live','static uint64_t p1529_checks')+cut('static bool p1523_apfs_eligible','static void p1523_apfs_cursor_free')+cut('struct p1529_walk {','static int p1529_apfs_qual(')+post);
