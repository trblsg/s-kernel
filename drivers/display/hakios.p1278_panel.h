#ifndef HAKIOS_P1278_PANEL_H
#define HAKIOS_P1278_PANEL_H
#include <stdint.h>
#include <stdbool.h>
/* Rev14.7: guard and DDIC Sleep-In are independent capabilities.
 * The selector is runtime-only, frozen for one OFF/ON cycle. */
enum { P147_DEEP=0,P147_SHALLOW=1,P147_GUARDED_SHALLOW=2 };
enum { P147_OFF_GUARDED_SHALLOW=3 };
static inline uint32_t p147_off_mode_for_selector(uint32_t selector){
    switch(selector){
    case P147_DEEP:return 2;
    case P147_SHALLOW:return 1;
    case P147_GUARDED_SHALLOW:return P147_OFF_GUARDED_SHALLOW;
    default:return 0;
    }
}
static inline bool p147_uses_guard(uint32_t mode){
    return mode==2 || mode==P147_OFF_GUARDED_SHALLOW;
}
static inline bool p147_trial_shallow(uint32_t mode,bool direct){
    return direct && (mode==1 || mode==P147_OFF_GUARDED_SHALLOW);
}

/* Hardware constants transcribed from Samsung's S0/S1 WQHD tables,
 * pinned e5906667068efe49ad6a5494296f77965f2e5c5e. See docs/s9-p1278.md.
 * Both variants' 128-byte DSC decoder PPS are identical. No vendor power,
 * oscillator, gamma calibration, reset or supply writes here. */
static const uint8_t p1278_wqhd_pps[128]={
 0x11,0x00,0x00,0x89,0x30,0x80,0x0B,0x90,
 0x05,0xA0,0x00,0x28,0x02,0xD0,0x02,0xD0,
 0x02,0x00,0x02,0x68,0x00,0x20,0x04,0x6C,
 0x00,0x0A,0x00,0x0C,0x02,0x77,0x01,0xE9,
 0x18,0x00,0x10,0xF0,0x03,0x0C,0x20,0x00,
 0x06,0x0B,0x0B,0x33,0x0E,0x1C,0x2A,0x38,
 0x46,0x54,0x62,0x69,0x70,0x77,0x79,0x7B,
 0x7D,0x7E,0x01,0x02,0x01,0x00,0x09,0x40,
 0x09,0xBE,0x19,0xFC,0x19,0xFA,0x19,0xF8,
 0x1A,0x38,0x1A,0x78,0x1A,0xB6,0x2A,0xF6,
 0x2B,0x34,0x2B,0x74,0x3B,0x74,0x6B,0xF4
};
struct p1278_dpu_state {
    uint32_t path,connection,start,end,src_size,src_offset,img_size,scaled_size,in_con,dpp_in,base,frame,trigger,shadow;
    uint32_t path0,path1,bg0,bg1,err_i,err_d;
    uint32_t main_win,main_channel,aux_valid;
    uint32_t enc[2][17]; /* ctrl0, ctrl3, PPS04..59 (14 words), PPS00 */
};
struct p1278_link_state {uint32_t config,resol,cprs,slice01,slice23,mask,irq,fifo,phy;};
static inline bool p1278_panel_id_ok(uint32_t id){return id==0x910443 || id==0x910453 || id==0x910444;}
static inline bool p1278_link_wqhd(const struct p1278_link_state *s){
    return (s->config & ((1u<<19)|(1u<<18)))==(1u<<19) &&
        (s->config&0x7fu)==0x7fu &&
        (s->resol&0x1fff1fffu)==((2960u<<16)|480u) &&
        (s->cprs&7u)==2 && (s->slice01&0x1fff1fffu)==((720u<<16)|720u);
}
static inline bool p1278_dpu_wqhd(const struct p1278_dpu_state *s){
    if(s->start!=0 || (s->end&0x3fff3fffu)!=((2959u<<16)|1439u) ||
       s->src_offset!=0 || (s->scaled_size&0x3fff3fffu)!=((2960u<<16)|1440u) ||
       (s->path&0x0bu)!=1 || (s->connection&7u)!=0 || s->err_i || s->err_d)return false;
    unsigned n=(s->path>>4)&3u;
    if(n!=1 && n!=3)return false;
    if((n==3)!=((s->path&(1u<<7))!=0))return false;
    for(unsigned i=0;i<2;i++)if(n&(1u<<i)){
        const uint32_t *e=s->enc[i];
        /* Encoder width can be half the decoder picture when DSCC is used.
         * Validate real geometry, 8bpp, two slices and exact chunk width. */
        if((e[0]&(1u<<28)) || ((e[0]&(1u<<3))!=0)!=(n==3) || (e[2]&0x00ffffffu)!=((128u<<16)|2960u) ||
           e[3]!=(((n==3?720u:1440u)<<16)|40u) ||
           e[4]!=((720u<<16)|720u) || ((e[0]&1u)!= (n==1)))return false;
    }
    return true;
}
static inline bool p1278_link_same(const struct p1278_link_state *a,const struct p1278_link_state *b){
    return a->config==b->config && a->resol==b->resol && a->cprs==b->cprs &&
           a->slice01==b->slice01 && a->slice23==b->slice23;
}
static inline bool p1278_dpu_same(const struct p1278_dpu_state *a,const struct p1278_dpu_state *b){
    if(a->path!=b->path || a->connection!=b->connection || a->start!=b->start || a->end!=b->end ||
       a->src_size!=b->src_size || a->src_offset!=b->src_offset || a->img_size!=b->img_size || a->scaled_size!=b->scaled_size ||
       a->path0!=b->path0 || a->path1!=b->path1 ||
       a->in_con!=b->in_con || a->dpp_in!=b->dpp_in)return false;
    for(unsigned i=0;i<2;i++)for(unsigned j=0;j<17;j++)if(a->enc[i][j]!=b->enc[i][j])return false;
    return true;
}
/* Only for the full frame AFTER a successful guarded restore.
 * During Sleep-In / pre11 the old exact invariant remains mandatory.
 * Main window5 VGF0, auxiliary window4 VGF1. Ignore neither another
 * active window nor main format/encoder/DSC geometry changes. */
