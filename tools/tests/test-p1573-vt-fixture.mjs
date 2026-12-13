import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8').replace(/\r\n/g,'\n');
const src=read('userland/src/metalvk/HakiosMetalVK.mm');
const a=src.indexOf('static NSUInteger p1573_alignment_lazy('),b=src.indexOf('/* Both ICDs have the same pinned ARM vendor ID;',a);
assert(a>=0&&b>a);
const install=src.indexOf('p1573_install_alignment();');
assert(install>src.indexOf('forwardBaseMethods();')&&install<src.indexOf('objc_registerClassPair(gClass);'));
assert(src.indexOf('if(p1573_alignment_deferred)p1573_check_alignment();')<src.indexOf('if(p12751_user_boot() || p1543_poster)p12751_install_alignment_observer();'));
const build=read('userland/build.sh'),runtime=read('tools/metal/mk-metal2vulkan.sh');
for(const token of ['720ef1ce9ae2a2068999a8675717418b9416283e','ce5e19e33e05e1873d38d818e23cabfe0ac708c3','const LINEAR_ALIGNMENT: u64 = 16;','C::IosurfaceReadOnlyTextureAlignmentBytes => LINEAR_ALIGNMENT,','shasum -a 256 out/ios/libmetal2vulkan.dylib','p1573-alignment-proof'])assert(runtime.includes(token),token);
assert(build.includes('P1573_ALIGN=0')&&build.includes('sha256sum "$V/libmetal2vulkan.dylib"')&&build.includes('-DS9_P1573_ALIGNMENT=$P1573_ALIGN'));
const native=read('userland/src/metalvk/NativeBridgeMetalFrontend.mm');
assert(native.match(/p1573_native_phase\(p1571OpenEnabled\(\),getprogname\(\),nowUs\(\)\)/g)?.length===2);
const c=read('drivers/gpu/mali/hakios.mali.cpp'),lab=read('drivers/gpu/mali/hakios.mali_lab.h');
for(const token of ['p1573_bo[10],stats72[3]','p1573_bo[11],stats72[4]','profile73?stats72:NULL','p1573_close[3]','p1573_close[6]'])assert(c.includes(token),token);
assert(lab.includes('p1573_bo_stats')&&lab.includes('p1573_close_stats'));
const mfc=read('userland/src/mfc_decoder.c');
for(const token of ['event=create','event=configured','event=input','scope=hardware_emit_path','scope=fallback_possible_not_selected'])assert(mfc.includes(token),token);
fs.writeFileSync(process.argv[2],`
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdarg>
using NSUInteger=uint64_t;
using id=void *;using SEL=const char *;using IMP=void(*)();using Class=void *;
struct MethodMock{const char *abi;IMP imp;};
using Method=MethodMock *;
static int gLock,gState,lockCount,realCalls;
enum{LAZY,OPENING,OPEN,FAILED};
static id gDevice=(id)1;static Class gClass=(Class)2;
static unsigned p1573_alignment_deferred;
static bool p1573_alignment_installed;
static const char *proc="CollectionsPoster",*os="20F66",*args="c68=1",*spi="Q16@0:8";
static bool readFail=false,noMethod=false,addFail=false;
static unsigned compared,actualMatch;
static void pthread_mutex_lock(int *v){assert(*v==0);*v=1;lockCount++;}
static void pthread_mutex_unlock(int *v){assert(*v==1);*v=0;}
static void _objc_msgForward(){}
static MethodMock method={"Q16@0:8",(IMP)_objc_msgForward};
static const char *getprogname(){return proc;}
static int sysctlbyname(const char *name,void *buf,size_t *len,void *,size_t){
 if(readFail)return -1;
 const char *s=!strcmp(name,"kern.bootargs")?args:os;size_t n=strlen(s)+1;
 if(n>*len)return -1;
 memcpy(buf,s,n);*len=n;return 0;
}
static bool s9_has_boot_flag(const char *s,const char *flag){return !strcmp(s,flag);}
static SEL sel_registerName(const char *s){return s;}
static Method class_getInstanceMethod(Class,SEL){return noMethod?nullptr:&method;}
static IMP class_getMethodImplementation(Class,SEL){return method.imp;}
static IMP method_getImplementation(Method m){return m->imp;}
static const char *method_getTypeEncoding(Method m){return m->abi;}
static void *objc_getProtocol(const char *){return nullptr;}
static const char *p12751_protocol_encoding(void *,SEL,unsigned){return spi;}
static void class_replaceMethod(Class,SEL,IMP imp,const char *abi){method={abi,imp};}
static bool class_addMethod(Class,SEL,IMP imp,const char *abi){if(addFail)return false;noMethod=false;method={abi,imp};return true;}
static int getpid(){return 7;}
static uint64_t mach_absolute_time(){return 1000;}
static void say(const char *f,...){
 char out[512];va_list a;va_start(a,f);vsnprintf(out,sizeof(out),f,a);va_end(a);
 if(strstr(out,"p1573-vt-compare:")){compared++;actualMatch=strstr(out,"match=1")!=nullptr;}
}
static NSUInteger real(id,SEL){realCalls++;return 16;}
static NSUInteger wrong(id,SEL){realCalls++;return 32;}
`+src.slice(a,b)+`
static void reset(){
 gState=LAZY;p1573_alignment_installed=false;p1573_alignment_deferred=0;
 method={"Q16@0:8",(IMP)_objc_msgForward};proc="CollectionsPoster";os="20F66";args="c68=1";spi="Q16@0:8";
 readFail=noMethod=addFail=false;compared=actualMatch=realCalls=0;
}
int main(){
 reset();p1573_install_alignment();
#if S9_P1573_ALIGNMENT == 16
 assert(p1573_alignment_installed&&method.imp==(IMP)p1573_alignment_lazy);
 assert(p1573_alignment_lazy(gDevice,"iosurfaceTextureAlignmentBytes")==16);
 assert(p1573_alignment_lazy(gDevice,"iosurfaceTextureAlignmentBytes")==16);
 assert(gState==LAZY&&p1573_alignment_deferred==2&&!realCalls);
 assert(p1573_alignment_lazy((id)9,"iosurfaceTextureAlignmentBytes")==0);
 gState=OPENING;assert(p1573_alignment_lazy(gDevice,"iosurfaceTextureAlignmentBytes")==0);
 gState=OPEN;method.imp=(IMP)real;p1573_check_alignment();
 assert(compared==1&&actualMatch&&!p1573_alignment_installed&&realCalls==1);
 assert(p1573_alignment_lazy(gDevice,"iosurfaceTextureAlignmentBytes")==16&&realCalls==2);
 reset();p1573_install_alignment();gState=OPEN;method.imp=(IMP)wrong;p1573_check_alignment();assert(compared==1&&!actualMatch);
 reset();p1573_install_alignment();gState=FAILED;assert(p1573_alignment_lazy(gDevice,"iosurfaceTextureAlignmentBytes")==0);
 reset();proc="PosterBoard";p1573_install_alignment();assert(!p1573_alignment_installed);
 reset();os="20F65";p1573_install_alignment();assert(!p1573_alignment_installed);
 reset();args="c67=1";p1573_install_alignment();assert(!p1573_alignment_installed);
 reset();spi="I16@0:8";p1573_install_alignment();assert(!p1573_alignment_installed);
 reset();method.abi="I16@0:8";p1573_install_alignment();assert(!p1573_alignment_installed);
 reset();readFail=true;p1573_install_alignment();assert(!p1573_alignment_installed);
 reset();method.imp=(IMP)real;p1573_install_alignment();assert(!p1573_alignment_installed);
 reset();noMethod=true;p1573_install_alignment();assert(p1573_alignment_installed&&method.imp==(IMP)p1573_alignment_lazy);
 reset();noMethod=true;spi=nullptr;p1573_install_alignment();assert(!p1573_alignment_installed);
 reset();noMethod=true;addFail=true;p1573_install_alignment();assert(!p1573_alignment_installed);
#else
 assert(!p1573_alignment_installed&&method.imp==(IMP)_objc_msgForward);
 // Keep the extracted helpers referenced under -Werror in the no-proof case.
 gState=OPEN;method.imp=(IMP)wrong;p1573_check_alignment();assert(!actualMatch);
 method.imp=(IMP)real;assert(p1573_alignment_lazy(gDevice,"iosurfaceTextureAlignmentBytes")==16);
#endif
 puts("PASS P1573 actual lazy selector, proof/ABI/OS/process refusal, real-open comparison");
}
`);
console.log('PASS P1573 build pairing, VT/MFC and native admission source contracts');
