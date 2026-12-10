// Pinned XNU overlay: bounded, metadata-only lifecycle for large wrapped images.
import {readFileSync,writeFileSync} from 'node:fs';
import {createHash} from 'node:crypto';
const path=process.argv[2];
let s=readFileSync(path,'utf8').replace(/\r\n/g,'\n');
if(s.includes('p1545_surface_birth('))throw Error('P1545 provenance overlay already applied');
const digest=createHash('sha256').update(s).digest('hex');
if(digest!=='af891eaddb160942d62056db2df15e7425f47e0a89df44728394f703279acdcf')throw Error('P1545 pinned MiniIOSurface source drift '+digest);
function edit(a,b){if(s.split(a).length!==2)throw Error('P1545 anchor drift '+a);s=s.replace(a,b);}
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
static inline bool p1545_prov_on(){return p1545_surface_enabled==1 || p1550_surface_enabled==1 || p1551_surface_enabled==1 || p1552_surface_enabled==1 || p1553_surface_enabled==1;}
struct p1545_surface_row {
    uint32_t id,pid,format,w,h,stride,seed,locks,device,refs,ports,consumer_pid,live,path,lookup,port_lookup;
    uint64_t gen,task,consumer_task,alloc,desc,map;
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
    uint64_t tid=0;hakios_p1273_identity(&tid,&r.task,&r.pid);
    strlcpy(r.name,creator,sizeof(r.name));
    for(unsigned i=0;i<sizeof(r.name)-1 && r.name[i];i++)if(r.name[i]<=32 || r.name[i]=='=' || r.name[i]==',' || r.name[i]==':')r.name[i]='_';
    r.name[sizeof(r.name)-1]=0;
    r.format=s->info.pixelFormat;r.w=s->info.width;r.h=s->info.height;r.stride=s->info.bytesPerRow;r.alloc=s->info.allocSize;
    r.desc=s->client->getLength();r.map=s->clientMap?s->clientMap->getLength():0;
    if(p1553_surface_enabled==1){
        uint64_t head=s->clientAddress%PAGE_SIZE,tail=(PAGE_SIZE-(head+r.alloc)%PAGE_SIZE)%PAGE_SIZE;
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
static void p1545_surface_ref(MiniIOSurface *s){
    p1545_surface_row *r=p1545_surface_find(s);if(!r)return;
    r->refs++;uint64_t tid=0,task=0;uint32_t pid=0;hakios_p1273_identity(&tid,&task,&pid);
    if(task && task!=r->task){r->consumer_task=task;r->consumer_pid=pid;}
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
        if(n<0 || (size_t)n>=size-at)break;at+=(size_t)n;
    }
    if(!rows[0].id && at+1<size){out[at++]='-';out[at]=0;}
}
`);
edit('IOLockLock(gSurfaceLock);\n\tuint32_t sid = 0;', 'char p1545_creator[32]="?";\n\tif(p1545_prov_on() && s->client && alloc>=1048576)proc_selfname(p1545_creator,sizeof(p1545_creator));\n\tIOLockLock(gSurfaceLock);\n\tuint32_t sid = 0;');
edit('sh->displayable = 1;','sh->displayable = 1;\n\tp1545_surface_birth(s,p1545_creator);');
edit('IOLockLock(gSurfaceLock);\n\tref = addRef(s);\n\tret = ref ? returnSurface(ref, false, args) : kIOReturnNoMemory;\n\tif (ref != NULL && ret != kIOReturnSuccess) {\n\t\tdropRef(ref);\n\t}\n\tsurfaceUnhold(s);                       /* the creator', 'IOLockLock(gSurfaceLock);\n\tp1545_surface_event(s,1);\n\tref = addRef(s);\n\tret = ref ? returnSurface(ref, false, args) : kIOReturnNoMemory;\n\tif (ref != NULL && ret != kIOReturnSuccess) {\n\t\tdropRef(ref);\n\t}\n\tsurfaceUnhold(s);                       /* the creator');
edit('IOLockLock(gSurfaceLock);\n\tref = addRef(s);\n\tret = ref ? returnSurface(ref, false, args) : kIOReturnNoMemory;\n\tif (ref != NULL && ret != kIOReturnSuccess) {\n\t\tdropRef(ref);\n\t}\n\tsurfaceUnhold(s);                       /* the maker', 'IOLockLock(gSurfaceLock);\n\tp1545_surface_event(s,2);\n\tref = addRef(s);\n\tret = ref ? returnSurface(ref, false, args) : kIOReturnNoMemory;\n\tif (ref != NULL && ret != kIOReturnSuccess) {\n\t\tdropRef(ref);\n\t}\n\tsurfaceUnhold(s);                       /* the maker');
edit('ret = returnSurface(ref, false, args);\n\t}\n\tIOLockUnlock(gSurfaceLock);\n\treturn ret;', 'ret = returnSurface(ref, false, args);\n\t\tif(ret==kIOReturnSuccess)p1545_surface_event(ref->surface,3);\n\t}\n\tIOLockUnlock(gSurfaceLock);\n\treturn ret;');
edit('ret = ref ? returnSurface(ref, known, args) : kIOReturnNoMemory;','ret = ref ? returnSurface(ref, known, args) : kIOReturnNoMemory;\n\tif(ref && ret==kIOReturnSuccess)p1545_surface_event(ref->surface,4);');
edit('gSurfaceTable[s->sid] = NULL;','if(p1545_surface_row *r=p1545_surface_find(s)){r->seed=s->shared()->seed;r->live=0;}\n\tgSurfaceTable[s->sid] = NULL;');
edit('surfaceHold(surface);\n\treturn ref;','surfaceHold(surface);\n\tp1545_surface_ref(surface);\n\treturn ref;');
edit('sh->seed = seed + 1;','sh->seed = seed + 1;\n\tif(p1545_surface_row *r=p1545_surface_find(s)){r->device++;r->seed=sh->seed;}');
edit('sh->seed++;\n\t\t}', 'sh->seed++;\n\t\t\tif(p1545_surface_row *r=p1545_surface_find(ref->surface)){r->locks++;r->seed=sh->seed;}\n\t\t}');
edit('name = makeSendRight(fTask, s);','name = makeSendRight(fTask, s);\n\tif(name && p1545_prov_on()){IOLockLock(gSurfaceLock);if(p1545_surface_row *r=p1545_surface_find(s))r->ports++;IOLockUnlock(gSurfaceLock);}');
writeFileSync(path,s);
console.log('P1545 pinned wrapped lifecycle overlay verified');
