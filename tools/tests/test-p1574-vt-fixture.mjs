import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8').replace(/\r\n/g,'\n');
const src=read('userland/src/metalvk/HakiosMetalVK.mm');
const a=src.indexOf('static id p1574_vendor_lazy('),b=src.indexOf('/* Natural-call observation only.',a);
assert(a>=0&&b>a);
assert(src.includes('p1573_install_alignment();\n    p1574_install_capabilities();'));
assert(src.includes('p1574_check_capabilities();'));
const build=read('userland/build.sh'),pan=read('tools/mk-panvk.sh');
for(const t of ['ARM_VENDOR_ID','0x13b5','vendorID = ARM_VENDOR_ID','cmp -s','p1574-vendor-proof','libvulkan_panfrost_opt.dylib'])assert(pan.includes(t),t);
for(const t of ['P1574_VENDOR=0','p1574-vendor-proof','sha256sum "$PANVK_DIR/libvulkan_panfrost.dylib"','sha256sum "$PANVK_DIR/libvulkan_panfrost_opt.dylib"','-DS9_P1574_VENDOR=$P1574_VENDOR'])assert(build.includes(t),t);
// Mock only ObjC NSString syntax and file metadata. The actual selector,
// ABI gate, locking and state logic are extracted from the device source.
const impl=src.slice(a,b).replace('return @"ARM";','return (id)"ARM";')
.replace('[value isKindOfClass:[NSString class]] && [value isEqualToString:@"ARM"]','value && !strcmp((const char *)value,"ARM")')
.replace('struct stat st={};','struct MockStat st={};').replace('!stat(driver,&st)','!mock_stat(driver,&st)').replace('S_ISREG(st.st_mode)','((st.st_mode & 0170000)==0100000)');
fs.writeFileSync(process.argv[2],`
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdarg>
using NSUInteger=uint64_t;using id=const void *;using SEL=const char *;using IMP=void(*)();using Class=void *;
#define nil nullptr
#define S9_P1573_ALIGNMENT 16
struct MockMethod{const char *abi;IMP imp;};
using Method=MockMethod *;
enum{LAZY,OPENING,OPEN,FAILED};
static int gLock,gState;
static Class gClass=(Class)1;
static id gDevice=(id)2;
static bool p1573_alignment_installed=true,p1574_installed[2];
static unsigned p1574_counts[2],compares,matches;
static void pthread_mutex_lock(int *l){assert(!*l);*l=1;}
static void pthread_mutex_unlock(int *l){assert(*l);*l=0;}
static void _objc_msgForward(){}
static MockMethod methods[2];
static bool missing[2],add_fail;
static const char *spi[2],*driver_path;
static unsigned uid,mode;
static bool stat_fail;
struct MockStat{unsigned st_mode,st_uid;};
static int mock_stat(const char *,MockStat *s){s->st_uid=uid;s->st_mode=mode;return stat_fail?-1:0;}
static void hakios_metal_vk_driver(char *s,unsigned long n,void(*)(const char *)){snprintf(s,n,"%s",driver_path);}
static unsigned idx(SEL s){return strcmp(s,"vendorName")?1:0;}
static SEL sel_registerName(const char *s){return s;}
static Method class_getInstanceMethod(Class,SEL s){return missing[idx(s)]?nullptr:&methods[idx(s)];}
static const char *method_getTypeEncoding(Method m){return m->abi;}
static IMP method_getImplementation(Method m){return m->imp;}
static IMP class_getMethodImplementation(Class,SEL s){return methods[idx(s)].imp;}
static void *objc_getProtocol(const char *){return nullptr;}
static const char *p12751_protocol_encoding(void *,SEL s,unsigned){return spi[idx(s)];}
static void class_replaceMethod(Class,SEL s,IMP i,const char *abi){methods[idx(s)]={abi,i};}
static bool class_addMethod(Class c,SEL s,IMP i,const char *abi){if(add_fail)return false;missing[idx(s)]=false;class_replaceMethod(c,s,i,abi);return true;}
static int getpid(){return 12;}
static uint64_t mach_absolute_time(){return 1;}
static void say(const char *fmt,...){
 char buf[512];va_list a;va_start(a,fmt);vsnprintf(buf,sizeof(buf),fmt,a);va_end(a);
 if(strstr(buf,"p1574-vt-compare:")){compares++;matches+=strstr(buf,"match=1")!=nullptr;}
}
static id real_vendor(id,SEL){return (id)"ARM";}
static id wrong_vendor(id,SEL){return (id)"Apple";}
static NSUInteger real_ro(id,SEL){return 16;}
`+impl+`
static void reset(){
 gState=LAZY;p1573_alignment_installed=true;p1574_installed[0]=p1574_installed[1]=false;
 p1574_counts[0]=p1574_counts[1]=compares=matches=0;
 methods[0]={"@16@0:8",(IMP)_objc_msgForward};methods[1]={"Q16@0:8",(IMP)_objc_msgForward};
 spi[0]=methods[0].abi;spi[1]=methods[1].abi;
 driver_path="/redwood/lib/libvulkan_panfrost_opt.dylib";uid=0;mode=0100644;
 missing[0]=missing[1]=stat_fail=add_fail=false;
}
int main(){
 reset();p1574_install_capabilities();assert(p1574_installed[1]);
 assert(p1574_ro_lazy(gDevice,"iosurfaceReadOnlyTextureAlignmentBytes")==16);
#if S9_P1574_VENDOR
 assert(p1574_installed[0]&&!strcmp((const char*)p1574_vendor_lazy(gDevice,"vendorName"),"ARM"));
 assert(p1574_counts[0]==1&&gState==LAZY);
#else
 assert(!p1574_installed[0]&&!p1574_vendor_lazy(gDevice,"vendorName"));
#endif
 assert(p1574_counts[1]==1&&gState==LAZY);
 gState=OPEN;methods[0].imp=(IMP)real_vendor;methods[1].imp=(IMP)real_ro;
 p1574_check_capabilities();assert(compares==1+S9_P1574_VENDOR&&matches==compares);
 assert(!p1574_installed[0]&&!p1574_installed[1]);
 assert(!strcmp((const char*)p1574_vendor_lazy(gDevice,"vendorName"),"ARM"));
 reset();driver_path="/other/driver";p1574_install_capabilities();assert(!p1574_installed[0]&&p1574_installed[1]);
 reset();uid=501;p1574_install_capabilities();assert(!p1574_installed[0]);
 reset();mode=0100666;p1574_install_capabilities();assert(!p1574_installed[0]);
 reset();stat_fail=true;p1574_install_capabilities();assert(!p1574_installed[0]);
 reset();spi[1]="I16@0:8";p1574_install_capabilities();assert(!p1574_installed[1]);
 reset();missing[1]=true;p1574_install_capabilities();assert(p1574_installed[1]);
 reset();missing[1]=true;spi[1]=nullptr;p1574_install_capabilities();assert(!p1574_installed[1]);
 reset();p1573_alignment_installed=false;p1574_install_capabilities();assert(!p1574_installed[0]&&!p1574_installed[1]);
 reset();p1574_install_capabilities();p1574_counts[0]=1;gState=OPEN;methods[0].imp=(IMP)wrong_vendor;p1574_check_capabilities();assert(compares==1&&matches==0);
 puts("PASS P1574 exact lazy capability logic, proof/driver/ABI refusals and real comparison");
}
`);
