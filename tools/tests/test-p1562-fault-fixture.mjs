import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
import {spawnSync} from 'node:child_process';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const [source,out]=process.argv.slice(2);
assert(source && out,'pinned sleh.c and fixture output prefix required');
const read=p=>fs.readFileSync(p,'utf8').replace(/\r\n/g,'\n');
const overlay=path.join(root,'xnu/p1562-poster-fault.mjs');
const patched=out+'-sleh.c';
const apply=f=>spawnSync(process.execPath,[overlay,f],{encoding:'utf8'});
const orig=read(source);
fs.writeFileSync(patched,orig);
let r=apply(patched);assert.equal(r.status,0,r.stderr);
const s=read(patched);
r=apply(patched);assert.equal(r.status,0,r.stderr);assert.equal(read(patched),s);
const bad=out+'-old.c';
fs.writeFileSync(bad,s.replace('#include <sys/errno.h>','#include <sys/errno.h>\n#include <sys/proc.h>'));
assert.notEqual(apply(bad).status,0,'reject incompatible cached overlay');
assert(!/^\s*#\s*include\s*[<"]sys\/proc\.h[>"]/m.test(s));
const decl=s.match(/^extern void hakios_p1562_poster_fault\([^\n]*\);$/m)?.[0];
assert(decl);
const mark='/* P1562 scoped user abort witness */';
const a=s.indexOf('\n\t'+mark),b=s.indexOf('\n\texception_triage(exc, codes, numcodes);',a);
assert(a>=0&&b>a);
const body=s.slice(a,b);
assert(body.includes('is_saved_state64(state)') && body.includes('get_saved_state_fp(state)'));
assert(!body.includes('get_saved_state_reg('));
assert(!body.includes('proc_self')&&!body.includes('printf('));
assert.equal(s.replace('\n'+decl,'').replace(body,''),orig,'overlay changes only boundary declaration and witness');
const c=read(path.join(root,'drivers/power/hakios.thermal_provider.c'));
const h=read(path.join(root,'drivers/power/hakios.thermal_provider.h'));
assert(h.includes(decl.replace('extern ','')),'BSD and Mach declaration ABI must match');
const i=c.indexOf('void hakios_p1562_poster_fault('),j=c.indexOf('\nvoid hakios_p12714_enable(',i);
assert(i>=0&&j>i);
const helper=c.slice(i,j);
fs.writeFileSync(out+'-mach.c',`
/* Model libsa/Mach type namespace: NO BSD headers. */
typedef unsigned int daddr_t;
typedef long dev_t;
typedef struct clock *clock_t;
typedef struct { unsigned long long pc,lr,sp,fp; int is64; } arm_saved_state_t;
`+decl+`
static int triaged;
static int is_saved_state64(arm_saved_state_t *s){return s->is64;}
static unsigned long long get_saved_state_pc(arm_saved_state_t *s){return s->pc;}
static unsigned long long get_saved_state_lr(arm_saved_state_t *s){return s->lr;}
static unsigned long long get_saved_state_sp(arm_saved_state_t *s){return s->sp;}
static unsigned long long get_saved_state_fp(arm_saved_state_t *s){return s->fp;}
int mock_abort(int arm64);
int mock_abort(int arm64){
    arm_saved_state_t ss={0x100000001ull,0x200000002ull,0x300000003ull,0x400000004ull,arm64},*state=&ss;
    unsigned long long fault_addr=0x500000005ull;
    unsigned esr=0x92000006;
    long long codes[1]={-7};
`+body+`
    /* Original exception path is still reached. */
    return ++triaged;
}
`);
fs.writeFileSync(out+'-bsd.c',`
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
`+decl.replace('extern ','')+`
extern int mock_abort(int arm64);
static unsigned enabled,rows,lookups;
static int pid=123;
static const char *who="PridePosterExtension";
static unsigned hakios_p1562_requested(void){return enabled;}
static void proc_selfname(char *buf,int size){++lookups;snprintf(buf,(size_t)size,"%s",who);}
static int proc_selfpid(void){return pid;}
static int record(const char *fmt,...){
    char line[512];va_list ap;va_start(ap,fmt);int n=vsnprintf(line,sizeof(line),fmt,ap);va_end(ap);
    assert(n>0 && (size_t)n<sizeof(line));
    assert(!strcmp(line,"p1562-poster-fault: pid=123 pc=100000001 far=500000005 lr=200000002 sp=300000003 fp=400000004 esr=92000006 code=-7 scope=user_abort_before_exception\\n"));
    ++rows;return n;
}
#define printf record
`+helper+`
#undef printf
int main(void){
    assert(mock_abort(1)==1 && !rows && !lookups);
    enabled=1;
    assert(mock_abort(0)==2 && !rows && !lookups);
    who="backboardd";assert(mock_abort(1)==3 && !rows && lookups==1);
    who="PridePosterExtension";pid=0;assert(mock_abort(1)==4 && !rows && lookups==2);
    pid=123;assert(mock_abort(1)==5 && rows==1);
    who="PridePosterExte";assert(mock_abort(1)==6 && rows==2);
    for(unsigned n=0;n<30;n++)mock_abort(1);
    assert(rows==16 && lookups==18);
    puts("PASS P1562 pinned Mach/BSD split, real scalar ABI, FP accessor, exact process scope and 16-row cap");
    return 0;
}
`);
console.log('PASS P1562 exact pinned overlay, idempotence and stale BSD-header rejection');