static inline bool p1462_dpu_frame_same(const struct p1278_dpu_state *a,const struct p1278_dpu_state *b){
    if(!p1278_dpu_wqhd(a)||!p1278_dpu_wqhd(b))return false;
    if(p1278_dpu_same(a,b))return true;
    const uint32_t aux=0xfu<<16;
    if(a->main_win!=5 || b->main_win!=5 || a->main_channel!=1 || b->main_channel!=1 ||
       !a->aux_valid || !b->aux_valid ||
       ((a->path0^b->path0)&~aux) || ((a->path1^b->path1)&~aux) ||
       ((a->src_size^b->src_size)&0xffff0000u) ||
       (a->src_size&0xffffu)<(a->img_size&0x3fffu) ||
       (b->src_size&0xffffu)<(b->img_size&0x3fffu) ||
       ((a->dpp_in^b->dpp_in)&~8u))return false;
    /* The auxiliary channel may change only to/from VGF1, not between
     * arbitrary unused routes. Active window4 must already be validated. */
    if(((a->path1^b->path1)&aux) && (((a->path1>>16)&15u)!=2u && ((b->path1>>16)&15u)!=2u))return false;
    /* DPP alpha mode may change only when VGF1 is configured. */
    if((a->dpp_in^b->dpp_in) && (((a->path1>>16)&7u)!=2u && ((b->path1>>16)&7u)!=2u))return false;
    struct p1278_dpu_state normalized=*b;
    normalized.path0=a->path0;normalized.path1=a->path1;
    normalized.src_size=a->src_size;normalized.dpp_in=a->dpp_in;
    return p1278_dpu_same(a,&normalized);
}
/* Samsung starlte EUR rev26 DTS s6e3ha8_star_ddi: HS 898 MHz,
 * PMSK 2,276,2,20165. Real S-Boot on the test phone programs the same
 * ~898.6 MHz lane clock as P=4,M=553,S=2,K=0. regs-dsim.h +
 * dsim_reg_set_pll_freq: PHY CTRL04/05 K, 06 P/Mhi, 07 Mlo, 08 S;
 * DSIM link stable bit0, PLLCTRL enable bit23.
 *
 * This only qualifies the clock family. FFC is still forbidden unless
 * C5 was read back twice, matched the known bytes and the exact live
 * tuple remains identical to the captured tuple at the wake transaction. */
static inline bool p144_ffc_clock_ok(uint32_t stable,uint32_t enable,const uint32_t r[5]){
    if(!(stable&1u) || !(enable&(1u<<23)))return false;
    unsigned k=((r[0]&255u)<<8)|(r[1]&255u);
    unsigned p=(r[2]>>2)&63u;
    unsigned m=((r[2]&3u)<<8)|(r[3]&255u);
    unsigned s=(r[4]>>5)&7u;
    return (p==2u && m==276u && s==2u && k==20165u) ||
           (p==4u && m==553u && s==2u && k==0u);
}
/* Rev14.6: parse a complete bounded RX transaction, not an arbitrary
 * suffix of a previous one. No caller buffer publication on failure. VC0.
 * reason: 1 ACK error, 2 unknown/VC, 3 length/truncated, 4 duplicate,
 * 5 no response. Headerless payload is never treated as a new packet. */
