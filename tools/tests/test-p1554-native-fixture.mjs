// Execute the actual producer publish and demand-only retry predicates in a
// small deterministic host harness. Not a native XNU or hardware test.
import {readFileSync,writeFileSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
import path from 'node:path';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const r=p=>readFileSync(path.join(root,p),'utf8').replace(/\r\n/g,'\n');
function slice(s,a,b){const i=s.indexOf(a),j=s.indexOf(b,i+1);if(i<0||j<0)throw Error('fixture anchor drift '+a);return s.slice(i,j);}
const x=r('xnu/p1545-surface-provenance.mjs'),f=r('drivers/power/exynos/hakios.p1533_floor.h');
// GCC -Werror=misleading-indentation rejects unbraced guard and cursor update
// on the same line; catch this even on the Windows Clang/Zig host.
if(/if\(n<0 \|\| \(size_t\)n>=size-at\)(?:return|break);[^\n]/.test(x))throw Error('P1557 serializer guard must be separated from cursor update');
const code=`#include <cassert>
#include <cstdint>
#include <cstring>
#include <cstdio>
${slice(x,'struct p1554_caller_msg {','static p1545_surface_row *p1545_surface_find')}
static unsigned p1554_surface_enabled=1,p1555_surface_enabled=0,p1556_surface_enabled=0,p1557_surface_enabled=0,p1558_surface_enabled=0,p1559_surface_enabled=0,p1560_surface_enabled=0,p1561_surface_enabled=0,p1562_surface_enabled=0,p1563_surface_enabled=0,p1564_surface_enabled=0,p1565_surface_enabled=0,p1566_surface_enabled=0,p1567_surface_enabled=0,p1568_surface_enabled=0;
static int lock_token=0;static int *gSurfaceLock=&lock_token;
static void IOLockLock(int *){} static void IOLockUnlock(int *){}
static uint64_t owner_task=81;static uint32_t owner_pid=18;
static void hakios_p1273_identity(uint64_t *tid,uint64_t *task,uint32_t *pid){*tid=1;*task=owner_task;*pid=owner_pid;}
${slice(x,'extern "C" bool hakios_p1554_caller_publish','extern "C" void hakios_p1554_caller_page')}
${slice(x,'extern "C" void hakios_p1557_leaf_page','static void p1545_surface_ref')}
static bool enabled=true,active=true,ufs_safe=true;
static unsigned p1545_floor_profile=1,p1533_mode=1,p1533_reason=32,p1554_demand_retries=0,p1534_attempts[3]={0,2,0};
static uint64_t p1533_begin=100,p1534_restore_at=200;
static unsigned p1533_stock_mhz=1050,p1533_restore_mhz=1048,p1533_restore_khz=1053000;
static unsigned p1533_cancel,p1533_io_abort,p1533_overlap,p1533_transition,p1533_dvfs_error,p1533_ufs_refs,p1534_io_errors,p1534_io_error;
static struct {unsigned cur;} clusters[2]={{1053000},{0}};
static bool hakios_p1554_requested(){return enabled;} static bool hakios_p1563_requested(){return false;} static bool p1537_is_active(){return active;}
static unsigned p1537_attempt_limit(unsigned){return 8;}
static bool p1273_rate_matches(unsigned m,unsigned khz){return m>=1040 && m<=1060 && khz==1053000;}
static bool hakios_p124_ufs_safe(){return ufs_safe;}
${slice(f,'static bool p1554_retry_demand','static void p1534_rate_observe')}
int main(){
    p1545_surface_count=1;p1545_surface_dropped=0;
    auto &row=p1545_surface_rows[0];row.id=129;row.task=81;row.pid=18;row.live=1;row.path=2;
    row.alloc=9275420;row.page=16384;row.head=0;row.tail=14308;std::strcpy(row.name,"backboardd");
    p1554_caller_msg m{};m.version=1;m.sid=129;m.bytes=9275420;m.page=16384;m.tail=14308;m.flags=1;m.prot=3;m.maxprot=3;m.nframes=1;m.offsets[0]=0x1234;std::strcpy(m.module[0],"QuartzCore");
    assert(!hakios_p1554_caller_publish(&m,sizeof(m)-1));owner_task=82;assert(!hakios_p1554_caller_publish(&m,sizeof(m)));owner_task=81;
    m.tail=0;assert(!hakios_p1554_caller_publish(&m,sizeof(m)));m.tail=14308;m.flags=3;assert(!hakios_p1554_caller_publish(&m,sizeof(m)));m.flags=1;
    m.module[0][0]=':';assert(!hakios_p1554_caller_publish(&m,sizeof(m)));m.module[0][0]='Q';
    row.live=0;assert(!hakios_p1554_caller_publish(&m,sizeof(m)));row.live=1;
    assert(hakios_p1554_caller_publish(&m,sizeof(m)) && row.caller_valid && row.caller.offsets[0]==0x1234);
    assert(!hakios_p1554_caller_publish(&m,sizeof(m)));
    assert(p1554_retry_demand(1,5));assert(!p1554_retry_demand(2,5));assert(!p1554_retry_demand(1,6));
    p1533_reason=144;assert(!p1554_retry_demand(1,5));p1533_reason=32;
    p1533_overlap=1;assert(!p1554_retry_demand(1,5));p1533_overlap=0;
    p1533_ufs_refs=1;assert(!p1554_retry_demand(1,5));p1533_ufs_refs=0;
    p1533_dvfs_error=1;assert(!p1554_retry_demand(1,5));p1533_dvfs_error=0;
    p1554_demand_retries=2;assert(!p1554_retry_demand(1,5));p1554_demand_retries=1;
    p1534_attempts[1]=8;assert(!p1554_retry_demand(1,5));p1534_attempts[1]=2;
    clusters[0].cur=949000;assert(!p1554_retry_demand(1,5));clusters[0].cur=1053000;
    enabled=false;assert(!p1554_retry_demand(1,5));
    char out[1280]={};row.birth_at=1234;row.pre_vm.segments=row.post_vm.segments=2;
    row.pre_vm.leaf[0].covered=16384;row.pre_vm.leaf[0].prot=3;row.pre_vm.leaf[0].maxprot=7;
    row.pre_vm.leaf[1].begin=16384;row.pre_vm.leaf[1].covered=4096;row.pre_vm.leaf[1].suffix=12288;
    row.post_vm=row.pre_vm;
    hakios_p1557_leaf_page(0,out,sizeof(out));
    assert(std::strstr(out,"sid=129 gen=0 birth_at=1234 pre=2 post=2") && std::strstr(out,"0:1:16384:4096:0:12288:0:0:0:0:0:0:0:0:0"));
    assert(std::strstr(out,"1:1:16384:4096:0:12288"));
    hakios_p1557_leaf_page(1,out,sizeof(out));
    assert(std::strstr(out,"sid=0 gen=0 birth_at=0 pre=0 post=0") && std::strstr(out,"rows=-"));
    std::puts("PASS P1554/P1557 actual producer publication, leaf-page formatting and clean-demand retry predicates");
}
`;
writeFileSync(process.argv[2],code);
