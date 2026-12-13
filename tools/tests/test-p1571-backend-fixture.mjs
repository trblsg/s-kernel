import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8').replace(/\r\n/g,'\n');
const drm=read('tools/mesa/hakios-drm/hakios.drm.c');
const a=drm.indexOf('static __thread bool p1571_trace_active;');
const b=drm.indexOf('static int submit(struct drm_panfrost_submit',a);
assert(a>=0&&b>a);
const e=read('userland/src/eagl.c');
const start=e.indexOf('traced71=uploadTrace71(1u,NULL,0)');
const upload=e.indexOf('glTexImage2D(image->to',start);
const end=e.indexOf('uploadTrace71(0u,trace71,14u)',upload);
assert(start>=0&&upload>start&&end>upload);
assert(drm.includes('p1571_trace_note(1u,began71)'));
assert(read('tools/mesa/zz-p12710-import-trace.patch').includes('return hakios_drm_upload_trace(op,out,count);'));
assert(read('tools/mesa/hakios-drm/xf86drm.h').includes('int hakios_drm_upload_trace(unsigned op,uint64_t *out,unsigned count);'));
fs.writeFileSync(process.argv[2],`
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#define PANFROST ((void*)1)
#define DRM_COMMAND_BASE 0x40
#define DRM_PANFROST_CREATE_BO 2
#define DRM_PANFROST_SUBMIT 0
#define DRM_PANFROST_WAIT_BO 3
#define HAKIOS_MALI_WAIT 0x7d
#define CLOCK_UPTIME_RAW 1
typedef int kern_return_t;
#define kIOReturnNoMemory 1
#define kIOReturnBadArgument 2
#define kIOReturnTimeout 3
#define kIOReturnBusy 4
#define kIOReturnNotFound 5
#define kIOReturnUnsupported 6
static void *opened=PANFROST;
static int connection, result_mock;
static bool no_op;
static uint64_t now=1000000;
static unsigned real_calls;
static __thread uint32_t p11_raw_ioreturn;
static int hakios_drm_noop(void){return no_op;}
static int noop_call(unsigned n,void *d,size_t s){(void)n;(void)d;(void)s;return 0;}
static uint64_t clock_gettime_nsec_np(int c){assert(c==1);return now;}
static kern_return_t IOConnectCallStructMethod(int conn,unsigned n,void *d,size_t s,void *o,size_t *returned){
 (void)conn;(void)n;(void)d;(void)s;(void)o;(void)returned;real_calls++;now+=7000;return result_mock;
}
`+drm.slice(a,b)+`
int main(void){
 uint64_t out[10]={0};uint64_t v=0;
 assert(call(0x42,&v,8)==0);
 assert(!hakios_drm_upload_trace(0,out,10));
 no_op=true;assert(!hakios_drm_upload_trace(1,NULL,0));no_op=false;
 opened=NULL;assert(!hakios_drm_upload_trace(1,NULL,0));opened=PANFROST;
 assert(hakios_drm_upload_trace(1,NULL,0));
 assert(!hakios_drm_upload_trace(1,NULL,0));
 assert(call(0x42,&v,8)==0);
 uint64_t map=now;now+=11000;p1571_trace_note(1,map);
 assert(call(0x40,&v,8)==0);
 result_mock=kIOReturnTimeout;assert(call(0x43,&v,8)==ETIMEDOUT && p11_raw_ioreturn==kIOReturnTimeout);
 result_mock=0;assert(call(0x7d,&v,8)==0);assert(call(0x7a,&v,8)==0);
 assert(hakios_drm_upload_trace(0,out,10));
 uint64_t expected[]={1,7,1,11,1,7,2,14,1,7};assert(!memcmp(out,expected,sizeof(out)));
 assert(!hakios_drm_upload_trace(0,out,10));
 assert(hakios_drm_upload_trace(1,NULL,0));assert(!hakios_drm_upload_trace(0,out,9));
 assert(!p1571_trace_active);
 assert(hakios_drm_upload_trace(1,NULL,0));assert(hakios_drm_upload_trace(0,out,10));
 for(unsigned i=0;i<10;i++)assert(!out[i]);
 assert(real_calls==6);
 uint64_t ext[14]={0};
 assert(hakios_drm_upload_trace(1,NULL,0));
 assert(call(0x7a,&v,8)==0 && call(0x7a,&v,8)==0 && call(0x7b,&v,8)==0);
 assert(hakios_drm_upload_trace(0,ext,14));
 assert(ext[8]==3 && ext[9]==21 && ext[10]==0x7a && ext[11]==14 && ext[12]==2 && ext[13]==7);
 assert(hakios_drm_upload_trace(1,NULL,0));assert(hakios_drm_upload_trace(0,ext,14));
 for(unsigned i=0;i<14;i++)assert(!ext[i]);
 puts("PASS P1571 actual DRM scope, category timing, return code, nesting refusal and reset");
 return 0;
}
`);
console.log('PASS P1571 backend source scope and export contract');
