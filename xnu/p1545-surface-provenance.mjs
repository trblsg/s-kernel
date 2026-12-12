// Pinned XNU overlay: bounded, metadata-only lifecycle for large wrapped images.
import {readFileSync,writeFileSync} from 'node:fs';
import {createHash} from 'node:crypto';
const path=process.argv[2];
let s=readFileSync(path,'utf8').replace(/\r\n/g,'\n');
if(s.includes('p1545_surface_birth('))throw Error('P1545 provenance overlay already applied');
const digest=createHash('sha256').update(s).digest('hex');
if(digest!=='af891eaddb160942d62056db2df15e7425f47e0a89df44728394f703279acdcf')throw Error('P1545 pinned MiniIOSurface source drift '+digest);
function edit(a,b){if(s.split(a).length!==2)throw Error('P1545 anchor drift '+a);s=s.replace(a,b);}
edit('#include "MiniIOSurface.h"','#include "MiniIOSurface.h"\n#include <kern/task.h>\n#include <vm/vm_map.h>\n#include <mach/mach_vm.h>\n#include <mach/vm_region.h>\n#include <kern/clock.h>\n#include <mach/mach_time.h>');
edit('OSDefineMetaClassAndStructors(MiniIOSurface, OSObject);',`OSDefineMetaClassAndStructors(MiniIOSurface, OSObject);
/* All record mutations under existing gSurfaceLock; no new references,
 * pixel reads or address publication. First 32 large wrapped lifetimes.
 * Dead records retained until boot ends, never recycled by numeric sid. */
extern "C" void hakios_p1273_identity(uint64_t *,uint64_t *,uint32_t *);
static TUNABLE(uint32_t,p1545_surface_enabled,"w43",0);
static TUNABLE(uint32_t,p1550_surface_enabled,"c50",0);
static TUNABLE(uint32_t,p1551_surface_enabled,"c51",0);
static TUNABLE(uint32_t,p1552_surface_enabled,"c52",0);
static TUNABLE(uint32_t,p1553_surface_enabled,"c53",0);
static TUNABLE(uint32_t,p1554_surface_enabled,"c54",0);
static TUNABLE(uint32_t,p1555_surface_enabled,"c55",0);
static TUNABLE(uint32_t,p1556_surface_enabled,"c56",0);
static TUNABLE(uint32_t,p1557_surface_enabled,"c57",0);
static TUNABLE(uint32_t,p1558_surface_enabled,"c58",0);
static TUNABLE(uint32_t,p1559_surface_enabled,"c59",0);
static TUNABLE(uint32_t,p1560_surface_enabled,"c60",0);
static TUNABLE(uint32_t,p1561_surface_enabled,"c61",0);
static TUNABLE(uint32_t,p1562_surface_enabled,"c62",0);
static TUNABLE(uint32_t,p1563_surface_enabled,"c63",0);
static TUNABLE(uint32_t,p1564_surface_enabled,"c64",0);
static TUNABLE(uint32_t,p1565_surface_enabled,"c65",0);
static TUNABLE(uint32_t,p1566_surface_enabled,"c66",0);
static TUNABLE(uint32_t,p1567_surface_enabled,"c67",0);
static TUNABLE(uint32_t,p1568_surface_enabled,"c68",0);
static inline bool p1545_prov_on(){return p1545_surface_enabled==1 || p1550_surface_enabled==1 || p1551_surface_enabled==1 || p1552_surface_enabled==1 || p1553_surface_enabled==1 || p1554_surface_enabled==1 || p1555_surface_enabled==1 || (p1556_surface_enabled==1 || (p1557_surface_enabled==1 || (p1558_surface_enabled==1 || (p1559_surface_enabled==1 || (p1560_surface_enabled==1 || (p1561_surface_enabled==1 || (p1562_surface_enabled==1 || (p1563_surface_enabled==1 || (p1564_surface_enabled==1 || (p1565_surface_enabled==1 || (p1566_surface_enabled==1 || (p1567_surface_enabled==1 || p1568_surface_enabled==1))))))))))));}
struct p1554_caller_msg {
    uint32_t version,sid,bytes,page,head,tail,flags,prot,maxprot,nframes;
    uint64_t offsets[3];char module[3][40];
};
static_assert(sizeof(p1554_caller_msg)==184,"P1554 caller ABI");
/* P1556: bounded snapshot of adjacent leaf regions. No raw addresses
 * or object IDs retained. It is not an atomic allocator/ownership seal. */
struct p1557_vm_leaf {
    uint64_t begin,covered,offset,prefix,suffix;
    uint32_t prot,maxprot,tag,share,refs,shadow,external,wired;
};
struct p1556_vm_span {
    uint64_t covered,first_size,prefix,suffix,offset;
    uint32_t reason,segments,kr,count,depth,prot,maxprot,tag,share,refs,shadow,external,wired,object_relation;
    p1557_vm_leaf leaf[2];
};
struct p1545_surface_row {
    uint32_t id,pid,format,w,h,stride,seed,locks,device,refs,ports,consumer_pid,live,path,lookup,port_lookup;
    uint64_t gen,task,consumer_task,alloc,desc,map,birth_at;
    uint32_t page,head,tail,caller_valid;
    p1554_caller_msg caller;
    uint64_t vm_size,vm_before,vm_after,vm_offset;
    uint32_t vm_status,vm_prot,vm_max,vm_tag,vm_share,vm_refs,vm_shadow,vm_external,vm_depth,vm_wired,wrap_input;
    p1556_vm_span pre_vm,post_vm;
    char name[32];
};
static p1545_surface_row p1545_surface_rows[32];
static unsigned p1545_surface_count,p1545_surface_dropped;
static p1545_surface_row *p1545_surface_find(MiniIOSurface *s){
    if(!p1545_prov_on() || !s->client || s->info.allocSize<1048576)return NULL;
    for(unsigned i=0;i<p1545_surface_count;i++)if(p1545_surface_rows[i].live && p1545_surface_rows[i].id==s->sid)return &p1545_surface_rows[i];
    return NULL;
}
static void p1545_surface_birth(MiniIOSurface *s,const char *creator){
    if(!p1545_prov_on() || !s->client || s->info.allocSize<1048576)return;
    if(p1545_surface_count==32){p1545_surface_dropped++;return;}
    p1545_surface_row &r=p1545_surface_rows[p1545_surface_count++];
    r.id=s->sid;r.gen=p1545_surface_count;r.live=1;r.seed=1;
    if((p1557_surface_enabled==1 || (p1558_surface_enabled==1 || (p1559_surface_enabled==1 || (p1560_surface_enabled==1 || (p1561_surface_enabled==1 || (p1562_surface_enabled==1 || (p1563_surface_enabled==1 || (p1564_surface_enabled==1 || (p1565_surface_enabled==1 || (p1566_surface_enabled==1 || (p1567_surface_enabled==1 || p1568_surface_enabled==1))))))))))))r.birth_at=mach_absolute_time();
    uint64_t tid=0;hakios_p1273_identity(&tid,&r.task,&r.pid);
    strlcpy(r.name,creator,sizeof(r.name));
    for(unsigned i=0;i<sizeof(r.name)-1 && r.name[i];i++)if(r.name[i]<=32 || r.name[i]=='=' || r.name[i]==',' || r.name[i]==':')r.name[i]='_';
    r.name[sizeof(r.name)-1]=0;
    r.format=s->info.pixelFormat;r.w=s->info.width;r.h=s->info.height;r.stride=s->info.bytesPerRow;r.alloc=s->info.allocSize;
    r.desc=s->client->getLength();r.map=s->clientMap?s->clientMap->getLength():0;
    if(p1553_surface_enabled==1 || p1554_surface_enabled==1 || p1555_surface_enabled==1 || (p1556_surface_enabled==1 || (p1557_surface_enabled==1 || (p1558_surface_enabled==1 || (p1559_surface_enabled==1 || (p1560_surface_enabled==1 || (p1561_surface_enabled==1 || (p1562_surface_enabled==1 || (p1563_surface_enabled==1 || (p1564_surface_enabled==1 || (p1565_surface_enabled==1 || (p1566_surface_enabled==1 || (p1567_surface_enabled==1 || p1568_surface_enabled==1))))))))))))){
        uint64_t head=s->clientAddress%PAGE_SIZE,tail=(PAGE_SIZE-(head+r.alloc)%PAGE_SIZE)%PAGE_SIZE;
        r.page=PAGE_SIZE;r.head=(uint32_t)head;r.tail=(uint32_t)tail;
        IOLog("p1553-wrap-kernel: sid=%u gen=%llu pid=%u bytes=%llu page=%u head=%llu tail=%llu scope=extent_not_ownership\\n",r.id,(unsigned long long)r.gen,r.pid,(unsigned long long)r.alloc,(unsigned)PAGE_SIZE,(unsigned long long)head,(unsigned long long)tail);
    }
}
static void p1545_surface_event(MiniIOSurface *s,unsigned kind){
    p1545_surface_row *r=p1545_surface_find(s);if(!r)return;
    if(kind==1 || kind==2){r->path=kind;return;}
    if(kind==3)r->lookup++;else if(kind==4)r->port_lookup++;
    uint64_t tid=0,task=0;uint32_t pid=0;hakios_p1273_identity(&tid,&task,&pid);
    if(task && task!=r->task){r->consumer_task=task;r->consumer_pid=pid;}
}
/* Query own producer VM at wrap creation, outside gSurfaceLock.
 * Short region info avoids walking resident pages. Never publish addresses
 * or object IDs; a contiguous region is not an ownership/coherency seal. */
static void p1555_vm_observe(MiniIOSurface *s,size_t input_size){
    if(p1555_surface_enabled!=1 || !s->client || s->clientTask!=current_task() || s->info.allocSize<1048576)return;
    IOLockLock(gSurfaceLock);
    bool tracked=p1545_surface_find(s)!=NULL;
    IOLockUnlock(gSurfaceLock);
    if(!tracked)return;
    uint64_t start=s->clientAddress,bytes=s->info.allocSize;
    // IOKit cannot see the MACH_KERNEL_PRIVATE vm_map_region_recurse_64.
    // The legacy vm_region_recurse_64 also rejects regions above VM_MAX_ADDRESS
    // (0xf0000000 on ARM64). Use the exported wide kernel VM routine.
    mach_vm_address_t addr=start;mach_vm_size_t size=0;
    uint32_t depth=8;
    vm_region_submap_short_info_data_64_t info={};
    mach_msg_type_number_t count=VM_REGION_SUBMAP_SHORT_INFO_COUNT_64;
    kern_return_t kr=mach_vm_region_recurse(get_task_map(current_task()),&addr,&size,&depth,
        (vm_region_recurse_info_t)&info,&count);
    bool contained=kr==KERN_SUCCESS && count>=VM_REGION_SUBMAP_SHORT_INFO_COUNT_64 && !info.is_submap &&
        addr<=start && start-addr<=size && bytes<=size-(start-addr);
    IOLockLock(gSurfaceLock);
    if(p1545_surface_row *r=p1545_surface_find(s)){
        r->wrap_input=(uint32_t)input_size;
        r->vm_status=contained?2u:1u;
        if(contained){
            r->vm_size=size;r->vm_before=start-addr;r->vm_after=size-r->vm_before-bytes;
            r->vm_offset=info.offset;r->vm_prot=info.protection;r->vm_max=info.max_protection;
            r->vm_tag=info.user_tag;r->vm_share=info.share_mode;r->vm_refs=info.ref_count;
            r->vm_shadow=info.shadow_depth;r->vm_external=info.external_pager;r->vm_depth=depth;r->vm_wired=info.user_wired_count;
        }
    }
    IOLockUnlock(gSurfaceLock);
}
static unsigned p1556_pre_attempts;
static p1556_vm_span p1556_vm_query(uint64_t start,uint64_t bytes){
    p1556_vm_span r={};
    if(!bytes || start>~0ull-bytes){r.reason=64;return r;}
    uint64_t cur=start,end=start+bytes;
    unsigned first_object=0;bool object_missing=false,object_different=false;
    for(unsigned n=0;n<8 && cur<end;n++){
        mach_vm_address_t addr=cur;mach_vm_size_t size=0;
        uint32_t depth=8;
        vm_region_submap_short_info_data_64_t info={};
        mach_msg_type_number_t count=VM_REGION_SUBMAP_SHORT_INFO_COUNT_64;
        kern_return_t kr=mach_vm_region_recurse(get_task_map(current_task()),&addr,&size,&depth,
            (vm_region_recurse_info_t)&info,&count);
        r.kr=(uint32_t)kr;r.count=count;r.depth=depth;
        if(kr!=KERN_SUCCESS){r.reason=1;break;}
        if(count<VM_REGION_SUBMAP_SHORT_INFO_COUNT_64){r.reason=2;break;}
        if(info.is_submap){r.reason=4;break;}
        if(addr>cur){r.reason=8;break;}
        if(!size || cur-addr>=size || addr>~0ull-size){r.reason=16;break;}
        uint64_t limit=addr+size;
        /* Short VM API exposes a 32-bit object token. Compare only in
         * this query; never retain or publish the token itself. */
        if(!info.object_id)object_missing=true;
        else if(!r.segments)first_object=info.object_id;
        else if(info.object_id!=first_object)object_different=true;
        if(!r.segments){
            r.first_size=size;r.prefix=cur-addr;r.offset=info.offset;
            r.prot=info.protection;r.maxprot=info.max_protection;r.tag=info.user_tag;
            r.share=info.share_mode;r.refs=info.ref_count;r.shadow=info.shadow_depth;
            r.external=info.external_pager;r.wired=info.user_wired_count;
        }
        if(r.segments<2){
            p1557_vm_leaf &l=r.leaf[r.segments];
            l.begin=cur-start;l.covered=(limit<end?limit:end)-cur;
            l.prefix=cur-addr;l.suffix=limit-(limit<end?limit:end);l.offset=info.offset;
            l.prot=info.protection;l.maxprot=info.max_protection;l.tag=info.user_tag;
            l.share=info.share_mode;l.refs=info.ref_count;l.shadow=info.shadow_depth;
            l.external=info.external_pager;l.wired=info.user_wired_count;
        }
        r.segments++;cur=limit<end?limit:end;r.covered=cur-start;
        if(cur==end)r.suffix=limit-end;
    }
    if(!r.reason && r.covered!=bytes)r.reason=32;
    if(!r.reason && r.segments && !object_missing)r.object_relation=object_different?2u:1u;
    return r;
}
static void p1556_vm_observe(MiniIOSurface *s,size_t input_size){
    if((p1556_surface_enabled!=1 && (p1557_surface_enabled!=1 && (p1558_surface_enabled!=1 && (p1559_surface_enabled!=1 && (p1560_surface_enabled!=1 && (p1561_surface_enabled!=1 && (p1562_surface_enabled!=1 && (p1563_surface_enabled!=1 && (p1564_surface_enabled!=1 && (p1565_surface_enabled!=1 && (p1566_surface_enabled!=1 && (p1567_surface_enabled!=1 && p1568_surface_enabled!=1)))))))))))) || !s->client || s->clientTask!=current_task() || s->info.allocSize<1048576)return;
    IOLockLock(gSurfaceLock);bool tracked=p1545_surface_find(s)!=NULL;IOLockUnlock(gSurfaceLock);
    if(!tracked)return;
    p1556_vm_span q=p1556_vm_query(s->clientAddress,s->info.allocSize);
    IOLockLock(gSurfaceLock);
    if(p1545_surface_row *r=p1545_surface_find(s)){
        r->post_vm=q;r->wrap_input=(uint32_t)input_size;
        r->vm_status=q.reason?1u:q.segments==1?2u:3u;
        if(r->vm_status==2){
            r->vm_size=q.first_size;r->vm_before=q.prefix;r->vm_after=q.suffix;r->vm_offset=q.offset;
            r->vm_prot=q.prot;r->vm_max=q.maxprot;r->vm_tag=q.tag;r->vm_share=q.share;r->vm_refs=q.refs;
            r->vm_shadow=q.shadow;r->vm_external=q.external;r->vm_depth=q.depth;r->vm_wired=q.wired;
        }
    }
    IOLockUnlock(gSurfaceLock);
}
extern "C" void hakios_p1555_vm_page(unsigned page,char *out,size_t size){
    p1545_surface_row rows[2]={};unsigned count=0;
    if(!gSurfaceLock || page>=16){snprintf(out,size,"version=1 page=%u count=0 scope=vm_region_not_ownership rows=-",page);return;}
    IOLockLock(gSurfaceLock);
    count=p1545_surface_count;
    for(unsigned i=0;i<2 && page*2+i<count;i++)rows[i]=p1545_surface_rows[page*2+i];
    IOLockUnlock(gSurfaceLock);
    size_t at=(size_t)snprintf(out,size,"version=1 page=%u count=%u scope=vm_region_not_ownership rows=",page,count);
    for(unsigned i=0;i<2 && rows[i].id && at<size;i++){
        const p1545_surface_row &r=rows[i];
        int n=snprintf(out+at,size-at,"%s%u:%llu:%u:%u:%u:%llu:%llu:%llu:%llu:%u:%u:%u:%u:%u:%u:%u:%u:%u",
            i?",":"",r.id,(unsigned long long)r.gen,r.live,r.wrap_input,r.vm_status,
            (unsigned long long)r.vm_size,(unsigned long long)r.vm_before,(unsigned long long)r.vm_after,(unsigned long long)r.vm_offset,
            r.vm_prot,r.vm_max,r.vm_tag,r.vm_share,r.vm_refs,r.vm_shadow,r.vm_external,r.vm_depth,r.vm_wired);
        if(n<0 || (size_t)n>=size-at){break;}
        at+=(size_t)n;
    }
    if(!rows[0].id && at+1<size){out[at++]='-';out[at]=0;}
    if((p1556_surface_enabled==1 || (p1557_surface_enabled==1 || (p1558_surface_enabled==1 || (p1559_surface_enabled==1 || (p1560_surface_enabled==1 || (p1561_surface_enabled==1 || (p1562_surface_enabled==1 || (p1563_surface_enabled==1 || (p1564_surface_enabled==1 || (p1565_surface_enabled==1 || (p1566_surface_enabled==1 || (p1567_surface_enabled==1 || p1568_surface_enabled==1)))))))))))) && rows[0].id && at<size){
        int n=snprintf(out+at,size-at," diag=");
        if(n<0 || (size_t)n>=size-at){return;}
        at+=(size_t)n;
        for(unsigned i=0;i<2 && rows[i].id && at<size;i++){
            const p1556_vm_span &a=rows[i].pre_vm,&b=rows[i].post_vm;
            n=snprintf(out+at,size-at,"%s%u:%u:%u:%u:%u:%u:%llu:%u:%u:%u:%u:%u:%llu",i?",":"",rows[i].id,
                a.reason,a.kr,a.count,a.depth,a.segments,(unsigned long long)a.covered,
                b.reason,b.kr,b.count,b.depth,b.segments,(unsigned long long)b.covered);
            if(n<0 || (size_t)n>=size-at){break;}
            at+=(size_t)n;
        }
    }
}
/* One retained surface per page; two leaves per phase, explicit total.
 * No VM address, object ID, pixel bytes or ownership claim. */
extern "C" void hakios_p1557_leaf_page(unsigned page,char *out,size_t size){
    p1556_vm_span a={},b={};unsigned count=0,sid=0;uint64_t gen=0,birth=0;
    if(gSurfaceLock && page<32){
        IOLockLock(gSurfaceLock);
        count=p1545_surface_count;
        if(page<count){
            const p1545_surface_row &r=p1545_surface_rows[page];
            a=r.pre_vm;b=r.post_vm;sid=r.id;gen=r.gen;birth=r.birth_at;
        }
        IOLockUnlock(gSurfaceLock);
    }
    size_t at=(size_t)snprintf(out,size,"version=1 page=%u count=%u sid=%u gen=%llu birth_at=%llu pre=%u post=%u pre_rel=%u post_rel=%u scope=leaf_attrs_not_ownership rows=",page,count,sid,(unsigned long long)gen,(unsigned long long)birth,a.segments,b.segments,a.object_relation,b.object_relation);
    bool any=false;
    for(unsigned stage=0;stage<2;stage++){
        const p1556_vm_span &q=stage?b:a;
        for(unsigned i=0;i<q.segments && i<2 && at<size;i++){
            const p1557_vm_leaf &l=q.leaf[i];
            int n=snprintf(out+at,size-at,"%s%u:%u:%llu:%llu:%llu:%llu:%llu:%u:%u:%u:%u:%u:%u:%u:%u",any?",":"",stage,i,
                (unsigned long long)l.begin,(unsigned long long)l.covered,(unsigned long long)l.prefix,(unsigned long long)l.suffix,(unsigned long long)l.offset,
                l.prot,l.maxprot,l.tag,l.share,l.refs,l.shadow,l.external,l.wired);
            if(n<0 || (size_t)n>=size-at){return;}
            at+=(size_t)n;
            any=true;
        }
    }
    if(!any && at+1<size){out[at++]='-';out[at]=0;}
}
static void p1545_surface_ref(MiniIOSurface *s){
    p1545_surface_row *r=p1545_surface_find(s);if(!r)return;
    r->refs++;uint64_t tid=0,task=0;uint32_t pid=0;hakios_p1273_identity(&tid,&task,&pid);
    if(task && task!=r->task){r->consumer_task=task;r->consumer_pid=pid;}
}
/* Producer reports are untrusted observations. Match exact own-task
 * live wrapped row and extent. One publication only, no GPU authority. */
extern "C" bool hakios_p1554_caller_publish(const void *buf,size_t size){
    if((p1554_surface_enabled!=1 && p1555_surface_enabled!=1 && (p1556_surface_enabled!=1 && (p1557_surface_enabled!=1 && (p1558_surface_enabled!=1 && (p1559_surface_enabled!=1 && (p1560_surface_enabled!=1 && (p1561_surface_enabled!=1 && (p1562_surface_enabled!=1 && (p1563_surface_enabled!=1 && (p1564_surface_enabled!=1 && (p1565_surface_enabled!=1 && (p1566_surface_enabled!=1 && (p1567_surface_enabled!=1 && p1568_surface_enabled!=1))))))))))))) || size!=sizeof(p1554_caller_msg) || !gSurfaceLock)return false;
    p1554_caller_msg m={};memcpy(&m,buf,size);
    if(m.version!=1 || !m.sid || !m.page || m.head>=m.page || m.tail>=m.page ||
       m.flags>7u || m.prot>7u || m.maxprot>7u || m.nframes>3u ||
       ((m.flags&2u) && (!(m.flags&1u) || m.head || m.tail)))return false;
    for(unsigned k=0;k<m.nframes;k++){
        bool end=false;
        for(unsigned j=0;j<sizeof(m.module[k]);j++){
            unsigned char ch=m.module[k][j];
            if(!ch){end=true;break;}
            if(!((ch>='A' && ch<='Z') || (ch>='a' && ch<='z') || (ch>='0' && ch<='9') || ch=='_' || ch=='.' || ch=='-' || ch=='+'))return false;
        }
        if(!end || !m.module[k][0] || m.offsets[k]>0xffffffffull)return false;
    }
    uint64_t tid=0,task=0;uint32_t pid=0;hakios_p1273_identity(&tid,&task,&pid);
    bool accepted=false;
    IOLockLock(gSurfaceLock);
    for(unsigned i=0;i<p1545_surface_count;i++){
        p1545_surface_row &r=p1545_surface_rows[i];
        if(task && r.task==task && r.pid==pid && r.live && r.path==2 && !r.caller_valid &&
           r.id==m.sid && r.alloc==m.bytes && r.page==m.page && r.head==m.head && r.tail==m.tail &&
           !strcmp(r.name,"backboardd")){
            r.caller=m;r.caller_valid=1;accepted=true;break;
        }
    }
    IOLockUnlock(gSurfaceLock);
    return accepted;
}
extern "C" void hakios_p1554_caller_page(unsigned page,char *out,size_t size){
    p1545_surface_row row={};unsigned count=0;
    if(!gSurfaceLock || page>=32){snprintf(out,size,"version=1 page=%u count=0 sid=0 gen=0 pid=0 valid=0 flags=0 prot=0 max=0 frames=0 scope=producer_report_not_seal rows=-",page);return;}
    IOLockLock(gSurfaceLock);
    count=p1545_surface_count;if(page<count)row=p1545_surface_rows[page];
    IOLockUnlock(gSurfaceLock);
    const p1554_caller_msg &m=row.caller;
    size_t at=(size_t)snprintf(out,size,"version=1 page=%u count=%u sid=%u gen=%llu pid=%u valid=%u flags=%u prot=%u max=%u frames=%u scope=producer_report_not_seal rows=",page,count,row.id,(unsigned long long)row.gen,row.pid,row.caller_valid,m.flags,m.prot,m.maxprot,m.nframes);
    for(unsigned i=0;row.caller_valid && i<m.nframes && at<size;i++){
        int n=snprintf(out+at,size-at,"%s%s:%llx",i?",":"",m.module[i],(unsigned long long)m.offsets[i]);
        if(n<0 || (size_t)n>=size-at){break;}
        at+=(size_t)n;
    }
    if(!m.nframes && at+1<size){out[at++]='-';out[at]=0;}
}
extern "C" void hakios_p1554_extent_page(unsigned page,char *out,size_t size){
    p1545_surface_row rows[4]={};unsigned count=0,dropped=0;
    if(!gSurfaceLock || page>=8){snprintf(out,size,"version=1 page=%u count=0 dropped=0 scope=extent_not_ownership rows=-",page);return;}
    IOLockLock(gSurfaceLock);
    count=p1545_surface_count;dropped=p1545_surface_dropped;
    for(unsigned i=0;i<4 && page*4+i<count;i++)rows[i]=p1545_surface_rows[page*4+i];
    IOLockUnlock(gSurfaceLock);
    size_t at=(size_t)snprintf(out,size,"version=1 page=%u count=%u dropped=%u scope=extent_not_ownership rows=",page,count,dropped);
    for(unsigned i=0;i<4 && rows[i].id && at<size;i++){
        const p1545_surface_row &r=rows[i];
        int n=snprintf(out+at,size-at,"%s%u:%llu:%u:%llu:%u:%u:%u:%u",i?",":"",r.id,(unsigned long long)r.gen,r.pid,(unsigned long long)r.alloc,r.page,r.head,r.tail,r.live);
        if(n<0 || (size_t)n>=size-at){break;}
        at+=(size_t)n;
    }
    if(!rows[0].id && at+1<size){out[at++]='-';out[at]=0;}
}
extern "C" void hakios_p1545_surface_page(unsigned page,char *out,size_t size){
    p1545_surface_row rows[2]={};unsigned count=0,dropped=0;
    if(!gSurfaceLock || page>=16){snprintf(out,size,"version=1 count=0 rows=-");return;}
    IOLockLock(gSurfaceLock);
    count=p1545_surface_count;dropped=p1545_surface_dropped;
    for(unsigned i=0;i<2 && page*2+i<count;i++)rows[i]=p1545_surface_rows[page*2+i];
    IOLockUnlock(gSurfaceLock);
    size_t at=(size_t)snprintf(out,size,"version=1 page=%u count=%u dropped=%u scope=wrapped_lifecycle_not_write_seal rows=",page,count,dropped);
    for(unsigned i=0;i<2 && rows[i].id && at<size;i++){
        const p1545_surface_row &r=rows[i];
        int n=snprintf(out+at,size-at,"%s%u:%llu:%u:%llu:%s:%u:%u:%u:%x:%llu:%llu:%llu:%u:%u:%u:%u:%u:%u:%llu:%u:%u:%u:%u",
            i?",":"",r.id,(unsigned long long)r.gen,r.pid,(unsigned long long)r.task,r.name,r.w,r.h,r.stride,r.format,(unsigned long long)r.alloc,(unsigned long long)r.desc,(unsigned long long)r.map,r.seed,r.locks,r.device,r.refs,r.ports,r.consumer_pid,(unsigned long long)r.consumer_task,r.live,r.path,r.lookup,r.port_lookup);
        if(n<0 || (size_t)n>=size-at){break;}
        at+=(size_t)n;
    }
    if(!rows[0].id && at+1<size){out[at++]='-';out[at]=0;}
}
`);
edit('IOLockLock(gSurfaceLock);\n\tuint32_t sid = 0;', 'char p1545_creator[32]="?";\n\tif(p1545_prov_on() && s->client && alloc>=1048576)proc_selfname(p1545_creator,sizeof(p1545_creator));\n\tIOLockLock(gSurfaceLock);\n\tuint32_t sid = 0;');
edit('if (wrapped != NULL) {\n\t\ts->clientTask = current_task();','p1556_vm_span pre_vm={};\n\tif (wrapped != NULL) {\n\t\ts->clientTask = current_task();');
edit('s->clientAddress = wrapped->unsigned64BitValue();','s->clientAddress = wrapped->unsigned64BitValue();\n\t\tif((p1556_surface_enabled==1 || (p1557_surface_enabled==1 || (p1558_surface_enabled==1 || (p1559_surface_enabled==1 || (p1560_surface_enabled==1 || (p1561_surface_enabled==1 || (p1562_surface_enabled==1 || (p1563_surface_enabled==1 || (p1564_surface_enabled==1 || (p1565_surface_enabled==1 || (p1566_surface_enabled==1 || (p1567_surface_enabled==1 || p1568_surface_enabled==1)))))))))))) && alloc>=1048576){\n\t\t\tif(__atomic_fetch_add(&p1556_pre_attempts,1,__ATOMIC_RELAXED)<32)pre_vm=p1556_vm_query(s->clientAddress,alloc);else pre_vm.reason=128;\n\t\t}');
edit('sh->displayable = 1;','sh->displayable = 1;\n\tp1545_surface_birth(s,p1545_creator);\n\tif((p1556_surface_enabled==1 || (p1557_surface_enabled==1 || (p1558_surface_enabled==1 || (p1559_surface_enabled==1 || (p1560_surface_enabled==1 || (p1561_surface_enabled==1 || (p1562_surface_enabled==1 || (p1563_surface_enabled==1 || (p1564_surface_enabled==1 || (p1565_surface_enabled==1 || (p1566_surface_enabled==1 || (p1567_surface_enabled==1 || p1568_surface_enabled==1))))))))))))){if(p1545_surface_row *r=p1545_surface_find(s))r->pre_vm=pre_vm;}');
edit('IOLockLock(gSurfaceLock);\n\tref = addRef(s);\n\tret = ref ? returnSurface(ref, false, args) : kIOReturnNoMemory;\n\tif (ref != NULL && ret != kIOReturnSuccess) {\n\t\tdropRef(ref);\n\t}\n\tsurfaceUnhold(s);                       /* the creator', 'IOLockLock(gSurfaceLock);\n\tp1545_surface_event(s,1);\n\tref = addRef(s);\n\tret = ref ? returnSurface(ref, false, args) : kIOReturnNoMemory;\n\tif (ref != NULL && ret != kIOReturnSuccess) {\n\t\tdropRef(ref);\n\t}\n\tsurfaceUnhold(s);                       /* the creator');
edit('IOLockLock(gSurfaceLock);\n\tref = addRef(s);\n\tret = ref ? returnSurface(ref, false, args) : kIOReturnNoMemory;\n\tif (ref != NULL && ret != kIOReturnSuccess) {\n\t\tdropRef(ref);\n\t}\n\tsurfaceUnhold(s);                       /* the maker', 'p1555_vm_observe(s,args->structureInputSize);\n\tp1556_vm_observe(s,args->structureInputSize);\n\tIOLockLock(gSurfaceLock);\n\tp1545_surface_event(s,2);\n\tref = addRef(s);\n\tret = ref ? returnSurface(ref, false, args) : kIOReturnNoMemory;\n\tif (ref != NULL && ret != kIOReturnSuccess) {\n\t\tdropRef(ref);\n\t}\n\tsurfaceUnhold(s);                       /* the maker');
edit('ret = returnSurface(ref, false, args);\n\t}\n\tIOLockUnlock(gSurfaceLock);\n\treturn ret;', 'ret = returnSurface(ref, false, args);\n\t\tif(ret==kIOReturnSuccess)p1545_surface_event(ref->surface,3);\n\t}\n\tIOLockUnlock(gSurfaceLock);\n\treturn ret;');
edit('ret = ref ? returnSurface(ref, known, args) : kIOReturnNoMemory;','ret = ref ? returnSurface(ref, known, args) : kIOReturnNoMemory;\n\tif(ref && ret==kIOReturnSuccess)p1545_surface_event(ref->surface,4);');
edit('gSurfaceTable[s->sid] = NULL;','if(p1545_surface_row *r=p1545_surface_find(s)){r->seed=s->shared()->seed;r->live=0;}\n\tgSurfaceTable[s->sid] = NULL;');
edit('surfaceHold(surface);\n\treturn ref;','surfaceHold(surface);\n\tp1545_surface_ref(surface);\n\treturn ref;');
edit('sh->seed = seed + 1;','sh->seed = seed + 1;\n\tif(p1545_surface_row *r=p1545_surface_find(s)){r->device++;r->seed=sh->seed;}');
edit('sh->seed++;\n\t\t}', 'sh->seed++;\n\t\t\tif(p1545_surface_row *r=p1545_surface_find(ref->surface)){r->locks++;r->seed=sh->seed;}\n\t\t}');
edit('name = makeSendRight(fTask, s);','name = makeSendRight(fTask, s);\n\tif(name && p1545_prov_on()){IOLockLock(gSurfaceLock);if(p1545_surface_row *r=p1545_surface_find(s))r->ports++;IOLockUnlock(gSurfaceLock);}');
writeFileSync(path,s);
console.log('P1545 pinned wrapped lifecycle overlay verified');
