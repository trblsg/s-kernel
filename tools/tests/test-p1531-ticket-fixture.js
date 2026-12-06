const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const base=path.resolve(__dirname,'../..');
const c=fs.readFileSync(path.join(base,'drivers/power/exynos/hakios.exynos_cpufreq.c'),'utf8').replace(/\r\n/g,'\n');
const h=fs.readFileSync(path.join(base,'drivers/power/exynos/hakios.p1277_idle.h'),'utf8').replace(/\r\n/g,'\n');
const a=c.indexOf('static unsigned p1531_work_gate('),z=c.indexOf('static int p1530_work_ticket(',a);
const x=h.indexOf('static unsigned p143_thermal_mask('),y=h.indexOf('static void p143_heat_note(',x);
const p=c.indexOf('static bool p1533_busy(void)'),q=c.indexOf('\n',p);
assert(a>=0&&z>a&&x>=0&&y>x&&p>=0&&q>p);
const pre=String.raw`
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <stdio.h>
static unsigned p1530_work_state,p1531_work_reason,p1531_work_heat;
static uint32_t p1533_phase;
static uint64_t p1530_work_until,p1531_work_terminal;
static uint64_t now=100,age=0;
static bool awake=true;
static int temps[]={64000,63000,65000},battery=40;
static unsigned policy=0;
static uint64_t mach_absolute_time(void){return now;}
static bool p1530_work_awake(void){return awake;}
static int hakios_exynos_tmu_zone_mc(unsigned i){return temps[i];}
static int hakios_battery_temperature(void){return battery;}
static uint64_t hakios_exynos_tmu_age_ms(void){return age;}
static unsigned hakios_p152_state(void){return policy;}
`;
const post=String.raw`
int main(void){
    unsigned heat=99;
    for(unsigned phase=0;phase<=6;phase++){
        p1533_phase=phase;
        bool blocked=(phase>=1 && phase<=3)||phase==6;
        assert(p1531_work_gate(true,&heat)==(blocked?2u:0u) && !heat);
    }
    p1533_phase=0;
    assert(!p1531_work_gate(true,&heat)&&!heat);
    temps[0]=65000;assert(p1531_work_gate(true,&heat)==6&&heat==1);
    assert(!p1531_work_gate(false,&heat)&&!heat);
    p1530_work_state=1;p1530_work_until=200;
    p1531_work_check();assert(p1530_work_state==1);
    temps[0]=67000;p1531_work_check();assert(p1530_work_state==5&&p1531_work_reason==4&&p1531_work_heat==1&&p1531_work_terminal==now);
    p1530_work_state=2;p1531_work_check();assert(p1530_work_state==2);
    temps[0]=64000;p1530_work_state=1;now=200;p1531_work_check();assert(p1530_work_state==5&&p1531_work_reason==1);
    now=100;p1530_work_state=1;awake=false;p1531_work_check();assert(p1530_work_state==5&&p1531_work_reason==2);
    awake=true;p1530_work_state=1;age=2001;p1531_work_check();assert(p1530_work_state==5&&p1531_work_reason==3);
    age=0;policy=3;p1530_work_state=1;p1531_work_check();assert(p1530_work_state==5&&p1531_work_reason==4);
    policy=0;p1530_work_state=1;p1533_phase=6;p1531_work_check();
    assert(p1530_work_state==5&&p1531_work_reason==2);
    puts("PASS actual P1531 gate/cancel/check: headroom, hard guard, expiry, stale, ownership, claimed state and P1533 interlock");
    return 0;
}
`;
fs.writeFileSync(process.argv[2],pre+c.slice(p,q)+'\n'+h.slice(x,y)+c.slice(a,z)+post);