static inline unsigned p146_rx_parse(const uint32_t *w,unsigned n,uint8_t *out,unsigned len){
    if(!len || len>40 || n>64)return 3;
    uint8_t tmp[40]={0};unsigned got=0;bool ended=false;
    for(unsigned i=0;i<n;){
        uint32_t v=w[i++];unsigned type=v&255u,size=0;
        if(type==2){if((v>>8)&0x3f3fu)return 1;continue;}
        if(type==8){ended=true;continue;}
        if(ended || got)return 4;
        if(type==0x21 || type==0x11)size=1;
        else if(type==0x22 || type==0x12)size=2;
        else if(type==0x1c || type==0x1a){
            size=(v>>8)&0xffffu;
            if(size!=len || (size+3)/4>n-i)return 3;
            for(unsigned j=0;j<size;j++)tmp[j]=(uint8_t)(w[i+j/4]>>(8*(j%4)));
            i+=(size+3)/4;got=size;continue;
        }else return 2;
        if(size!=len)return 3;
        for(unsigned j=0;j<size;j++)tmp[j]=(uint8_t)(v>>(8+8*j));
        got=size;
    }
    if(got!=len)return 5;
    for(unsigned j=0;j<len;j++)out[j]=tmp[j];
    return 0;
}
/* Awake DCS candidate: exactly one VC0 DCS response, exact length,
 * optional Samsung ACK (at most one) and terminal EOT. Inspect ALL
 * words even for ACK errors. Never publish partial/malformed payload.
 * Return 1 only for a structurally complete error ACK, 2..5 invalid.
 * Independent transactions, fresh IRQ and link boundaries are checked
 * by the caller, not inferred from packet bytes. */
static inline unsigned p1464_parse_dcs(const uint32_t *w,unsigned n,uint8_t *out,unsigned len){
    if(!len || len>40 || n>64)return 3;
    uint8_t tmp[40]={0};unsigned got=0;
    bool ack=false,err=false,eot=false;
    for(unsigned i=0;i<n;){
        uint32_t v=w[i++];unsigned type=v&255u,size=0;
        if(eot)return 4;
        if(type==2){
            if(ack)return 4;
            ack=true;err=((v>>8)&0x3f3fu)!=0;continue;
        }
        if(type==8){eot=true;continue;}
        if(got)return 4;
        if(type==0x21)size=1;
        else if(type==0x22)size=2;
        else if(type==0x1c){
            size=(v>>8)&0xffffu;
            if(size!=len || (size+3)/4>n-i)return 3;
            for(unsigned j=0;j<size;j++)tmp[j]=(uint8_t)(w[i+j/4]>>(8*(j%4)));
            i+=(size+3)/4;got=size;continue;
        }else return 2;
        if(size!=len)return 3;
        for(unsigned j=0;j<size;j++)tmp[j]=(uint8_t)(v>>(8+8*j));
        got=size;
    }
    if(err)return 1;
    if(got!=len)return 5;
    for(unsigned j=0;j<len;j++)out[j]=tmp[j];
    return 0;
}
/* Mixed BTA timeout/DONE is NOT ordinary RX success. This narrow
 * candidate requires exactly a VC0 DCS long response, WC=3, optional
 * single EOT or zero-error ACK, and a real supported ID in payload.
 * The caller checks transport flags and independently repeats DCS04.
 * Do not assume the unlogged Rev146 payload or third word. */
static inline bool p1461_mixed_id(const uint32_t *w,unsigned n,uint8_t out[3]){
    if(n<2 || n>3 || (w[0]&0x00ffffffu)!=0x0000031cu)return false;
    if(n==3 && (w[2]&255u)!=8u && (w[2]&0x00ffffffu)!=2u)return false;
    uint8_t id[3];
    if(p146_rx_parse(w,n,id,3))return false;
    uint32_t v=((uint32_t)id[0]<<16)|((uint32_t)id[1]<<8)|id[2];
    if(!p1278_panel_id_ok(v))return false;
    for(unsigned i=0;i<3;i++)out[i]=id[i];
    return true;
}
static inline bool p146_bytes_same(const uint8_t *a,const uint8_t *b,unsigned n){
    for(unsigned i=0;i<n;i++)if(a[i]!=b[i])return false;
    return true;
}
static inline bool p146_ca_valid(const uint8_t a[34]){
    if(a[0]&0xf8u)return false;
    for(unsigned i=2;i<34;i++)if(a[i]!=a[1])return true;
    return false;
}
static inline bool p146_ffc_bytes(const uint8_t a[5]){
    static const uint8_t expected[]={0x0d,0x10,0xb4,0x3e,0x01};
    return p146_bytes_same(a,expected,5);
}
/* Decode actual PMSK fields; do not substitute a nominal frequency test.
 * A second source of provenance may authorize the exact live tuple only. */
