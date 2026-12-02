#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../../drivers/display/hakios.p1278_panel.h"

static void bad(const uint32_t *w,unsigned n,unsigned len,unsigned want){
    uint8_t out[40];memset(out,0xa5,sizeof(out));
    assert(p146_rx_parse(w,n,out,len)==want);
    for(unsigned i=0;i<sizeof(out);i++)assert(out[i]==0xa5);
}
int main(void){
    assert(p147_off_mode_for_selector(P147_DEEP)==2);
    assert(p147_off_mode_for_selector(P147_SHALLOW)==1);
    assert(p147_off_mode_for_selector(P147_GUARDED_SHALLOW)==3);
    assert(p147_off_mode_for_selector(3)==0 && p147_off_mode_for_selector(UINT32_MAX)==0);
    assert(!p147_uses_guard(0) && !p147_uses_guard(1));
    assert(p147_uses_guard(2) && p147_uses_guard(3) && !p147_uses_guard(4));
    assert(!p147_trial_shallow(1,false) && !p147_trial_shallow(2,true));
    assert(p147_trial_shallow(1,true) && p147_trial_shallow(3,true));
    uint8_t out[40]={0};
    uint32_t id[]={0x0000031c,0x00434491,8};
    assert(!p146_rx_parse(id,3,out,3) && out[0]==0x91 && out[1]==0x44 && out[2]==0x43);
    uint32_t ca[11]={0x0000221c};
    for(unsigned i=0;i<34;i++)ca[1+i/4]|=(uint32_t)i<<(8*(i%4));
    ca[10]=8;
    assert(!p146_rx_parse(ca,11,out,34));
    for(unsigned i=0;i<34;i++)assert(out[i]==i);
    uint32_t short1[]={0x00009c21,8};
    assert(!p146_rx_parse(short1,2,out,1)&&out[0]==0x9c);
    uint32_t short2[]={0x00400422};
    assert(!p146_rx_parse(short2,1,out,2)&&out[0]==4&&out[1]==0x40);
    uint32_t ack[]={0x04840002,0x5b5f5a5e,0x80808080};
    bad(ack,3,34,1);
    bad(ack+1,2,34,2);
    bad(ca,9,34,3);
    uint32_t extra[]={0x9c21,0x9c21};
    bad(extra,2,1,4);
    uint32_t eot[]={8,0x9c21};
    bad(eot,2,1,4);
    uint32_t wrongvc[]={0x9c61};
    bad(wrongvc,1,1,2);
    bad(short2,1,1,3);
    bad(eot,1,1,5);
    uint32_t later[]={0x9c21,0x04840002};
    bad(later,2,1,1);
    uint32_t huge[]={0x00ffff1c};
    bad(huge,1,40,3);
    uint32_t f[]={0x4e,0xc5,0x09,0x14,0x40},live[]={0,0,0x12,0x29,0x40};
    assert(p144_ffc_clock_ok(1,1u<<23,f));
    assert(p144_ffc_clock_ok(1,1u<<23,live));
    assert(p146_live_ffc_ok(1,1u<<23,live,live,true));
    assert(!p146_live_ffc_ok(1,1u<<23,live,live,false));
    assert(!p146_live_ffc_ok(0,1u<<23,live,live,true));
    assert(!p146_live_ffc_ok(1,0,live,live,true));
    assert(!p146_live_ffc_ok(1,1u<<23,live,f,true));
    uint8_t ffc[]={0x0d,0x10,0xb4,0x3e,1};
    assert(p146_ffc_bytes(ffc));ffc[4]=0;assert(!p146_ffc_bytes(ffc));
    uint8_t gamma[34]={0};assert(!p146_ca_valid(gamma));gamma[0]=7;
    assert(!p146_ca_valid(gamma));gamma[1]=0x80;assert(p146_ca_valid(gamma));
    gamma[0]=0x80;assert(!p146_ca_valid(gamma));
    puts("Rev14.6.6 RX parsing, dual equivalent FFC clock families, exact live PLL provenance and CA/FFC predicates PASS");
    return 0;
}
