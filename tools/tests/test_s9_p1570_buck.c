/* Execute actual manager and policy against a deterministic battery/USB bus.
 * No real hardware claims. All register writes recorded and bounded. */
#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "../../drivers/power/max77705/hakios.p1549_policy.h"
#define __unused __attribute__((unused))
#define MUIC 0x25
#define CHARGER 0x69
#define MUIC_BC_STATUS 0x08
#define MUIC_USBC_STATUS1 0x06
#define CHG_INT_OK 0xb2
#define CHG_DTLS_01 0xb4
#define CHG_CNFG_00 0xb7
#define CHG_CNFG_06 0xbd
#define say(...) ((void)printf(__VA_ARGS__))
struct sysctl_oid {int unused;};
struct sysctl_req {void *newptr;};
static char mock_out[1024];
static int mock_sysctl(struct sysctl_req *r,const void *p,size_t n){(void)r;assert(n<=sizeof(mock_out));memcpy(mock_out,p,n);return 0;}
#define SYSCTL_OUT(req,p,n) mock_sysctl(req,p,n)
#define SYSCTL_PROC(parent,id,name,type,a,b,fn,fmt,desc) static int (*const name##_mock)(struct sysctl_oid *,void *,int,struct sysctl_req *) __unused=fn
struct hakios_battery_state {bool present;int temperature_hundredths,voltage_uv,percent_hundredths,current_ua;};
static struct hakios_battery_state battery={true,3710,4264843,9971,-15000};
static uint8_t hw[256],cc[4],bc=0x82,st1=0x2f;
static uint64_t clock_ns,p1549_link_word,p1549_link_at,gen70,usb70;
static unsigned p1553_irq_block,charge_off_writes,kick_writes,down_writes;
static int last_adc=1;
static bool fail_write,fail_read,change_generation_on_write,delay_state8;
static unsigned hakios_p1568_requested(void){return 1;}
static unsigned hakios_p1567_requested(void){return 1;}
static unsigned hakios_p1550_requested(void){return 1;}
static unsigned hakios_p127142_usb_host(void){return usb70&1u;}
static unsigned hakios_display_requested_on(void){return 1;}
static uint64_t hakios_p1551_usb_identity(void){return usb70;}
static uint64_t p1570_hard_generation(void){return gen70;}
static uint64_t mach_absolute_time(void){return clock_ns;}
static void absolutetime_to_nanoseconds(uint64_t x,uint64_t *out){*out=x;}
static unsigned read8(uint8_t addr,uint8_t reg,uint8_t *out){
    if(fail_read)return 1;
    if(addr==MUIC){if(reg==MUIC_BC_STATUS)*out=bc;else if(reg==MUIC_USBC_STATUS1)*out=st1;else return 1;return 0;}
    assert(addr==CHARGER);*out=hw[reg];return 0;
}
static unsigned locked_read(uint8_t addr,uint8_t reg,uint8_t *out,uint32_t n){
    assert(addr==MUIC && reg==0x0a && n==4);if(fail_read)return 1;memcpy(out,cc,n);return 0;
}
static unsigned charger_write(uint8_t reg,uint8_t want){
    if(reg==0xbd){
        assert((want&~3u)==0x0c && (want&3u)==1u);
        /* A PD19 kick MUST be in driver-owned buck-only state. */
        assert(cc[2]!=0x19 || (hw[0xb7]==0x14 && (hw[0xb4]&15u)==8u));
        kick_writes++;
    }else if(reg==0xb7){assert(hw[reg]==0x15 && want==0x14);charge_off_writes++;}
    else{assert(reg==0xc0 && hw[reg]==0x13 && want==0x12);down_writes++;}
    if(fail_write)return 1;
    if(reg==0xbd)hw[reg]=want&~3u;
    else hw[reg]=want;
    if(reg==0xb7 && !delay_state8){hw[0xb4]=0x38;hw[0xb2]=0xcf;}
    if(change_generation_on_write)gen70++;
    return 0;
}
#include "../../drivers/power/max77705/hakios.p1549_manager.h"
static void tick(unsigned seconds){
    clock_ns=(uint64_t)seconds*1000000000ull;
    p1549_link_at=clock_ns;p1549_link_word=(1ull<<9)|256u|bc;
    p1549_manage(&battery,true);
}
static void reset(void){
    memset(hw,0,sizeof(hw));hw[0xb2]=0xdf;hw[0xb3]=0xe0;hw[0xb4]=0x33;hw[0xb7]=0x15;
    hw[0xb9]=0x49;hw[0xbb]=0x13;hw[0xbd]=0x0c;hw[0xc0]=0x13;hw[0xc3]=0x60;
    cc[0]=0;cc[1]=8;cc[2]=0;cc[3]=7;bc=0x82;st1=0x2f;
    gen70=0;usb70=3;p1553_irq_block=0;last_adc=1;
    battery=(struct hakios_battery_state){true,3710,4264843,9971,-15000};
    p1549_st=(struct p1549_state){.integrated=true};
    p1570_buck_state=(struct p1570_buck){0};p1570_buck_pub=0;
    p1549_last_kick=0;p1549_writes=p1549_verified=p1549_errors=p1549_kicks=p1549_downs=p1549_offs=0;
    p1567_wdt_reported=false;charge_off_writes=kick_writes=down_writes=0;
    fail_write=fail_read=change_generation_on_write=delay_state8=false;
    tick(155);assert(kick_writes==1 && p1570_buck_state.clean_s==155);
}
static void hard(void){cc[0]=0x71;cc[2]=0x19;gen70=7;p1553_irq_block=1;}
static void admit(void){
    hard();tick(170);assert(down_writes==1 && hw[0xc0]==0x12 && !charge_off_writes && kick_writes==1);
    tick(175);tick(180);assert(!charge_off_writes && kick_writes==1);
    tick(185);assert(charge_off_writes==1 && p1570_buck_state.owned && hw[0xb7]==0x14 && kick_writes==1);
}
int main(void){
    assert(p1570_hard_tuple(true,true,false,4,0,0x80,5,0x71,8,0x19,7));
    assert(!p1570_hard_tuple(true,true,true,4,0,0x80,5,0x71,8,0x19,7));
    assert(!p1570_hard_tuple(true,true,false,4,0x10,0x80,5,0x71,8,0x19,7));
    assert(!p1570_hard_tuple(true,true,false,4,0,0x80,5,0x71,0xa,0x19,7));
    assert(!p1570_hard_tuple(true,true,false,4,0,0x80,5,0x72,8,0x19,7));
    reset();admit();tick(190);assert(kick_writes==2 && p1570_buck_state.kicks==1 && p1549_errors==0);
    tick(195);tick(200);tick(205);assert(kick_writes==2);
    tick(210);assert(kick_writes==3);
    struct sysctl_req r={0};assert(p1570_buck_stats(NULL,NULL,0,&r)==0 && strstr(mock_out,"owned=1") && strstr(mock_out,"kicks=2"));
    r.newptr=&r;assert(p1570_buck_stats(NULL,NULL,0,&r)==EPERM);
    gen70=0;tick(215);assert(p1570_buck_state.retired);
    gen70=7;tick(230);assert(kick_writes==3 && charge_off_writes==1);
    reset();admit();for(unsigned t=190;t<=565;t+=5)tick(t);
    assert(kick_writes==19 && p1570_buck_state.kicks==18 && p1570_buck_state.retired && charge_off_writes==1);
    /* Wrong source, temperature, SOC, role, epoch and IRQ witness cannot
     * enter containment. Existing protective downshift may still occur. */
    for(unsigned k=0;k<9;k++){
        reset();hard();
        switch(k){case 0:gen70=0;break;case 1:battery.percent_hundredths=7000;break;
        case 2:battery.temperature_hundredths=4000;break;case 3:cc[3]=0x17;break;
        case 4:cc[1]=0x0a;break;case 5:usb70=5;break;case 6:hw[0xc3]=0x40;break;
        case 7:hw[0xb4]=0x3b;break;case 8:fail_read=true;break;}
        tick(170);tick(175);tick(180);tick(185);tick(190);
        assert(!charge_off_writes && kick_writes==1 && !p1570_buck_state.owned);
    }
    reset();hard();tick(170);tick(175);tick(175);tick(180);assert(!charge_off_writes);
    fail_write=true;tick(185);assert(charge_off_writes==1 && p1549_st.io_fault && p1570_buck_state.retired);
    fail_write=false;tick(190);assert(kick_writes==1 && charge_off_writes==1);
    reset();hard();tick(170);tick(175);tick(180);change_generation_on_write=true;tick(185);
    assert(p1549_st.io_fault && p1570_buck_state.retired && kick_writes==1);
    reset();delay_state8=true;admit();tick(190);tick(195);tick(200);
    assert(p1570_buck_state.retired && kick_writes==1);
    reset();admit();hw[0xb4]=0x3b;tick(190);assert(p1549_st.terminal && p1570_buck_state.retired && kick_writes==1);
    puts("PASS P1570 actual manager: exact hard reset, 3 samples, one CHG-off, buck-only WDT, bounded lease, no active-charge kick, refusal and retirement");
    return 0;
}