static inline bool p146_pll_same(const uint32_t a[5],const uint32_t b[5]){
    static const uint32_t mask[]={255,255,255,255,0xe0};
    for(unsigned i=0;i<5;i++)if((a[i]&mask[i])!=(b[i]&mask[i]))return false;
    return true;
}
static inline bool p146_live_ffc_ok(uint32_t stable,uint32_t enable,const uint32_t live[5],const uint32_t base[5],bool proven){
    return proven && (stable&1u) && (enable&(1u<<23)) && p146_pll_same(live,base);
}
static inline bool p144_packet_drained(uint32_t f,bool long_packet){
    return !(f&0xa00u) && (f&0x400u) && (!long_packet || (f&0x100u));
}
enum { P145_OK=0,P145_MUTEX=1,P145_ELIG=2,P145_PSR=3,P145_SHADOW=4,
       P145_TRIGGER=5,P145_MASK=6,P145_DRAIN=7,P145_CANCEL=8,
       P145_RESTORE=9,P145_LATE_SHADOW=10,P145_HELD=11 };
/* Pure admission policy: cancellation, invalid mapping and mask/shadow
 * disagreement cannot be treated as transfer-idle success. */
static inline unsigned p145_masked_reason(bool valid,bool quiet,bool off,bool mask_ok,uint32_t shadow,bool idle){
    if(!valid)return P145_ELIG;
    if(quiet && !off)return P145_CANCEL;
    if(!mask_ok)return P145_MASK;
    if(quiet && shadow)return P145_LATE_SHADOW;
    return idle?P145_OK:P145_DRAIN;
}
bool hakios_p1278_dpu_capture(struct p1278_dpu_state *s);
bool hakios_p1278_dpu_hold_begin(void);
bool hakios_p1278_dpu_hold_end(void);
bool hakios_p127144_dpu_hold_quiet(void);
bool hakios_p127144_dpu_held_quiet(uint32_t frame);
/* Refusal bits are independent so a snapshot can expose multiple mismatches. */
enum { P78_CAPTURE=1u, P78_LINK=2u, P78_DSC=4u, P78_FIFO=8u,
       P78_HOLD=16u, P78_RESTORE=32u, P78_CHANGED=64u, P78_DRAIN=128u,
       P78_ID=256u, P78_COMMAND=512u, P78_FRAME=1024u };
static inline bool p1278_fifo_drained(uint32_t f){
    return (f&0xf00u)==0x500u; /* PH/PL empty, neither full */
}
static inline bool p1278_phy_drained(uint32_t phy){
    return (phy&0x2ffu)==0xfu; /* all 4 data lanes STOP, no data/clock ULPS; clock may remain HS */
}
static inline uint32_t p1278_admission(bool captured,const struct p1278_link_state *l,const struct p1278_dpu_state *d){
    uint32_t why=0;
    if(!captured)why|=P78_CAPTURE;
    if(!p1278_link_wqhd(l))why|=P78_LINK;
    if(captured && !p1278_dpu_wqhd(d))why|=P78_DSC;
    if(!p1278_fifo_drained(l->fifo))why|=P78_FIFO;
    return why;
}
bool hakios_p1278_dpu_full_latched(uint32_t gen,uint32_t *frame,uint32_t *submitted);
bool hakios_p1278_dpu_held_idle(uint32_t frame);
bool hakios_p1278_dpu_hold_faulted(void);
bool hakios_p1271462_prepare(void);
bool hakios_p1271462_prepare_awake(void);
bool hakios_p1271465_awake_abort(void);
bool hakios_p1271466_scanout_resync(unsigned quiet_us);
void hakios_p1271462_cancel(void);
bool hakios_p1271462_park(uint32_t frame,bool commands_ok);
bool hakios_p1271462_adopt(void);
bool hakios_p1271462_finish(bool commands_ok);
int hakios_p1271462_present_enter(unsigned abi);
void hakios_p1271462_present_exit(void);
unsigned hakios_p1271462_present_phase(void);
bool hakios_p1271463_present_available(void);
void hakios_p1271462_present_cancelled(void);
#endif
