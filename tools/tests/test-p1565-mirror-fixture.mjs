import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const s=fs.readFileSync(path.join(root,'userland/src/eagl.c'),'utf8').replace(/\r\n/g,'\n');
const a=s.indexOf('static bool p1565_mirror_cpu('),b=s.indexOf('static bool\nmirror_to_texture(',a);
assert(a>=0&&b>a);
assert(s.includes('if(!fill)p1565_mirror_probe(e,image);\n\t\treturn false;'));
fs.writeFileSync(process.argv[2],`
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
typedef unsigned GLenum,GLuint;
typedef int GLint;
typedef struct surface{uint8_t pixels[512*512*4];size_t row,alloc;uint32_t seed;} *IOSurfaceRef;
static struct surface surf;
struct image {IOSurfaceRef surface;unsigned mirror,wrapped,invert,alpha_first,format,type,plane;int width,height;size_t bytes;};
struct eagl {unsigned p12_saved_error;};
#define GL_BGRA 0x80e1
#define GL_UNSIGNED_BYTE 0x1401
#define GL_RENDERER 0x1f01
#define GL_READ_FRAMEBUFFER_BINDING 0x8caa
#define GL_PACK_ROW_LENGTH 0x0d02
#define GL_PACK_ALIGNMENT 0x0d05
#define GL_READ_FRAMEBUFFER 0x8ca8
#define GL_COLOR_ATTACHMENT0 0x8ce0
#define GL_TEXTURE_2D 0xde1
#define GL_FRAMEBUFFER_COMPLETE 0x8cd5
#define kIOSurfaceLockReadOnly 1
static bool p1565_mirror_on=true;
static unsigned mode,locked,reads,created,deleted,logs,error,read_binding=19;
static unsigned reason_seen,matched_seen,info_seen,deferred,thermal_reads;
static uint64_t mock_us=36000000;
static uint64_t now_us(void){return mock_us;}
static uint64_t mach_absolute_time(void){return 936000000;}
static const char *mock_progname(void){return "backboardd";}
#define getprogname mock_progname
static const char *hakios_gl_library(void){return "Mesa, off-screen (OSMesa)";}
static const unsigned char *glGetString(GLenum e){assert(e==GL_RENDERER);return (const unsigned char *)"Mali-G72 (Panfrost)";}
static int sysctlbyname(const char *n,void *out,size_t *len,void *in,size_t inlen){
 assert(!strcmp(n,"kern.hakios.thermal_max_mc")&&*len==sizeof(int)&&!in&&!inlen);
 thermal_reads++;*(int*)out=mode==5?65000:58000;return 0;
}
static int IOSurfaceLock(IOSurfaceRef s,unsigned flag,void *seed){assert(s==&surf&&flag==1&&!seed&&!locked);if(mode==8)return 1;locked=1;return 0;}
static int IOSurfaceUnlock(IOSurfaceRef s,unsigned flag,void *seed){assert(s==&surf&&flag==1&&!seed&&locked);locked=0;return 0;}
static void *IOSurfaceGetBaseAddress(IOSurfaceRef s){assert(locked);return s->pixels;}
static size_t IOSurfaceGetBytesPerRow(IOSurfaceRef s){return s->row;}
static size_t IOSurfaceGetAllocSize(IOSurfaceRef s){return s->alloc;}
static uint32_t IOSurfaceGetSeed(IOSurfaceRef s){return s->seed;}
static unsigned IOSurfaceGetID(IOSurfaceRef s){assert(s==&surf);return 88;}
static GLenum glGetError(void){unsigned v=error;error=0;return v;}
static void glGetIntegerv(GLenum e,GLint *v){
 switch(e){case GL_READ_FRAMEBUFFER_BINDING:*v=(int)read_binding;break;case GL_PACK_ALIGNMENT:*v=4;break;
 case 0x88ed:*v=mode==4?1:0;break;default:*v=0;break;}
}
static void glGenFramebuffers(int n,GLuint *p){assert(n==1&&!created);created++;*p=77;}
static void glBindFramebuffer(GLenum t,GLuint id){assert(t==GL_READ_FRAMEBUFFER);read_binding=id;}
static void glFramebufferTexture2D(GLenum t,GLenum a,GLenum tex,GLuint id,int level){assert(t==GL_READ_FRAMEBUFFER&&a==GL_COLOR_ATTACHMENT0&&tex==GL_TEXTURE_2D&&id==3&&!level&&read_binding==77);}
static GLenum glCheckFramebufferStatus(GLenum t){assert(t==GL_READ_FRAMEBUFFER&&read_binding==77);return mode==3?0x8cd6:GL_FRAMEBUFFER_COMPLETE;}
static void glReadPixels(GLint x,GLint y,int w,int h,GLenum f,GLenum t,void *out){
 assert(!locked&&read_binding==77&&w==1&&h==1&&f==GL_BGRA&&t==GL_UNSIGNED_BYTE);
 assert(x>=0&&x<512&&y>=0&&y<512);reads++;
 memcpy(out,surf.pixels+y*surf.row+x*4,4);
 if(mode==1&&reads==1)((uint8_t*)out)[0]^=1;
 if(mode==2&&reads==5)surf.seed++;
 if(mode==10&&reads==1)error=0x502;
}
static void glDeleteFramebuffers(int n,GLuint *p){assert(n==1&&*p==77&&read_binding==19);deleted++;}
static void say(const char *fmt,...){
 char line[512];va_list ap;va_start(ap,fmt);vsnprintf(line,sizeof(line),fmt,ap);va_end(ap);
 if(strstr(line,"p1566-mirror-defer:")){deferred++;return;}
 assert(strstr(line,"reason=")&&sscanf(strstr(line,"reason="),"reason=%u matched=%u informative=%u",&reason_seen,&matched_seen,&info_seen)==3);
 logs++;
}
`+s.slice(a,b)+`
int main(int argc,char **argv){
 mode=argc>1?(unsigned)atoi(argv[1]):0;
 surf.row=2048;surf.alloc=sizeof(surf.pixels);surf.seed=42;
 if(mode!=9)for(size_t i=0;i<sizeof(surf.pixels);i++)surf.pixels[i]=(uint8_t)(1+i%251);
 struct eagl e={0};struct image im={&surf,3,mode==7,0,0,GL_BGRA,GL_UNSIGNED_BYTE,0,512,512,sizeof(surf.pixels)};
 if(mode==12){p1567_mirror_on=true;mode=5;mock_us=36000000;for(unsigned n=0;n<12;n++){p1565_mirror_probe(&e,&im);mock_us+=2000000;}assert(deferred==12 && thermal_reads==12 && !reads);mock_us=120000000;mode=0;p1565_mirror_probe(&e,&im);assert(thermal_reads==13 && reads==5 && logs==1);mock_us+=2000000;p1565_mirror_probe(&e,&im);assert(reads==5 && logs==1);puts("PASS P1567 late cool budget reserved");return 0;}
 if(mode==13){p1567_mirror_on=p1569_mirror_on=true;mock_us=330000000;mode=0;p1565_mirror_probe(&e,&im);assert(!thermal_reads&&!reads);mock_us=380000000;mode=5;p1565_mirror_probe(&e,&im);assert(thermal_reads==1&&deferred==1&&!reads);mock_us+=2000000;mode=0;p1565_mirror_probe(&e,&im);assert(thermal_reads==2&&reads==5&&logs==1);mock_us+=2000000;p1565_mirror_probe(&e,&im);assert(reads==5&&logs==1);puts("PASS P1569 recovery-only mirror window retains thermal gate and one-shot ticket");return 0;}
 if(mode==6)error=0x501;
 if(mode==11)surf.alloc=1;
 p1565_mirror_probe(&e,&im);p1565_mirror_probe(&e,&im);
 assert(!locked&&read_binding==19&&created==deleted);
 if(mode==7){assert(!logs&&!reads&&!created);return 0;}
 if(mode==5){
  assert(deferred==1 && thermal_reads==1 && !logs && !reads && !created);
  mock_us+=1000000;mode=0;p1565_mirror_probe(&e,&im);assert(thermal_reads==1 && !reads);
  mock_us+=1000000;p1565_mirror_probe(&e,&im);assert(thermal_reads==2 && reads==5 && logs==1 && matched_seen==5);
  mock_us+=2000000;p1565_mirror_probe(&e,&im);assert(thermal_reads==2 && reads==5 && logs==1);
  puts("PASS P1566 hot defer preserves ticket, rate limit, one actual sample");return 0;
 }
 assert(logs==1);
 unsigned expected[]={0,8,7,6,3,1,2,0,4,9,6,4};
 assert(mode<sizeof(expected)/sizeof(expected[0])&&reason_seen==expected[mode]);
 if(mode==0)assert(matched_seen==5&&info_seen==5&&reads==5);
 if(mode==6)assert(e.p12_saved_error==0x501&&!reads);
 if(mode==9)assert(matched_seen==5&&!info_seen);
 if(mode==1)assert(matched_seen==4);
 puts("PASS P1565 actual mirror sampled read-only fixture");
 return 0;
}
`);
console.log('PASS P1565 extracted mirror qualification and unchanged CPU fallback');
