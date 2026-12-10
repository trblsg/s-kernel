import {readFileSync,writeFileSync} from 'node:fs';
const x=readFileSync(new URL('../../userland/src/cputop.c',import.meta.url),'utf8').replace(/\r\n/g,'\n');
const a=x.indexOf('static bool p1557_pair_fresh('),b=x.indexOf('static bool p1552_boot(',a);
if(a<0||b<a)throw Error('pair anchor');
writeFileSync(process.argv[2],`#include <stdbool.h>
#include <stdint.h>
#include <assert.h>
#include <stdio.h>
static bool p1553_prev_unique=true;
static unsigned p1552_prev_n=12,p1557_prev_look=10;
static uint64_t p1552_prev_at=1000000000ull;
static int p1552_prev_pid=18;
${x.slice(a,b)}
int main(void){
 assert(p1557_pair_fresh(18,6000000000ull,11,1,1));
 assert(p1557_pair_fresh(18,16000000000ull,13,1,1));
 assert(!p1557_pair_fresh(18,16000000001ull,13,1,1));
 assert(!p1557_pair_fresh(18,6000000000ull,14,1,1));
 assert(!p1557_pair_fresh(19,6000000000ull,11,1,1));
 assert(!p1557_pair_fresh(18,1,11,1,1));
 p1553_prev_unique=false;assert(!p1557_pair_fresh(18,6000000000ull,11,1,1));
 puts("PASS P1557 bounded unique-thread baseline, gap, PID and legacy rejection");return 0;
}
`);
