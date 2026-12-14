import fs from 'node:fs';
import assert from 'node:assert/strict';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const read=p=>fs.readFileSync(path.join(root,p),'utf8').replace(/\r\n/g,'\n');
const src=read('userland/src/metalvk/HakiosMetalVK.mm');
const header=read('userland/src/metalvk/p1564_init.h');
const a=src.indexOf('static int p1569LoaderLock('),b=src.indexOf('static unsigned p1576RegistrationCredit;',a);
assert(a>=0&&b>a);
const acquire=src.indexOf('int lock69=coordinate69?p1569LoaderLock');
const load=src.indexOf('opener=dlopen(path, RTLD_NOW | RTLD_LOCAL);',acquire);
const release=src.indexOf('if(lock69>=0)close(lock69);',load);
const runtime=src.indexOf('bool opened=open(gDevice',release);
assert(acquire>=0&&load>acquire&&release>load&&runtime>release,'no loader lock across runtime open');
const native=read('userland/src/metalvk/NativeBridgeMetalFrontend.mm');
assert(native.includes('"/redwood/lib/HakiosMetal.bundle/HakiosMetalVK.dylib"'));
const rate=read('drivers/power/exynos/hakios.exynos_cpufreq.c');
for(const gate of ['!bounded || gov_policy!=2','c->thermal!=0 || !temp_fresh(c)','hakios_display_requested_on()!=1 || interactive(now)','!trial && !p127 && !p1533_busy() && !p1277_auto_blocks()','hakios_p124_ufs_safe() && !hakios_p124_ufs_busy()','allow=allow && p1566_streak[ci]>=3u;'])
 assert(rate.includes(gate),gate);
const charge=read('drivers/power/max77705/hakios.max77705.c');
assert(charge.includes('phase=before at=')&&charge.includes('phase=after_submit at='));
const input=read('drivers/power/max77705/hakios.p1551_input.h');
assert(input.includes('if(why || p1551_stable<3u)return;'));
assert(input.includes('scope=existing_snapshot_no_permission'));
fs.writeFileSync(process.argv[2],header+`
#include <assert.h>
#include <stdio.h>
#include <errno.h>
#define O_RDONLY 0
#define O_NOFOLLOW 1
#define O_CLOEXEC 2
#define LOCK_EX 4
#define LOCK_NB 8
#define CLOCK_UPTIME_RAW 1
struct stat {unsigned st_mode,st_uid;};
#define S_ISREG(m) (((m)&0170000u)==0100000u)
static unsigned opened,closed,tries,sleeps,mode=0100444u,uid=0,busy;
static bool open_fail,stat_fail,hard_error;
static uint64_t clock_us;
static int open(const char *p,int flags){assert(!strcmp(p,"/redwood/lib/HakiosMetal.bundle/HakiosMetalVK.dylib"));assert(flags==(O_RDONLY|O_NOFOLLOW|O_CLOEXEC));opened++;return open_fail?-1:3;}
static int close(int fd){assert(fd==3);closed++;return 0;}
static int fstat(int fd,struct stat *st){assert(fd==3);st->st_mode=mode;st->st_uid=uid;return stat_fail?-1:0;}
static uint64_t clock_gettime_nsec_np(int id){assert(id==CLOCK_UPTIME_RAW);return clock_us*1000u;}
static int flock(int fd,int flags){assert(fd==3&&flags==(LOCK_EX|LOCK_NB));tries++;if(hard_error){errno=EACCES;return -1;}if(busy){busy--;errno=EAGAIN;return -1;}return 0;}
static int usleep(unsigned us){assert(us==10000);sleeps++;clock_us+=us;return 0;}
`+src.slice(a,b)+`
static void reset(){opened=closed=tries=sleeps=busy=0;mode=0100444u;uid=0;open_fail=stat_fail=hard_error=false;clock_us=337000000ull;}
int main(){
 assert(p1564_open_window(true,"PosterBoard",337000000ull));
 assert(p1564_lock_wait(337000000ull,337100000ull));
 assert(p1565_open_phase(true,"WeatherPoster",337000000ull)==2);
 assert(p1565_stagger_us(2,"WeatherPoster")==50000);
 assert(p1569_stagger_us(true,2,"WeatherPoster",337000000ull)==450000);
 assert(p1564_forward_room(0,0)==128);
 assert(p1564_routine_log("p1569-loader:"));
 reset();assert(p1569LoaderLock(1,"WeatherPoster",clock_us)==-1&&opened==0);
 assert(p1569LoaderLock(2,"PosterBoard",clock_us)==-1&&opened==0);
 assert(p1569LoaderLock(2,"backboardd",clock_us)==-1&&opened==0);
 reset();int fd=p1569LoaderLock(2,"WeatherPoster",clock_us);assert(fd==3&&tries==1&&closed==0);close(fd);assert(closed==1);
 reset();uid=501;assert(p1569LoaderLock(2,"WeatherPoster",clock_us)==-1&&tries==0&&closed==1);
 reset();mode=0100666;assert(p1569LoaderLock(2,"WeatherPoster",clock_us)==-1&&tries==0&&closed==1);
 reset();stat_fail=true;assert(p1569LoaderLock(2,"WeatherPoster",clock_us)==-1&&closed==1);
 reset();open_fail=true;assert(p1569LoaderLock(2,"WeatherPoster",clock_us)==-1&&closed==0);
 reset();busy=2;fd=p1569LoaderLock(2,"WeatherPoster",clock_us);assert(fd==3&&tries==3&&sleeps==2);close(fd);
 reset();busy=100;assert(p1569LoaderLock(2,"WeatherPoster",clock_us)==-1&&tries==40&&closed==1&&clock_us==337400000ull);
 reset();clock_us=379990000ull;busy=100;assert(p1569LoaderLock(2,"WeatherPoster",clock_us)==-1&&tries==1&&closed==1);
 reset();hard_error=true;assert(p1569LoaderLock(2,"WeatherPoster",clock_us)==-1&&tries==1&&closed==1);
 assert(p1570_early_stagger_us(true,1,"WeatherPoster",35000000ull)==50000);
 assert(!p1570_early_stagger_us(true,1,"PosterBoard",35000000ull));
 assert(!p1570_early_stagger_us(true,1,"WeatherPoster",89990000ull));
 reset();clock_us=35000000ull;fd=p1569LoaderLock(1,"WeatherPoster",clock_us);assert(fd==3&&tries==1);close(fd);
 reset();clock_us=35000000ull;busy=100;assert(p1569LoaderLock(1,"WeatherPoster",clock_us)==-1&&tries==8&&closed==1&&clock_us==35080000ull);
 assert(p1571_open_phase(true,true,"WeatherPoster",380000000ull)==3);
 assert(p1571_stagger_us(3,"WeatherPoster",380000000ull)==100000);
 reset();clock_us=380000000ull;fd=p1569LoaderLock(3,"WeatherPoster",clock_us);assert(fd==3&&tries==1);close(fd);
 reset();clock_us=380000000ull;busy=100;assert(p1569LoaderLock(3,"WeatherPoster",clock_us)==-1&&tries==16&&closed==1&&clock_us==380160000ull);
 reset();clock_us=380000000ull;assert(p1569LoaderLock(3,"PosterBoard",clock_us)==-1&&opened==0);
 reset();clock_us=449990000ull;busy=100;assert(p1569LoaderLock(3,"WeatherPoster",clock_us)==-1&&tries==1&&closed==1);
 puts("PASS P1569 actual loader lock helper: scope, immutable inode, bounded wait and fail-open");
}
`);
console.log('PASS P1569 loader release ordering, source admission and CPU safety contract');
