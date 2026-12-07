#define HAKIOS_SOC_FIXED
/*
 * The Galaxy S9's panel brightness (starlte, Exynos 9810): a Samsung S6E3HA8 AMOLED in MIPI command mode (4 lanes, DSC)
 * on DSIM0 (0x16080000), sent its brightness through the DSIM's command FIFO while the DECON keeps showing what the
 * boot loader set up. Only with boot-arg panel=1 (and, to blank the panel for a halt that powers the phone off, halt_off=N):
 * every address below belongs to this phone.
 *
 * The panel has no DCS "set brightness" (0x51) in Samsung's tables. Its brightness is Samsung's own: a gamma (CA), the
 * AOR (B1, the part of each frame the pixels are dark) and ELVSS, behind a level-2 key and taken by F7 03. The gamma of
 * each of its 74 luminances, 2 to 400 nits, is worked out from the panel's own factory calibration, its MTP (C8), which
 * this driver reads at start; hakios.s6e3ha8_gamma.h works it out as Samsung's kernel does, and has Samsung's tables of
 * which luminance and which AOR go with each level of 0-255. A brightness is then
 *   F0 5A 5A        the level-2 key on
 *   CA + 34 bytes   the gamma of the level's row
 *   B1 hi lo        the level's AOR (0x0B76 at 0 ... 0x000C at 255)
 *   F7 03           take them
 *   F0 A5 A5        the key off
 * the first three and the last two packets of Samsung's set-bl sequence (s6e3ha8_star_a3_s0_panel.h, _s1_:
 * star_a3_s0_set_bl_cmdtbl), with the bytes Android would send for that level. These are the panel's working state:
 * a restart clears them.
 *
 * Why each register sent is safe.
 *   F0           the level-2 key: opens Samsung's registers and closes them again. Samsung sends it around every change
 *                of brightness, and this driver did already.
 *   28, 10       display off and sleep-in, only for a halt that powers the phone off (halt_off=N: hakios_s6e3ha8_blank(),
 *                drivers/power/exynos/hakios.exynos_poweroff.c), each between the level-1 key as Samsung sends them; the
 *                panel's supplies then go with PS_HOLD.
 *   9F, FC       the level-1 and level-3 keys, only around the reads at start (and 9F around the halt's 28 and 10):
 *                Samsung's resource-init sequence opens all three for the same reads at every start of the panel
 *                (star_a3_s0_res_init_cmdtbl). A key changes nothing that is shown, and each is closed again whatever
 *                the reads gave.
 *   CA           the gamma: each value is a step of one of the panel's voltage dividers, between voltages the panel
 *                makes itself (VREGOUT, VT, the next point), and is added to the panel's own calibration: it sets how
 *                bright a gray is, not a supply. Only rows worked out from this panel's MTP are sent, each value kept
 *                within the register's range as Samsung keeps it (0-255; 0-511 at gray 255). Whatever the MTP, the
 *                400-nit row comes out as the panel's calibrated gamma itself. Android sends one of these rows at
 *                every change of brightness.
 *   B1           the AOR, two bytes from Samsung's table, within the range this driver sent before (0x000C-0x0B76).
 *   F7 03        takes what was sent ("gamma update"), as before.
 * Ordinary brightness still leaves B5/F4/B4/55/B8/POC alone. Rev14.6.9's explicit Deep experiment is different:
 * before Sleep-In its one-shot vendor probe pair-reads the exact live values at Samsung's documented GPARA offsets
 * (including B5+22, B4+0x0F, B8+18, B1+6 and B8+0x53). It permits Deep only if all pairs agree and C5/CA/AOR are
 * qualified at the same brightness. After Sleep-Out it replays those captured bytes in Samsung PANEL_SET_BL order,
 * then F7 03. No ELVSS/VGH/VINT/ACL/IRC/POC value is synthesized or taken from a generic table. A failed/missing
 * capture therefore sends no experimental Deep DCS instead of guessing a panel voltage or compensation state.
 *
 * The fallback, with panel_gamma=0 or when the MTP cannot be read: the AOR alone, as before. B1 from the dimmest of
 * Samsung's table for this panel (its level 0: 0x0B76 on S0, 0x0B72 on S1; 0x0B76 when the ID was not read) to 0x000C
 * by the square of the level, gamma as the boot loader left it, so the panel goes from the boot loader's level down
 * (to about 2 % of it).
 *
 * Writing a packet: its payload, four bytes a word, into PAYLOAD (0x5C), then its header into PKTHDR (0x58): the data
 * type, and the length (or the two bytes of a short one). 0x05 a DCS command without a parameter, 0x39 one with (Samsung's
 * tables send every longer one so). Before a header, the header FIFO must have room (FIFOCTRL 0x68, bit 11 full; bit 9
 * the payload's); after it, its being sent shows as INTSRC (0x50) bit 28, written back to clear. The DSIM keeps command
 * packets out of the window the panel is reading the frame in (its TE protection), so the picture is not disturbed;
 * Android sends brightness at any moment, behind a lock.
 *
 * Reading the panel (dsim_drv.c dsim_read_data, dsim_reg.c, common_mipi_lcd.c mipi_read): first "set maximum return
 * packet size" (data type 0x37, the count in the header's first byte), so the panel answers with no more than asked;
 * then the DCS read (0x06, the register in the first byte) with PKTHDR's bit 24 set: the bus is turned round for the
 * answer. The DSIM puts the answer in its RX FIFO, read a word at a time at RXFIFO (0x60); INTSRC bit 18 says it is in
 * (RX data done, written back to clear; bit 20 a turn-round timeout, 21 a low-power receive timeout), and FIFOCTRL bit
 * 12 is set while the FIFO is empty. A word's low byte is a packet's type: 0x02 acknowledge and error report (bits 23-8
 * the errors, 0x3F3F of them real ones), 0x08 end of transmission, 0x21/0x22 (DCS) or 0x11/0x12 (generic) a short
 * answer of 1 or 2 bytes in bits 15-8 and 23-16, 0x1C (DCS) or 0x1A (generic) a long one, its length in bits 23-8 and
 * its bytes in the words after it, four a word, the first lowest. Samsung waits 100 ms for an answer, takes at most 64
 * words, and wants exactly the count asked for; so does this. (A read from an offset would be preceded by B0 <offset>,
 * data type 0x15; every read here starts at 0.) Whatever is in the RX FIFO before a read is read out first.
 * Read at start, each logged (panel_gamma=1 or 2):
 *   04, 3 bytes             the panel's ID, with no key (as Samsung's read_panel_id): which of Samsung's two tables
 *   9F A5 A5, F0 5A 5A, FC 5A 5A    the three keys opened
 *   C8, 34 bytes, twice     the MTP; the two must agree, and 34 times one byte is not an MTP
 *   CA, 34 bytes; B1, 2     the gamma and AOR the boot loader left, and which of the 74 rows that gamma is, if one is:
 *                           on the phone, the check that this calculation is Samsung's
 *   FC A5 A5, F0 A5 A5, 9F 5A 5A    the keys closed
 *
 * Boot-args:
 *   panel=1             the driver: without it nothing here runs
 *   panel_brightness=N  a brightness of 0-255 set once at start
 *   panel_gamma=2       gamma and AOR sent (the default)
 *   panel_gamma=1       the panel read and its gamma worked out and logged; the AOR alone sent
 *   panel_gamma=0       the AOR alone, nothing read: the driver as it was
 *   panel_write=0       read and calculate, but send no brightness packets (diagnostic override; writes default on)
 *   panel_sleep=1       the screen's off and on from iOS sleep and wake the panel (hakios_s6e3ha8_power(), below;
 *                       off by default: the screen is then dark by its brightness alone, as before)
 *   panel_gamma_log=1   all 74 rows in the log, as Android's kernel prints them at start ("gamma[nits] : ...")
 *                       to set beside Android's log of the same phone
 *
 * Sources: the phone's device tree (dsim@0x16080000; s6e3ha8_star_ddi: mode 2, command mode, data_lane 4, dsc_en;
 * panel_drv@001's panel-lookup), Linux's drivers/video/fbdev/exynos/dpu_9810 (dsim_drv.c, dsim_reg.c, regs-dsim.h,
 * dsim.h, panels/common_mipi_lcd.c), include/video/mipi_display.h, and panel/ (panel.c, panel_bl.c, s6e3ha8/) of the
 * S9's kernel, github.com/ExyHyperBrick/android_kernel_samsung_exynos9810, lineage-24.0 (GPL: read for these facts, not
 * copied).
 *
 * kern.hakios.brightness: 0-255, written to set it (read: what it was set to, -1 never). CTLFLAG_KERN, so that the USB
 * console's "sysctl kern.hakios.brightness" reaches it too (XNU refuses the kernel any sysctl without it, EPERM). What iOS sets reaches the
 * panel through hakios.backlight.cpp, where this driver registers at start: the display service's "brightness", and with
 * backlight=2 AppleARMBacklight's. Each set the DSIM took is logged ("s6e3ha8: brightness N sent (..., AOR 0x....)"),
 * at most once a second, with how many were left out since the last line.
 */
#include <kern/clock.h>
#include "hakios.p127545_disp_access.h" /* staged by drivers/map into bsd/dev */
#include "hakios.p1278_panel.h"
#include <kern/locks.h>
#include <kern/thread_call.h>
#if __has_include(<kern/hakios_p125.h>)
#include <kern/hakios_p125.h>
#endif
#include <libkern/libkern.h>
#include <mach/mach_time.h>
#include <mach/mach_types.h>
#include <pexpert/pexpert.h>
#include <sys/sysctl.h>
#include <sys/systm.h>
#include <sys/hakios.exynos_soc.h>
#include "hakios.s6e3ha8_gamma.h"
#include <sys/hakios.log.h>
#include <sys/hakios.xnu.h>
#include <dev/hakios.drivers.h>

extern void IOSleep(unsigned milliseconds);
extern int hakios_panel_register(const char *name, int (*set)(int level));     /* hakios.backlight.cpp */

SYSCTL_DECL(_kern_hakios);

#define DSIM_PA         EXYNOS_DSIM0_PA
#define DSIM_CONFIG     0x4C
#define  PER_FRAME_READ (1u << 8)       /* (a read only once a frame; Samsung leaves it off) */
#define DSIM_INTSRC     0x50
#define  SFR_PH_EMPTY   (1u << 28)
#define  LPRX_TIMEOUT   (1u << 21)
#define  BTA_TIMEOUT    (1u << 20)
#define  RX_DATA_DONE   (1u << 18)
#define  RX_BUS_TURN    (1u << 25) /* Samsung DSIM_INTSRC_BUS_TURN_OVER */
#define  RX_ECC_ERROR   (1u << 15)
#define  RX_IRQ_OWNED   (RX_DATA_DONE|BTA_TIMEOUT|LPRX_TIMEOUT|RX_BUS_TURN|RX_ECC_ERROR)
#define DSIM_PKTHDR     0x58
#define  PKTHDR_BTA     (1u << 24)      /* turn the bus round after this packet: the panel answers */
#define DSIM_PAYLOAD    0x5C
#define DSIM_RXFIFO     0x60
#define DSIM_FIFOCTRL   0x68
#define  EMPTY_RX       (1u << 12)
#define  FULL_PH        (1u << 11)
#define  EMPTY_PH       (1u << 10)      /* (the header FIFO empty: Samsung takes that for "sent" as well) */
#define  FULL_PL        (1u << 9)
#define  EMPTY_PL       (1u << 8)
#define RX_WORDS        64              /* Samsung's DSIM_RX_FIFO_MAX_DEPTH */

#define DCS_SHORT       0x05
#define DCS_READ        0x06
#define MAX_RETURN      0x37            /* set maximum return packet size */
#define DCS_LONG        0x39
#define RX_ACK_ERROR    0x02
#define RX_EOT          0x08
#define RX_GEN_SHORT_1  0x11
#define RX_GEN_SHORT_2  0x12
#define RX_GEN_LONG     0x1A
#define RX_DCS_LONG     0x1C
#define RX_DCS_SHORT_1  0x21
#define RX_DCS_SHORT_2  0x22
#define RX_ERRORS       0x3F3F          /* MIPI_DSI_ERR_BIT_MASK */

#define REG_ID          0x04
#define REG_MTP         0xC8
#define REG_GAMMA       0xCA
#define REG_AOR         0xB1

#define AOR_BRIGHTEST   0x000C
#define AOR_DIMMEST     0x0B76

static vm_offset_t dsim;
static lck_mtx_t *panel_lock;
static int panel_level = -1;
/* A partial deep restore is not a normal brightness target. Reboot
 * clears the latch, never an automatic retry after partial GPARA. */
static bool p144_ddic_fenced;
/* Rev1463 direct repair is opt-in, one attempt per boot. The backlight
 * path must not issue vendor packets while the DDIC is in Sleep-In. */
static bool p1463_direct,p1463_attempted,p1463_brightness_blocked;
/* Rev14.7: explicit per-boot trial selector; hardware writes remain disabled. */
static uint32_t p147_selector=P147_DEEP;
static bool p147_shallow_blocked;
static int p147_sent_level=-1;
static uint32_t p147_dcs28,p147_dcs29,p147_brightness_updates,p147_sleep_in_attempts,p147_sleep_out_attempts,p147_decoder_attempts,p147_replay_attempts;
static uint64_t p147_off_at,p147_off_ms;
static uint32_t p148_rearms,p148_off_live;
extern bool hakios_p148_auto_wake(void);
extern bool hakios_p148_dpu_parked(void);
static bool p147_is_shallow(uint32_t mode){return p147_trial_shallow(mode,p1463_direct);}
static uint32_t p1463_deferred_brightness,p1463_direct_reason,p1463_reprime,p1463_origin;
/* Rev1464 optional awake qualification, separate from the proven boot ID.
 * state 0=waiting, 1=running, 2=finished, 3=skipped, 4=unsafe.
 * The first real OFF never waits for a pending optional worker. */
static thread_call_t p1464_capture_call;
static uint32_t p1464_state,p1464_queued,p1464_checks,p1464_reason;
static uint32_t p1464_frame,p1464_candidates,p1464_pairs,p1464_mismatches;
static uint32_t p1464_last_reg,p1464_last_reason,p1464_last_irq;
struct p1464_rx_trace {uint32_t reg,len,n,pre,first,irq,reason,clean,word[RX_WORDS];};
static struct p1464_rx_trace p1464_traces[8];
static uint32_t p1464_trace_count;
static uint32_t p1464_selected,p1464_dropped,p1464_host_done;
static bool p1464_transport_bad,p1464_id_conflict,p1464_window;
static bool p1465_vendor_qualified,p1465_direct_disabled,p1465_cleanup_ok;
static uint32_t p1465_stage,p1465_probe_requests;
static uint32_t p1466_auto_resync,p1466_manual_resync,p1466_resync_fail;
static bool p1467_direct_armed;
static uint32_t p1467_arm_seq,p1467_arm_consumed,p1467_arm_expired,p1467_arm_rejected;
static uint64_t p1467_arm_until;
/* Rev14.6.8 DDIC wake variants. Variant is selected while awake before
 * arming and frozen into p1468_selected when the one-shot OFF is admitted.
 * 0: stock post-11 half + SHORT (default)
 * 1: Rev14.6.7 legacy post-11 COMP0/COMP1/PPS reprime + SHORT
 * 2: stock post-11 half without SHORT for packet-encoding isolation. */
enum { P1468_STOCK_SHORT=0,P1468_LEGACY_REPRIME=1,P1468_STOCK_LONG2=2 };
static uint32_t p1468_variant=P1468_STOCK_SHORT,p1468_selected=P1468_STOCK_SHORT;
static uint32_t p1468_variant_changes,p1468_stock_replays,p1468_legacy_replays;
/* Rev14.6.9: default test replays the exact live Samsung PANEL_SET_BL
 * state captured by the explicit awake vendor probe. No guessed voltage,
 * ACL, IRC or POC value is ever written. */
enum { P1469_BASELINE=0,P1469_CAPTURED_SETBL=1 };
static uint32_t p1469_restore=P1469_CAPTURED_SETBL,p1469_selected=P1469_CAPTURED_SETBL;
static uint32_t p1469_changes,p1469_capture_ok,p1469_setbl_runs,p1469_setbl_steps,p1469_setbl_failed;
static int p1464_brightness_sent=-1;
static void p1464_kick(void);
static bool p1469_restore_ready(void);
extern bool hakios_p1271463_power_idle(void);
extern unsigned hakios_p1271463_thermal_stopped(void);
static uint32_t panel_failures, read_failures, panel_id;
static int panel_write = 1;

/* the gamma, once worked out from the MTP at start (read only after) */
static struct ha8_work gamma_work;
static uint8_t gamma_rows[HA8_ROWS][HA8_CA];
static const struct ha8_panel *gamma_panel;
static bool gamma_ready;
/* Read only at boot or explicit awake diagnostic. Sticky read fence does
 * not stop ordinary display writes; it prevents accepting a late reply
 * as another command's data. panel_lock serializes all callers. */
static uint32_t p146_rx_reads,p146_rx_ok,p146_rx_reason,p146_rx_stale,p146_rx_discard,p146_rx_irq;
static bool p146_rx_fenced;
/* Exception is confined to the two boot DCS04 identity transactions.
 * Mixed timeout candidates never qualify vendor data or awake probes. */
static bool p1461_id_window,p1461_id_verified;
static uint32_t p1461_id_attempts,p1461_id_mixed,p1461_id_reason,p1461_rx_first,p1461_rx_pre;
/* Retained subgates for strict RX, including late IRQ and raw payload. */
static uint32_t p1462_rx_sub,p1462_rx_n,p1462_rx_word[RX_WORDS];
static void p1462_record_rx(const uint32_t *w,unsigned n){
    p1462_rx_n=n;
    for(unsigned i=0;i<n;i++)p1462_rx_word[i]=w[i];
}
static uint8_t p146_restore_gamma[HA8_CA];
static bool p146_restore_ca; /* scoped to the deep wake brightness call */

/* a moment `us` microseconds from now, by the clock: a loop bounded by it spins, where delay() would sleep a tick */
static uint64_t
deadline_us(uint64_t us)
{
	uint64_t interval;

	nanoseconds_to_absolutetime(us * NSEC_PER_USEC, &interval);
	return mach_absolute_time() + interval;
}

static inline uint32_t
rd(uint32_t off)
{
	return *(volatile uint32_t *)(dsim + off);
}

static inline void
wr(uint32_t off, uint32_t v)
{
	*(volatile uint32_t *)(dsim + off) = v;
}

/* Bounded host FIFO completion, never proof of DDIC acceptance. */
static bool
dsim_packet(uint32_t header, const uint8_t *payload, uint32_t len)
{
	uint64_t deadline = deadline_us(50000);

	while (!p144_packet_drained(rd(DSIM_FIFOCTRL),true) && mach_absolute_time() < deadline) {
	}
	if (!p144_packet_drained(rd(DSIM_FIFOCTRL),true) || mach_absolute_time()>=deadline) {
        say("p127144-packet: admission_timeout type=%02x len=%u fifo=%x\n",header&255,len,rd(DSIM_FIFOCTRL));
		return false;
	}
	wr(DSIM_INTSRC, SFR_PH_EMPTY);
	for (uint32_t i = 0; i < len; i += 4) {
		uint32_t word = 0;

		for (uint32_t j = 0; j < 4 && i + j < len; j++) {
			word |= (uint32_t)payload[i + j] << (8 * j);
		}
		wr(DSIM_PAYLOAD, word);
	}
	wr(DSIM_PKTHDR, header);
	/* One budget including admission, and actual payload drain for long writes. */
    uint32_t f;
    do {f=rd(DSIM_FIFOCTRL);if(p144_packet_drained(f,len!=0))break;}
    while(mach_absolute_time()<deadline);
    bool sent=p144_packet_drained(f,len!=0) && mach_absolute_time()<=deadline;
    if(!sent)say("p127144-packet: timeout type=%02x len=%u fifo=%x irq=%x\n",header&255,len,f,rd(DSIM_INTSRC));

	wr(DSIM_INTSRC, SFR_PH_EMPTY);
	return sent;
}

/* one DCS command: a byte alone short, anything longer long */
static bool
dsim_send(const uint8_t *data, uint32_t len)
{
	if (len == 1) {
		return dsim_packet(DCS_SHORT | (uint32_t)data[0] << 8, NULL, 0);
	}
	return dsim_packet(DCS_LONG | (len & 0xff) << 8 | (len >> 8) << 16, data, len);
}

/* Drain the whole RX FIFO, including data after a malformed header.
 * One wall-clock budget, 64 words per boundary; never reset FIFO/PHY.
 * After RX_DONE, require an empty FIFO and stopped lanes for 1ms.
 * No subsequent BTA on an ambiguous/late response boundary. */
static bool p146_rx_collect(uint32_t *w,unsigned *n,uint64_t until){
    uint64_t quiet=0;
    for(;;){
        uint64_t now=mach_absolute_time();
        if(now>=until)return false;
        if(!(rd(DSIM_FIFOCTRL)&EMPTY_RX)){
            if(*n>=RX_WORDS)return false;
            w[(*n)++]=rd(DSIM_RXFIFO);quiet=0;
        }else if(p1278_phy_drained(rd(0x1c))){
            if(!quiet)quiet=deadline_us(1000);
            else if(now>=quiet)return true;
        }else quiet=0;
    }
}
static void p1461_log_id_words(const uint32_t *w,unsigned n,unsigned reason,uint32_t first,uint32_t final){
    say("p1271461-id-rx: attempt=%u reason=%u words=%u pre=%08x first_irq=%08x final_irq=%08x\n",
        p1461_id_attempts,reason,n,p1461_rx_pre,first,final);
    for(unsigned i=0;i<n;i++)say("p1271461-id-word: attempt=%u index=%u word=%08x\n",p1461_id_attempts,i,w[i]);
}
static bool
dsim_read_bounded(uint8_t reg, uint8_t *buf, uint32_t len, uint32_t timeout_us)
{
    uint32_t w[RX_WORDS];unsigned n=0,why=0;
    bool boot_id=p1461_id_window && reg==REG_ID && len==3;
    bool clean_pre=false;
    uint32_t first_irq=0,irq=0;
    if(p146_rx_fenced || !len || len>40)return false;
    p1461_rx_first=p1461_rx_pre=p146_rx_irq=0;p1462_rx_sub=p1462_rx_n=0;
    p146_rx_reads++;
    /* Establish a clean boundary before starting a new transaction. */
    if(!p146_rx_collect(w,&n,deadline_us(10000))){
        p146_rx_stale+=n;why=6;goto fence;
    }
    p146_rx_stale+=n;clean_pre=n==0;n=0;
    wr(DSIM_INTSRC,RX_IRQ_OWNED);
    p1461_rx_pre=rd(DSIM_INTSRC);
    if(p1461_rx_pre&RX_IRQ_OWNED){why=6;goto fence;}
    if(!dsim_packet(MAX_RETURN|len<<8,NULL,0) ||
       !dsim_packet(DCS_READ|(uint32_t)reg<<8|PKTHDR_BTA,NULL,0)){
        why=7;goto fence;
    }
    uint64_t until=deadline_us(timeout_us);
    bool timely=false;
    while(mach_absolute_time()<until){
        uint32_t observed=rd(DSIM_INTSRC);irq|=observed;
        if(!first_irq && (observed&RX_IRQ_OWNED))first_irq=observed;
        if(observed&RX_DATA_DONE){timely=true;break;}
        if(observed&(LPRX_TIMEOUT|RX_ECC_ERROR))break;
        /* BTA_TOUT can precede RX_DONE on this live DSIM. Only the boot
         * identity path waits for fresh DONE within the original budget. */
        if(!boot_id && (observed&BTA_TIMEOUT))break;
    }
    p1461_rx_first=first_irq;p146_rx_irq=irq;
    bool boundary=p146_rx_collect(w,&n,deadline_us(10000));
    irq|=rd(DSIM_INTSRC);p146_rx_irq=irq;
    if(!boundary){why=8;goto fence;}
    if(!timely || (irq&(LPRX_TIMEOUT|RX_ECC_ERROR))){
        p1462_rx_sub=(!timely?1u:0u)|((irq&LPRX_TIMEOUT)?2u:0u)|((irq&RX_ECC_ERROR)?4u:0u);
        why=9;goto fence;
    }
    if(irq&BTA_TIMEOUT){
        /* Rev146 log: 1600031c, 3 words, IRQ03140000. A good header
         * alone proves nothing. Require a clean independent boundary,
         * fresh bus turnover, exact DCS ID response and known ID.
         * Candidate is only published globally after the second match. */
        p1462_rx_sub=(!boot_id?8u:0u)|(!clean_pre?16u:0u)|
            (!(irq&RX_BUS_TURN)?32u:0u)|((irq&((1u<<27)|(1u<<23)|(1u<<22)))?64u:0u)|
            (!p1278_fifo_drained(rd(DSIM_FIFOCTRL))?128u:0u);
        if(!p1462_rx_sub && !p1461_mixed_id(w,n,buf))p1462_rx_sub=256;
        if(p1462_rx_sub){why=9;goto fence;}
        p1461_id_mixed++;
    }else{
        why=p146_rx_parse(w,n,buf,len);
        if(why)goto fail;
    }
    p146_rx_ok++;p146_rx_reason=0;p1462_record_rx(w,n);
    wr(DSIM_INTSRC,RX_IRQ_OWNED);
    if(boot_id)p1461_log_id_words(w,n,0,first_irq,irq);
    return true;
fence:
    p146_rx_fenced=true;
    /* Best-effort bounded cleanup, never a second command or reset. */
    if(n<RX_WORDS)(void)p146_rx_collect(w,&n,deadline_us(10000));
fail:
    p146_rx_reason=why;p146_rx_discard+=n;p1462_record_rx(w,n);
    wr(DSIM_INTSRC,RX_IRQ_OWNED);
    if(boot_id)p1461_log_id_words(w,n,why,first_irq,p146_rx_irq);
    if(read_failures++<12)say("p127146-rx: reg=%02x len=%u reason=%u words=%u first=%08x irq=%x fifo=%x fenced=%u\n",
        reg,len,why,n,n?w[0]:0,p146_rx_irq,rd(DSIM_FIFOCTRL),p146_rx_fenced);
    return false;
}

/* Two separate transactions, with fresh pre-boundaries and W1C of
 * owned RX flags in each. Never publish a single mixed candidate. */
static bool p1461_boot_read_id(uint8_t out[3]){
    uint8_t a[3]={0},b[3]={0};
    p1461_id_window=true;p1461_id_verified=false;p1461_id_attempts=1;
    bool ok=dsim_read_bounded(REG_ID,a,3,100000);
    if(ok){p1461_id_attempts=2;ok=dsim_read_bounded(REG_ID,b,3,100000);}
    p1461_id_window=false;
    p1461_id_reason=ok?0:1;
    if(ok && (!p146_bytes_same(a,b,3) || !(a[0]|a[1]|a[2]))){p1461_id_reason=2;ok=false;}
    if(ok){for(unsigned i=0;i<3;i++)out[i]=a[i];p1461_id_verified=true;}
    else{p146_rx_fenced=true;for(unsigned i=0;i<3;i++)out[i]=0;}
    say("p1271461-id: verified=%u attempts=%u mixed=%u reason=%u first=%02x%02x%02x second=%02x%02x%02x\n",
        p1461_id_verified,p1461_id_attempts,p1461_id_mixed,p1461_id_reason,a[0],a[1],a[2],b[0],b[1],b[2]);
    return ok;
}

/* Rev145 DCS04 compatibility: preserve first terminal IRQ / FIFO wait
 * and Samsung ACK mask. Never use this path for calibration or awake BTA.
 * Record every attempt, not just a console line lost before serial attach. */
#define P1466_TAIL_WORDS 8
struct p1462_id_trace {
    uint32_t n,stale,pre,first_irq,final_irq,fifo,reason,got;
    uint32_t tail_n,tail_bad,tail_irq,tail_fifo;
    uint32_t word[RX_WORDS],stale_word[RX_WORDS],tail_word[P1466_TAIL_WORDS];
};
static struct p1462_id_trace p1462_id_trace[3];
static unsigned p1462_id_count,p1462_id_source;
static bool p1462_boot_calibration_skipped,p1466_boot_tail_armed;
static uint32_t p1466_late_tail_n,p1466_late_tail_bad,p1466_late_tail_word[P1466_TAIL_WORDS];
static bool p1466_tail_word_ok(uint32_t word){
    switch(word&0xffu){
    case RX_EOT:return true;
    case RX_ACK_ERROR:return ((word>>8)&RX_ERRORS)==0;
    default:return false;
    }
}
static void p1466_collect_boot_tail(struct p1462_id_trace *t){
    uint64_t until=deadline_us(3000);
    while(mach_absolute_time()<until){
        if(!(rd(DSIM_FIFOCTRL)&EMPTY_RX)){
            uint32_t word=rd(DSIM_RXFIFO);
            if(t->tail_n<P1466_TAIL_WORDS)t->tail_word[t->tail_n++]=word;
            else t->tail_bad=1;
            if(!p1466_tail_word_ok(word))t->tail_bad=1;
        }else IOSleep(1);
    }
    t->tail_irq=rd(DSIM_INTSRC);t->tail_fifo=rd(DSIM_FIFOCTRL);
    if(!(t->tail_fifo&EMPTY_RX))t->tail_bad=1;
}
static bool
p1462_rx_pop(uint32_t *word, uint64_t us)
{
	uint64_t deadline = deadline_us(us);

	while ((rd(DSIM_FIFOCTRL) & EMPTY_RX) && mach_absolute_time() < deadline) {
	}
	if (rd(DSIM_FIFOCTRL) & EMPTY_RX) {
		return false;
	}
	*word = rd(DSIM_RXFIFO);
	return true;
}

/* a DCS read of `len' bytes (1-40) of register `reg' (dsim_read_data): true when exactly that many came */
static bool
p1462_legacy_id(uint8_t *buf,struct p1462_id_trace *t)
{
	const uint8_t reg=REG_ID;const uint32_t len=3,timeout_us=100000;
	uint32_t word = 0, first = 0, got = 0, words = 0, stale = 0, intsrc;
	const char *why = NULL;unsigned reason=0;
	uint64_t deadline;

	while (!(rd(DSIM_FIFOCTRL) & EMPTY_RX) && stale < RX_WORDS) {
		t->stale_word[stale]=rd(DSIM_RXFIFO);
		stale++;
	}
	t->stale=stale;t->pre=rd(DSIM_INTSRC);
	if(!(rd(DSIM_FIFOCTRL)&EMPTY_RX)){reason=1;why="stale FIFO overflow";goto out;}
	wr(DSIM_INTSRC, RX_DATA_DONE | BTA_TIMEOUT | LPRX_TIMEOUT);
	if (!dsim_packet(MAX_RETURN | len << 8, NULL, 0) ||
	    !dsim_packet(DCS_READ | (uint32_t)reg << 8 | PKTHDR_BTA, NULL, 0)) {
		reason=2;why = "the request was not sent";
		goto out;
	}
	for (deadline = deadline_us(timeout_us); !(rd(DSIM_INTSRC) & (RX_DATA_DONE | BTA_TIMEOUT | LPRX_TIMEOUT)) &&
	    mach_absolute_time() < deadline;) {
	}
	t->first_irq=rd(DSIM_INTSRC);
	/* (an answer in the FIFO is read even without RX data done: whether INTSRC shows that bit while it is masked is
	 * for the phone to say) */
	while (why == NULL && words < RX_WORDS && p1462_rx_pop(&word, words == 0 ? 1000 : 0)) {
		uint32_t size;

		t->word[words]=word;first = words++ == 0 ? word : first;
		switch (word & 0xff) {
		case RX_ACK_ERROR:
			if ((word >> 8) & RX_ERRORS) {
				reason=3;why = "the panel reported an error";
			}
			break;
		case RX_EOT:
			break;
		case RX_DCS_SHORT_1:
		case RX_GEN_SHORT_1:
		case RX_DCS_SHORT_2:
		case RX_GEN_SHORT_2:
			if(got){reason=8;why="duplicate response";break;}
			size = ((word & 0xff) == RX_DCS_SHORT_1 || (word & 0xff) == RX_GEN_SHORT_1) ? 1 : 2;
			for (uint32_t i = 0; i < size && i < len; i++) {
				buf[i] = (uint8_t)(word >> (8 + 8 * i));
			}
			got = size;
			break;
		case RX_DCS_LONG:
		case RX_GEN_LONG:
			if(got){reason=8;why="duplicate response";break;}
			size = (word >> 8) & 0xffff;
			for (uint32_t i = 0; i < size && why == NULL; i += 4) {
				uint32_t data;

				if (words >= RX_WORDS || !p1462_rx_pop(&data, 1000)) {
					reason=4;why = "a long answer cut short";
					break;
				}
				t->word[words++]=data;
				for (uint32_t j = 0; j < 4 && i + j < size && i + j < len; j++) {
					buf[i + j] = (uint8_t)(data >> (8 * j));
				}
			}
			got = size;
			break;
		default:
			reason=5;why = "a packet of unknown type";
			break;
		}
	}
	if (why == NULL && got != len) {
		reason=words==0?6:7;why = words == 0 ? "no answer" : "an answer of another length";
	}
    /* Rev14.6.6: the old compatibility parser used a zero-timeout outer
     * read after the payload and could return before a trailing EOT/clean
     * ACK arrived. Keep a bounded 3 ms tail window and record every tail
     * word. Unknown tails are retained as evidence; only a non-empty FIFO
     * after the window makes the transport unusable for future BTA. */
    if(why==NULL && got==len)p1466_collect_boot_tail(t);
out:
	intsrc = rd(DSIM_INTSRC);
	t->n=words;t->final_irq=intsrc;t->fifo=rd(DSIM_FIFOCTRL);t->reason=reason;t->got=got;
	/* Record residue without treating an incomplete transaction as calibration provenance. */
	if(why==NULL && (words>=RX_WORDS && !(t->fifo&EMPTY_RX))){t->reason=9;why="RX overflow";}
	wr(DSIM_INTSRC, RX_DATA_DONE | BTA_TIMEOUT | LPRX_TIMEOUT);
	if (why != NULL && read_failures++ < 8) {
		say("s6e3ha8: read %02X (%u bytes): %s (got %u in %u words, first %08x; INTSRC %x, FIFOCTRL %x%s)\n", reg,
		    len, why, got, words, first, intsrc, rd(DSIM_FIFOCTRL), stale ? ", stale words read out first" : "");
	}
	return why == NULL;
}
static bool p1462_boot_read_id(uint8_t out[3]){
    p1461_id_verified=false;p1461_id_attempts=0;p1461_id_reason=1;
    for(unsigned i=0;i<3;i++){
        uint8_t id[3]={0};
        struct p1462_id_trace *t=&p1462_id_trace[i];
        p1461_id_attempts=p1462_id_count=i+1;
        bool ok=p1462_legacy_id(id,t);
        uint32_t v=((uint32_t)id[0]<<16)|((uint32_t)id[1]<<8)|id[2];
        p1461_rx_pre=t->pre;p1461_rx_first=t->first_irq;p146_rx_irq=t->final_irq;
        if(ok && p1278_panel_id_ok(v)){
            for(unsigned j=0;j<3;j++)out[j]=id[j];
            p1462_id_source=1; /* actual known ID, single compatible transaction */
            p1461_id_reason=0;
            /* Calibration remains strict, but a fully drained late
             * EOT/clean ACK is a recorded boot tail, not a dirty future
             * transaction. A truly non-empty boundary still fences BTA. */
            if(!(t->fifo&EMPTY_RX) || !(t->tail_fifo&EMPTY_RX))p146_rx_fenced=true;
            p1466_boot_tail_armed=!p146_rx_fenced;
            say("p1271462-id: source=rev145 attempts=%u id=%06x reason=0 irq=%x fifo=%x tail=%u tail_bad=%u tail_irq=%x tail_fifo=%x\n",
                i+1,v,t->final_irq,t->fifo,t->tail_n,t->tail_bad,t->tail_irq,t->tail_fifo);
            return true;
        }
        if(ok)t->reason=10; /* unsupported ID */
        if(t->reason==1 || t->reason==2 || t->reason==9)break;
    }
    p146_rx_fenced=true;return false;
}
/* a read, tried three times (Samsung's mipi_read tries five, resetting the DSIM in between: not done here) */
static bool
panel_read(uint8_t reg, uint8_t *buf, uint32_t len)
{
	for (int attempt = 0; attempt < 3; attempt++) {
		if (dsim_read_bounded(reg, buf, len,100000)) {
			return true;
		}
	}
	return false;
}

/* the level-1, -2 and -3 keys opened (and closed again in the other order), as Samsung's resource-init sequence does */
static bool
panel_keys(bool open)
{
	static const uint8_t on[3][3] = { { 0x9F, 0xA5, 0xA5 }, { 0xF0, 0x5A, 0x5A }, { 0xFC, 0x5A, 0x5A } };
	static const uint8_t off[3][3] = { { 0xFC, 0xA5, 0xA5 }, { 0xF0, 0xA5, 0xA5 }, { 0x9F, 0x5A, 0x5A } };
	bool ok = true;

	for (int i = 0; i < 3; i++) {
		ok = dsim_send(open ? on[i] : off[i], 3) && ok;         /* (all three closed, whatever happened) */
		if (open && !ok) {
			break;
		}
	}
	return ok;
}

static void
say_bytes(const char *what, const uint8_t *bytes, uint32_t len)
{
	char line[3 * 40 + 1];
	uint32_t at = 0;

	for (uint32_t i = 0; i < len && i < 40; i++) {
		at += (uint32_t)snprintf(line + at, sizeof(line) - at, " %02X", bytes[i]);
	}
	line[at] = 0;
	say("s6e3ha8: %s:%s\n", what, line);
}

/* read the panel and work its gamma out (panel_gamma=1 or 2) */
static void
panel_gamma_init(uint32_t mode)
{
	uint8_t id[3] = { 0 }, mtp[2][HA8_CA], ca[HA8_CA], aor[2];
	bool have_id, keys, have_mtp = false, have_ca = false, have_aor = false, same = true, repeated = true;
	uint32_t clamped, show_all = 0;
	const char *refused = NULL;
	int match = -1;

	lck_mtx_lock(panel_lock);
    /* A failed boot identity or fenced RX does not justify opening
     * vendor keys for reads that cannot be used. */
    uint32_t r7=0,r8=0,r9=0,audit=0,fresh=0,legacy_sleep=0;
    (void)PE_parse_boot_argn("p1277",&r7,sizeof(r7));
    (void)PE_parse_boot_argn("p1278",&r8,sizeof(r8));
    (void)PE_parse_boot_argn("p1279",&r9,sizeof(r9));
    (void)PE_parse_boot_argn("p12753",&audit,sizeof(audit));
    (void)PE_parse_boot_argn("p12754",&fresh,sizeof(fresh));
    (void)PE_parse_boot_argn("panel_sleep",&legacy_sleep,sizeof(legacy_sleep));
    p1462_boot_calibration_skipped=r7==1 && (r8==1 || r8==2) && r9==1 && audit==1 && fresh==1 && !legacy_sleep && strcmp(HAKIOS_DEVICE,"starlte")==0;
    have_id=p1462_boot_calibration_skipped?p1462_boot_read_id(id):p1461_boot_read_id(id);
    keys = have_id && !p146_rx_fenced && !p1462_boot_calibration_skipped && panel_keys(true);
	if (keys) {
		have_mtp = panel_read(REG_MTP, mtp[0], HA8_CA) && panel_read(REG_MTP, mtp[1], HA8_CA);
		have_ca = panel_read(REG_GAMMA, ca, HA8_CA);
        /* A boot CA read is calibration provenance only if repeated,
         * structurally valid and from the identified panel. */
        uint8_t ca2[HA8_CA];
        have_ca=have_ca && panel_read(REG_GAMMA,ca2,HA8_CA) &&
            p146_ca_valid(ca) && p146_bytes_same(ca,ca2,HA8_CA);
		have_aor = panel_read(REG_AOR, aor, sizeof(aor));
	}
	if(have_id && !p1462_boot_calibration_skipped)keys = panel_keys(false) && keys;
	lck_mtx_unlock(panel_lock);

	panel_id = (uint32_t)id[0] << 16 | (uint32_t)id[1] << 8 | id[2];
	bool star2 = strcmp(HAKIOS_DEVICE, "star2lte") == 0;
	gamma_panel = ha8_panel_of_device(panel_id, star2);
	say("s6e3ha8: ID %06x%s: Samsung's tables for the %s panel; keys %s; DSIM CONFIG %x (per-frame read %s)\n",
	    panel_id, have_id ? "" : " (NOT READ)", gamma_panel->name, keys ? "opened and closed" : "NOT ALL SENT",
	    rd(DSIM_CONFIG), (rd(DSIM_CONFIG) & PER_FRAME_READ) ? "on" : "off");
	if (have_mtp) {
		say_bytes("MTP (C8)", mtp[0], HA8_CA);
		for (int i = 0; i < HA8_CA; i++) {
			same = same && mtp[0][i] == mtp[1][i];
			repeated = repeated && mtp[0][i] == mtp[0][0];
		}
		if (!same) {
			say_bytes("MTP read again", mtp[1], HA8_CA);
		}
		refused = !same ? "the two reads differ" : repeated ? "one byte 34 times" : NULL;
	} else {
		refused = keys ? "not read" : "not read (the keys were not sent)";
	}
	if (have_ca) {
		say_bytes("the boot loader's gamma (CA)", ca, HA8_CA);
	}
	if (have_aor) {
		say("s6e3ha8: the boot loader's AOR (B1): %02X %02X\n", aor[0], aor[1]);
	}
	if (refused != NULL) {
		say("s6e3ha8: no MTP (%s): brightness by the AOR alone\n", refused);
		return;
	}
	clamped = ha8_gamma(&gamma_work, gamma_panel, mtp[0], gamma_rows);
	for (int r = 0; r < HA8_ROWS && have_ca && match < 0; r++) {
		bool equal = true;

		for (int i = 0; i < HA8_CA; i++) {
			equal = equal && gamma_rows[r][i] == ca[i];
		}
		match = equal ? r : -1;
	}
	if (match >= 0) {
		say("s6e3ha8: gamma worked out for the 74 luminances (%u values kept within range); the boot loader's is "
		    "the row of %u nits: the calculation agrees with Samsung's\n", clamped,
		    (unsigned)gamma_panel->rows[match].nits);
	} else {
		say("s6e3ha8: gamma worked out for the 74 luminances (%u values kept within range); the boot loader's "
		    "is %s\n", clamped, have_ca ? "none of them" : "not known");
	}
	(void)PE_parse_boot_argn("panel_gamma_log", &show_all, sizeof(show_all));
	for (int r = 0; r < HA8_ROWS; r++) {
		unsigned nits = gamma_panel->rows[r].nits;
		char what[16];

		if (show_all || nits == 2 || nits == 100 || nits == 400) {
			snprintf(what, sizeof(what), "gamma[%3u] ", nits);      /* (Android's "gamma[%3d] : ") */
			say_bytes(what, gamma_rows[r], HA8_CA);
		}
	}
	/* Newly successful RX must not silently enable an unverified gamma
     * table. Require a known panel ID and the bootloader CA row match. */
    gamma_ready = mode >= 2 && have_id && p1278_panel_id_ok(panel_id) && match>=0;
	say("s6e3ha8: brightness by %s\n", gamma_ready ? "gamma and AOR (Samsung's tables)" :
	    "the AOR alone (read-only mode or unqualified boot gamma match)");
}

/* brightness 0-255: Samsung's gamma row and AOR for the level, or (the fallback) the AOR alone, the light made to
 * follow the level's square (a dim end that is usable) */
static int
panel_set_impl(int level,bool locked)
{
	P545_DISP_GUARD(true,EBUSY);
	static const uint8_t key_on[] = { 0xF0, 0x5A, 0x5A }, take[] = { 0xF7, 0x03 }, key_off[] = { 0xF0, 0xA5, 0xA5 };
	uint8_t gamma[1 + HA8_CA] = { REG_GAMMA };
	uint32_t aor;
	bool ok;

	if (dsim == 0 || level < 0 || level > 255) {
		return EINVAL;
	}
	if (!panel_write) {
		static uint64_t said_at;
		uint64_t now = mach_absolute_time(), second;

		panel_level = level;
		nanoseconds_to_absolutetime(NSEC_PER_SEC, &second);
		if (said_at == 0 || now - said_at >= second) {
			say("s6e3ha8: brightness %d requested; panel_write=0, no panel packet sent\n", level);
			said_at = now;
		}
		return 0;
	}
	bool restore_ca=locked && p146_restore_ca && !gamma_ready;
    if (gamma_ready) {
		int row = ha8_row_of_level(level);

		aor = gamma_panel->aor[level];
		for (int i = 0; i < HA8_CA; i++) {
			gamma[1 + i] = gamma_rows[row][i];
		}
	} else {
		uint32_t lit = (uint32_t)(level * level);

		/* (the dimmest is Samsung's level 0 of this panel's table once its ID is known: 0x0B72 on S1) */
		uint32_t dimmest = gamma_panel != NULL ? gamma_panel->aor[0] : AOR_DIMMEST;

		aor = dimmest - (dimmest - AOR_BRIGHTEST) * lit / (255 * 255);
	}
	if(restore_ca)for(unsigned i=0;i<HA8_CA;i++)gamma[1+i]=p146_restore_gamma[i];
    uint8_t aor_packet[] = { REG_AOR, (uint8_t)(aor >> 8), (uint8_t)aor };

	if(!locked)lck_mtx_lock(panel_lock);
    if(p144_ddic_fenced){if(!locked)lck_mtx_unlock(panel_lock);return EIO;}
    if(!locked && (p1463_brightness_blocked || p147_shallow_blocked)){
        /* This is the latest requested level, not a hardware readback.
         * The serialized wake path sends it only after Sleep-Out/replay. */
        panel_level=level;p1463_deferred_brightness++;
        lck_mtx_unlock(panel_lock);return 0;
    }
	ok = dsim_send(key_on, sizeof(key_on));
	ok = ok && (!(gamma_ready || restore_ca) || dsim_send(gamma, sizeof(gamma)));
	ok = ok && dsim_send(aor_packet, sizeof(aor_packet)) &&
        ((locked && p1463_direct && p1463_brightness_blocked) ?
          dsim_packet(0x15u|(0xf7u<<8)|(3u<<16),NULL,0):dsim_send(take,sizeof(take)));
	ok = dsim_send(key_off, sizeof(key_off)) && ok;         /* (the key off whatever happened) */
	if (ok) {
		panel_level = level;
	} else {
		panel_failures++;
	}
	if(!locked)lck_mtx_unlock(panel_lock);
	if (!ok && panel_failures <= 3) {
		say("s6e3ha8: brightness %d (%s, AOR 0x%x) not sent: the DSIM's FIFO did not take it "
		    "(FIFOCTRL %x, INTSRC %x)\n", level, gamma_ready ? "gamma row and AOR" : restore_ca ? "captured CA and AOR" : "AOR alone", aor,
		    rd(DSIM_FIFOCTRL), rd(DSIM_INTSRC));
	} else if (ok) {
		/* each set that was sent, at most a line a second (a slider dragged sends many): what went out */
		static uint64_t said_at;
		static uint32_t unsaid;
		uint64_t now = mach_absolute_time(), second;

		nanoseconds_to_absolutetime(NSEC_PER_SEC, &second);
		if (said_at == 0 || now - said_at >= second) {
			say("s6e3ha8: brightness %d sent (%s, AOR 0x%04x; the DSIM took every packet; %u sets not logged "
			    "since the last line)\n", level, gamma_ready ? "gamma row and AOR" : restore_ca ? "captured CA and AOR" : "AOR alone", aor, unsaid);
			said_at = now;
			unsaid = 0;
		} else {
			unsaid++;
		}
	}
	return ok ? 0 : EIO;
}

static int panel_set(int level){return panel_set_impl(level,false);}

static int
panel_sysctl_brightness(__unused struct sysctl_oid *oidp, __unused void *arg1, __unused int arg2, struct sysctl_req *req)
{
	int value = panel_level, error;

	error = sysctl_io_number(req, value, sizeof(value), &value, NULL);
	if (error != 0 || req->newptr == 0) {
		return error;
	}
	return panel_set(value);
}

SYSCTL_PROC(_kern_hakios, OID_AUTO, brightness, CTLTYPE_INT | CTLFLAG_RW | CTLFLAG_LOCKED | CTLFLAG_ANYBODY | CTLFLAG_KERN,
    NULL, 0,
    panel_sysctl_brightness, "I", "the panel's brightness, 0-255 (-1: never set); writing sets it (Galaxy S9, panel=1)");
SYSCTL_INT(_kern_hakios, OID_AUTO, panel_write, CTLFLAG_RW | CTLFLAG_LOCKED | CTLFLAG_ANYBODY | CTLFLAG_KERN,
    &panel_write, 0, "allow S6E3HA8 brightness packets (defaults on; set 0 for read-only diagnostics)");
SYSCTL_UINT(_kern_hakios, OID_AUTO, panel_id, CTLFLAG_RD | CTLFLAG_LOCKED | CTLFLAG_KERN, &panel_id, 0,
    "S6E3HA8 panel ID read at startup");
SYSCTL_UINT(_kern_hakios, OID_AUTO, panel_failures, CTLFLAG_RD | CTLFLAG_LOCKED | CTLFLAG_KERN, &panel_failures, 0,
    "S6E3HA8 brightness packet failures");
SYSCTL_UINT(_kern_hakios, OID_AUTO, panel_read_failures, CTLFLAG_RD | CTLFLAG_LOCKED | CTLFLAG_KERN, &read_failures, 0,
    "S6E3HA8 read failures");


/*
 * The panel dark, for a halt that powers the phone off (drivers/power/exynos/hakios.exynos_poweroff.c, halt_off=N): Samsung's
 * display-off sequence (9F A5 A5, 28, 9F 5A 5A: star_a3_s0_display_off_cmdtbl) and then its exit sequence's sleep-in
 * (9F A5 A5, 10, 9F 5A 5A, and its 100 ms: star_a3_s0_exit_cmdtbl, star_a3_s0_wait_sleep_in), with a frame's time between
 * the two, as when Android turns the screen off. Without panel=1 too: the DSIM is mapped here if the driver never started.
 * The lock is only tried (a halt does not wait on a brightness change that never ends); taken or not, the packets go.
 * True when the DSIM took all of them. After it the panel shows nothing and keeps nothing to show: nothing turns it on
 * again but its own power-on sequence, which only a restart (S-Boot) sends.
 */
bool hakios_s6e3ha8_blank(int (*say_as)(const char *, ...));

bool
hakios_s6e3ha8_blank(int (*say_as)(const char *, ...))
{
	P545_DISP_GUARD(true,false);
	static const uint8_t key1_on[] = { 0x9F, 0xA5, 0xA5 }, key1_off[] = { 0x9F, 0x5A, 0x5A };
	static const uint8_t display_off[] = { 0x28 }, sleep_in[] = { 0x10 };
	bool locked = panel_lock != NULL && lck_mtx_try_lock(panel_lock), off, asleep;

	if (dsim == 0) {
		dsim = ml_io_map(DSIM_PA, 0x1000);
	}
	if (dsim == 0) {
		say_as("s6e3ha8: blank: cannot map the DSIM at 0x%lx\n", DSIM_PA);
		if (locked) {
			lck_mtx_unlock(panel_lock);
		}
		return false;
	}
	off = dsim_send(key1_on, sizeof(key1_on)) && dsim_send(display_off, sizeof(display_off));
	off = dsim_send(key1_off, sizeof(key1_off)) && off;
	say_as("s6e3ha8: blank: display off (28) %s (FIFOCTRL %x, INTSRC %x)%s\n", off ? "sent" : "NOT SENT", rd(DSIM_FIFOCTRL),
	    rd(DSIM_INTSRC), panel_lock == NULL ? "" : locked ? "" : "; the panel's lock was held: sent without it");
	delay(20 * 1000);                       /* a frame and more at 60 Hz */
	asleep = dsim_send(key1_on, sizeof(key1_on)) && dsim_send(sleep_in, sizeof(sleep_in));
	asleep = dsim_send(key1_off, sizeof(key1_off)) && asleep;
	delay(100 * 1000);                      /* Samsung's wait after sleep-in, before the supplies go */
	say_as("s6e3ha8: blank: sleep-in (10) %s (FIFOCTRL %x, INTSRC %x)\n", asleep ? "sent" : "NOT SENT", rd(DSIM_FIFOCTRL),
	    rd(DSIM_INTSRC));
	if (locked) {
		lck_mtx_unlock(panel_lock);
	}
	return off && asleep;
}


/*
 * p1278=1          Permission for the guarded WQHD panel recovery pilots, disabled until runtime.
 * panel_sleep=1 (off by default; with panel=1): the screen's off and on from iOS (backboardd's power request to the
 * display service, MiniIOMobileFramebuffer.cpp, through hakios_display_power() in GenericARMPE.cpp) reach the panel:
 *   off  9F A5 A5, 28 (display off), 9F 5A 5A; a frame; 9F A5 A5, 10 (sleep-in), 9F 5A 5A; Samsung's wait after sleep-in
 *        (star_a3_s0_display_off_cmdtbl, then the sleep-in of star_a3_s0_exit_cmdtbl). The supplies stay on, and with
 *        them what the panel was set to: its DSC and PPS, TE, the gamma.
 *   on   9F A5 A5, 11 (sleep-out), 9F 5A 5A; Samsung's 10 ms after sleep-out (star_a3_s0_wait_sleep_out) and a frame more;
 *        the brightness last set, again; then 9F A5 A5, 29 (display on), 9F 5A 5A (star_a3_s0_display_on_cmdtbl).
 * Android goes further on its screen-off (the supplies off, the panel reset, and its whole init sequence at the next
 * screen-on: DSC, PPS, sleep-out, TE on, ...). Here nothing of that init is sent again; whether the S6E3HA8 keeps all of
 * it through a sleep-in is for the phone to show (if the picture comes back wrong or not at all: panel_sleep=0, and the
 * screen as before -- dark only by its brightness). 0 sent, ENODEV without panel_sleep=1 (or panel=1), EIO if the DSIM
 * did not take a packet.
 */
static uint32_t panel_sleep;
static bool panel_asleep;
/* P9 runtime selection. Boot-arg panel_sleep=1 remains supported as before;
 * P9 is intentionally OFF by default and NEVER changes panel supplies. */
static uint32_t p9_panel_auto, panel_sleep_boot;
extern int hakios_display_requested_on(void);
extern bool hakios_p127545_frame_latched(uint32_t gen);
static uint32_t fresh_mode,fresh_boot,fresh_gen,fresh_ready,fresh_dsim;
/* Rev7 persistent DCS policy, independent from the Rev6 one-shot pilot. */
static uint32_t p1277_panel_permission,p1277_panel_request,p1277_panel_persistent,p1277_panel_failed;
/* Published only after successful DCS sleep. Wake uncertainty survives
 * the early panel_asleep=false transition until 11 + 29 are verified. */
static uint32_t p1277_panel_sleep_verified,p1277_panel_wake_uncertain;
static uint32_t p1278_permission,p1278_mode=1,p1278_off_mode,p1278_off_verified,p1278_off_count,p1278_replays,p1278_reviewed,p1278_review_cycle,p1278_clean_cycles,p1278_reason;
static uint32_t p1278_first_frame,p1278_done_frame,p1278_diag_valid,p1278_diag_raw[4];
static bool p1278_pre_valid,p1278_replay_ok,p1278_wake_cmd_ok;
static uint32_t p1278_refusal,p1278_drain_samples,p1278_frame_irq_raw;
static bool p1279_panel;
static bool p143_review_pending;
static uint32_t p143_wake_blocked,p143_wake_timeout;
static uint64_t p143_sleepout_at,p143_release_at;
static uint32_t p144_sync_mask,p144_sync_failed,p144_ffc_blocked,p144_pll[5],p144_shadow_refused;
static vm_offset_t p144_dphy;
static uint32_t p144_pll_stable,p144_pll_enable,p144_ffc_pre;
static uint32_t p144_post_gen,p145_post_last_gen,p144_post_submit,p144_post_done,p144_post_result,p144_visual_pass,p144_visual_fail;
static uint64_t p144_post_until,p144_display29_at,p144_post_release_at;
/* Runtime-only variants. Known-good readback is required for FFC/CA. */
enum { P146_FFC=1,P146_CA=2,P146_SHORT=4,P146_DSU=8,P146_BL=16 };
enum { P1469_BL_B5=1u<<0,P1469_BL_ELVSS_T=1u<<1,P1469_BL_F4=1u<<2,P1469_BL_B4=1u<<3,
       P1469_BL_ACL_DIM=1u<<4,P1469_BL_ACL_ON=1u<<5,P1469_BL_IRC=1u<<6,P1469_BL_IRC_ON=1u<<7,
       P1469_BL_POC1=1u<<8,P1469_BL_POC2=1u<<9,P1469_BL_ALL=(1u<<10)-1 };
static uint32_t p146_profile,p146_applied,p146_ready,p146_probe_seq,p146_probe_reason;
static uint32_t p146_pre_pll[5],p146_boot_pll[5],p146_boot_stable,p146_boot_enable;
static int p146_base_level=-1;
struct p146_ddic {
    uint32_t valid,bl_valid;
    uint8_t status[5],ca[HA8_CA],aor[2],ffc[5];
    uint8_t b5[3],elvss_t,f4[2],b4[6],acl_dim,acl_on,irc[17],irc_on,poc1[10],poc2[2];
};
static struct p146_ddic p146_base,p146_after;
static uint32_t p146_probe_cmd,p146_probe_scope,p146_refusal_or,p146_refusal_first,p146_refusal_last,p146_refusal_count;
static bool p146_baseline_attempt,p146_after_attempt;
static uint64_t p146_probe_until;
static bool p146_probe_continue(void){return hakios_display_requested_on()==1 && !p146_rx_fenced && mach_absolute_time()<p146_probe_until;}
static uint32_t p146_host_seq,p146_host_changed,p146_host_base[7];
static void p146_note_refusal(uint32_t why){
    if(!why)return;
    if(!p146_refusal_count)p146_refusal_first=why;
    p146_refusal_count++;p146_refusal_last=why;p146_refusal_or|=why;
}
static void p146_host_snapshot(unsigned phase){
    /* Exact retained DSIM controls per regs-dsim.h, no MMIO writes.
     * Exclude volatile packet-go ready bit from config comparison. */
    static const unsigned offsets[]={0x28,0x2c,0x80,0x84,0x88,0x90,0xa0};
    uint32_t v[7],changed=0;
    for(unsigned i=0;i<7;i++){v[i]=rd(offsets[i]);if(i==2)v[i]&=~(1u<<17);
        if(phase==1)p146_host_base[i]=v[i];
        else if(v[i]!=p146_host_base[i])changed|=1u<<i;}
    p146_host_seq++;p146_host_changed|=changed;
    say("p127146-link: phase=%u seq=%u changed=%x regs=%x/%x/%x/%x/%x/%x/%x fifo=%x phy=%x irq=%x\n",
        phase,p146_host_seq,changed,v[0],v[1],v[2],v[3],v[4],v[5],v[6],rd(DSIM_FIFOCTRL),rd(0x1c),rd(DSIM_INTSRC));
}
static uint64_t p1278_not_before;
static struct p1278_link_state p1278_pre_link;
static struct p1278_dpu_state p1278_pre_dpu;
/* DSIM FRAME_DONE belongs to the link's existing IRQ state. Read only. */
static uint32_t fresh_ok,fresh_fallback,fresh_fault,fresh_sleep;
static bool fresh_off_ok;
static uint64_t fresh_deadline,fresh_arm_until;
/* Called with panel_lock held. Never disarm an asleep panel. */
static void fresh_disarm(void){panel_sleep=panel_sleep_boot;__atomic_store_n(&p1278_off_verified,0,__ATOMIC_RELEASE);__atomic_store_n(&p1277_panel_sleep_verified,0,__ATOMIC_RELEASE);__atomic_store_n(&p1277_panel_persistent,0,__ATOMIC_RELEASE);__atomic_store_n(&fresh_mode,0,__ATOMIC_RELEASE);}
static void p1277_panel_retire(void){
    __atomic_store_n(&p1277_panel_failed,1,__ATOMIC_RELEASE);
    __atomic_store_n(&p1277_panel_request,0,__ATOMIC_RELEASE);
}
/* Only a verified Rev7 persistent owner can coexist with Auto Idle.
 * Legacy panel pilots and pending fresh-frame wake stay exclusive. */
/* Lock-free OFF witness for the governor; published only after DCS28
 * and persistent park succeed. Display request itself revokes it before
 * any resource restore. No DCS10/sleep_verified fabrication. */
bool hakios_p148_guarded_off(void);
bool hakios_p148_guarded_off(void){
    return hakios_display_requested_on()==0 &&
        __atomic_load_n(&p148_off_live,__ATOMIC_ACQUIRE)!=0 && hakios_p148_dpu_parked();
}
bool hakios_p1277_panel_auto_compatible(void);
bool hakios_p1277_panel_auto_compatible(void){
    /* Rev14.7 comparison is panel-only: do not stack automatic power
     * policy onto either direct shallow trial. Legacy and Deep unchanged. */
    if(p1463_direct && __atomic_load_n(&p1463_attempted,__ATOMIC_ACQUIRE) &&
       p147_selector!=P147_DEEP)return hakios_p148_guarded_off();
    return __atomic_load_n(&p1277_panel_persistent,__ATOMIC_ACQUIRE) &&
           __atomic_load_n(&p1277_panel_request,__ATOMIC_ACQUIRE) &&
           (__atomic_load_n(&p1277_panel_sleep_verified,__ATOMIC_ACQUIRE) ||
            (p1278_permission && __atomic_load_n(&p1278_off_verified,__ATOMIC_ACQUIRE))) &&
           !__atomic_load_n(&p1277_panel_wake_uncertain,__ATOMIC_ACQUIRE) &&
           !__atomic_load_n(&fresh_ready,__ATOMIC_ACQUIRE);
}
static thread_call_t fresh_call;
uint32_t hakios_p127545_panel_generation(void);
uint32_t hakios_p127545_panel_generation(void){return __atomic_load_n(&fresh_ready,__ATOMIC_ACQUIRE);}
static void fresh_schedule(void){uint64_t t;clock_interval_to_deadline(10,NSEC_PER_MSEC,&t);thread_call_enter_delayed(fresh_call,t);}
/* DSIM offsets/packet types from pinned Samsung dpu_9810 regs and
 * mipi_display.h. Rev8.1 does not claim or clear DSIM interrupts; use
 * read-only PHY stop-state plus a fresh full-window DPU latch under TE hold. */
static void p1278_link_capture(struct p1278_link_state *s){
    s->config=rd(DSIM_CONFIG);s->resol=rd(0x3c);s->cprs=rd(0x74);
    s->slice01=rd(0x78);s->slice23=rd(0x7c);s->mask=rd(0x54);
    s->irq=rd(DSIM_INTSRC);s->fifo=rd(DSIM_FIFOCTRL);s->phy=rd(0x1c);
}
static void p1278_snapshot(const char *where,const struct p1278_link_state *l,const struct p1278_dpu_state *d){
    say("p1278-panel: %s id=%06x cfg=%x resol=%x cprs=%x slices=%x/%x mask=%x irq=%x fifo=%x phy=%x frame=%u trig=%x shadow=%x path=%x conn=%x windows=%x/%x win=%x..%x src=%x offset=%x img=%x scaled=%x format=%x/%x base=%x bg=%x/%x err=%x/%x\n",
        where,panel_id,l->config,l->resol,l->cprs,l->slice01,l->slice23,l->mask,l->irq,l->fifo,l->phy,d->frame,d->trigger,d->shadow,d->path,d->connection,d->path0,d->path1,d->start,d->end,d->src_size,d->src_offset,d->img_size,d->scaled_size,d->in_con,d->dpp_in,d->base,d->bg0,d->bg1,d->err_i,d->err_d);
    for(unsigned i=0;i<2;i++)if(d->path&(1u<<(4+i))){
        const uint32_t *v=d->enc[i];
        say("p1278-panel: %s enc%u ctrl=%x/%x pps=%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x\n",where,i,v[0],v[1],v[16],v[2],v[3],v[4],v[5],v[6],v[7],v[8],v[9],v[10],v[11],v[12],v[13],v[14],v[15]);
    }
}
static bool p1278_fifo_idle(void){return p1278_fifo_drained(rd(DSIM_FIFOCTRL));}
/* Called only with the exclusive DISP MMIO gate closed, at stock
 * clocks. Do not acquire panel_lock beneath the ACPM owner. */
bool hakios_p152_park_link(void);
bool hakios_p152_park_link(void){
    return dsim && panel_lock && panel_asleep && p1278_fifo_idle() &&
        (rd(DSIM_FIFOCTRL)&EMPTY_RX) && p1278_phy_drained(rd(0x1c));
}
extern bool hakios_p152_disp_wake(void);
extern void hakios_p152_disp_review(void);
/* Require three consecutive observations of the same frame, drained active
 * DPU channels and stopped data lanes while our TE mask prevents transfers.
 * A queued shadow update cannot start another transfer while held. This
 * is transport-drain evidence, not a panel GRAM CRC or fresh IRQ proof. */
static bool p1278_drain_held(uint32_t frame){
    p1278_drain_samples=0;
    for(unsigned i=0;i<3;i++){
        unsigned fail=0;
        if(!hakios_p1278_dpu_held_idle(frame))fail|=1;
        if(!p1278_fifo_idle())fail|=2;
        if(!p1278_phy_drained(rd(0x1c)))fail|=4;
        if(fail){if(p1279_panel){say("p1279-panel: drain refused submask=%u frame=%u fifo=%x phy=%x\n",fail,frame,rd(DSIM_FIFOCTRL),rd(0x1c));}return false;}
        p1278_drain_samples++;
        if(i!=2)IOSleep(1);
    }
    p1278_frame_irq_raw=rd(DSIM_INTSRC);
    return true;
}
/* One short read each, once per first cycle/mode, on a drained masked
 * link. Raw readback is diagnostic only, not TE pulse/DSC retention proof. */
static void p1278_read_diag(unsigned base){
    if(!p1278_fifo_idle())return;
    for(unsigned i=0;i<2;i++){
        uint8_t v=0;
        if(dsim_read_bounded(i?0x0e:0x0a,&v,1,20000)){
            p1278_diag_raw[base+i]=v;p1278_diag_valid|=1u<<(base+i);
        }
    }
}
static bool p1278_dsc_decoder(void){
    static const uint8_t key[]={0x9f,0xa5,0xa5},close[]={0x9f,0x5a,0x5a};
    /* Samsung init sends DSI packet types COMP=07, PPS=0a, not DCS 9e. */
    bool ok=dsim_send(key,sizeof(key)) && dsim_packet(0x07u|(1u<<8),NULL,0) &&
        dsim_packet(0x0au|(128u<<8),p1278_wqhd_pps,sizeof(p1278_wqhd_pps));
    return dsim_send(close,sizeof(close)) && ok;
}
/* Direct repair only, after Sleep-Out with presenter closed and TE
 * masked. Samsung DSC map contains COMP=0 and COMP=1; explicitly
 * disable/re-enable the decoder before the complete WQHD PPS instead
 * of assuming another COMP=1 invalidates retained decoder state.
 * This is a repair hypothesis, not a stock full electrical reset. */
static bool p1463_dsc_reprime(void){
    static const uint8_t key[]={0x9f,0xa5,0xa5},close[]={0x9f,0x5a,0x5a};
    bool ok=dsim_send(key,sizeof(key)) &&
        dsim_packet(0x07u,NULL,0) &&
        dsim_packet(0x07u|(1u<<8),NULL,0) &&
        dsim_packet(0x0au|(128u<<8),p1278_wqhd_pps,sizeof(p1278_wqhd_pps));
    bool closed=p1278_fifo_idle() && dsim_send(close,sizeof(close));
    p1463_reprime=ok&&closed?1u:2u;
    return ok&&closed;
}
/* Exact S0/S1 init table. Read the separate DPHY master PLL, never
 * the same offsets in DSIM MMIO. Only starlte with verified tuple. */
static bool p144_clock_witness(void){
    p144_pll_stable=rd(0x14);p144_pll_enable=rd(0xa0);
    if(!p144_dphy)return false;
    for(unsigned i=0;i<5;i++)p144_pll[i]=*(volatile uint32_t *)(p144_dphy+0xc10+4*i);
    if(p146_profile&P146_FFC)return p146_live_ffc_ok(p144_pll_stable,p144_pll_enable,p144_pll,p146_pre_pll,
        (p146_ready&P146_FFC)!=0);
    return p144_ffc_clock_ok(p144_pll_stable,p144_pll_enable,p144_pll);
}
/* Explicit DCS short-parameter experiment for known two-byte init
 * commands only. No change to normal brightness/DSC/read packets. */
static bool p146_init_send(const uint8_t *p,unsigned n){
    if((p146_profile&P146_SHORT) && n==2)
        return dsim_packet(0x15u|((uint32_t)p[0]<<8)|((uint32_t)p[1]<<16),NULL,0);
    return dsim_send(p,n);
}
static bool p144_sync_step(unsigned bit,const uint8_t *p,unsigned n){
    bool ok=p146_init_send(p,n);
    if(ok)p144_sync_mask|=bit;else p144_sync_failed|=bit;
    say("p127144-sync: step=%x cmd=%02x ok=%u fifo=%x\n",bit,p[0],ok,rd(DSIM_FIFOCTRL));
    return ok;
}
static bool p144_sync_replay(void){
    static const uint8_t l2[]={0xf0,0x5a,0x5a},close2[]={0xf0,0xa5,0xa5};
    static const uint8_t err[]={0xed,0x4c},hsync[]={0xb9,0x01,0xb0,0x81,0x09,0,0,0,0x11,0x03},isc[]={0xf6,0x43};
    static const uint8_t l3[]={0xfc,0x5a,0x5a},close3[]={0xfc,0xa5,0xa5},ffc[]={0xc5,0x0d,0x10,0xb4,0x3e,0x01};
    bool clock=(!p1463_direct || (p146_profile&P146_FFC)) && p144_clock_witness() && p144_ffc_pre;
    p144_ffc_blocked=!clock;
    if(p1463_direct && !clock && (p146_profile&P146_FFC)){
        p1464_dropped|=P146_FFC;p146_profile&=~P146_FFC;
    }
    say("p127144-sync: ffc_clock=%u pre=%u stable=%x enable=%x pmsk_raw=%x/%x/%x/%x/%x\n",
        clock,p144_ffc_pre,p144_pll_stable,p144_pll_enable,p144_pll[0],p144_pll[1],p144_pll[2],p144_pll[3],p144_pll[4]);
    bool ok=p144_sync_step(1,l2,sizeof(l2));
    if(ok)ok=p144_sync_step(2,err,sizeof(err));
    if(ok && clock){
        /* Recheck live tuple immediately before L3 transaction. */
        if(!p144_clock_witness()){
            p144_ffc_blocked=1;clock=false;
            if(p1463_direct && (p146_profile&P146_FFC)){
                p1464_dropped|=P146_FFC;p146_profile&=~P146_FFC;
            }
        }
        else{
            bool sent=p144_sync_step(64,l3,sizeof(l3));
            if(sent)sent=p144_sync_step(128,ffc,sizeof(ffc));
            bool closed=p144_sync_step(256,close3,sizeof(close3));
            ok=sent && closed;
            if(ok && (p146_profile&P146_FFC))p146_applied|=P146_FFC;
        }
    }
    if(ok)ok=p144_sync_step(4,hsync,sizeof(hsync));
    if(ok){
        ok=dsim_packet(0x15u|(0xb0u<<8)|(3u<<16),NULL,0);
        if(ok)p144_sync_mask|=8;else p144_sync_failed|=8;
        say("p127144-sync: step=8 cmd=b0 offset=3 ok=%u\n",ok);
        if(ok)ok=p144_sync_step(16,isc,sizeof(isc));
    }
    /* ISC used GPARA=3. Restore origin explicitly before the next
     * brightness command; never leave an ambiguous vendor offset. */
    if(ok && p1463_direct){
        ok=dsim_packet(0x15u|(0xb0u<<8),NULL,0);
        p1463_origin=ok?1u:2u;
    }
    bool closed=p144_sync_step(32,close2,sizeof(close2));
    return ok && closed;
}
static bool p1278_full_area(void){
    static const uint8_t key2[]={0xf0,0x5a,0x5a},close2[]={0xf0,0xa5,0xa5};
    static const uint8_t key1[]={0x9f,0xa5,0xa5},close1[]={0x9f,0x5a,0x5a};
    static const uint8_t scaler[]={0xba,0x01,0x26,0x08,0x08,0xf3};
    static const uint8_t caset[]={0x2a,0,0,0x05,0x9f},paset[]={0x2b,0,0,0x0b,0x8f};
    static const uint8_t area[]={0x1a,0x1f,0,0,0,0},te[]={0x35,0};
    bool dsu=(p146_profile&P146_DSU)!=0;
    bool direct_stock=p1463_direct && p1468_selected!=P1468_LEGACY_REPRIME;
    bool ok=true;
    /* Samsung init sends the one COMP=1/PPS before DCS11, then after the
     * sleep-out wait programs scaler -> CASET -> PASET. Rev14.6.8
     * variants0/2 reproduce that post-11 half exactly: no second PPS and
     * no explicit COMP0->COMP1 toggle. Variant1 retains Rev14.6.7 as an
     * in-build comparison. Non-direct legacy behavior is unchanged. */
    if(dsu && !direct_stock){
        ok=(p1463_direct?p1463_dsc_reprime():p1278_dsc_decoder()) &&
            dsim_send(caset,sizeof(caset)) && dsim_send(paset,sizeof(paset));
    }else if(direct_stock){
        p1463_reprime=0;
    }
    if(!ok)return false;
    ok=dsim_send(key2,sizeof(key2)) && dsim_send(scaler,sizeof(scaler));
    ok=dsim_send(close2,sizeof(close2)) && ok;
    if(direct_stock && dsu){
        ok=ok && dsim_send(caset,sizeof(caset)) && dsim_send(paset,sizeof(paset));
    }else if(!dsu)ok=ok && dsim_send(caset,sizeof(caset)) && dsim_send(paset,sizeof(paset));
    bool k=dsim_send(key1,sizeof(key1));
    bool set=k && ok && dsim_send(area,sizeof(area)) && p146_init_send(te,sizeof(te));
    bool done=dsim_send(close1,sizeof(close1)) && set && p144_sync_replay();
    if(done && (p146_profile&P146_SHORT))p146_applied|=P146_SHORT;
    if(done && dsu)p146_applied|=P146_DSU;
    if(done && p1463_direct && dsu){
        if(p1468_selected==P1468_LEGACY_REPRIME)p1468_legacy_replays++;
        else p1468_stock_replays++;
    }
    return done;
}
/* Rev14.6.9: replay the exact live PANEL_SET_BL state captured before
 * Sleep-In. Every packet is preceded by an explicit B0 GPARA selection,
 * including offset zero, so a failed/previous offset cannot redirect the
 * next write. The sequence is Samsung S0's set_bl_cmdtbl order. */
static bool p1469_setbl_step(unsigned step,uint8_t offset,const uint8_t *data,unsigned len){
    bool ok=dsim_packet(0x15u|(0xb0u<<8)|((uint32_t)offset<<16),NULL,0);
    /* Keep SET_BL on the already-proven long-write path used by ordinary
     * brightness. Rev14.6.8 variant2 already showed SHORT is not the
     * optical discriminator, so do not couple this new state experiment
     * to that packet-type variable. */
    if(ok)ok=dsim_send(data,len);
    if(ok)p1469_setbl_steps|=1u<<step;
    else if(!p1469_setbl_failed)p1469_setbl_failed=step+1;
    return ok;
}
static bool p1469_set_bl_replay(void){
    static const uint8_t key2[]={0xf0,0x5a,0x5a},close2[]={0xf0,0xa5,0xa5};
    static const uint8_t take[]={0xf7,0x03};
    if(p1469_selected!=P1469_CAPTURED_SETBL || !(p146_profile&P146_BL) ||
       (p146_ready&(P146_FFC|P146_CA|P146_BL))!=(P146_FFC|P146_CA|P146_BL) ||
       p146_base.bl_valid!=P1469_BL_ALL || p146_base_level<0)return false;
    uint8_t gamma[1+HA8_CA]={REG_GAMMA},aor[3]={REG_AOR,p146_base.aor[0],p146_base.aor[1]};
    uint8_t b5[4]={0xb5,p146_base.b5[0],p146_base.b5[1],p146_base.b5[2]};
    uint8_t elvss_t[2]={0xb5,p146_base.elvss_t};
    uint8_t f4[3]={0xf4,p146_base.f4[0],p146_base.f4[1]};
    uint8_t b4[7]={0xb4,p146_base.b4[0],p146_base.b4[1],p146_base.b4[2],
        p146_base.b4[3],p146_base.b4[4],p146_base.b4[5]};
    uint8_t acl_dim[2]={0xb4,p146_base.acl_dim},acl_on[2]={0x55,p146_base.acl_on};
    uint8_t irc[18]={0xb8},irc_on[2]={0xb8,p146_base.irc_on};
    uint8_t poc1[11]={0xb1},poc2[3]={0xb8,p146_base.poc2[0],p146_base.poc2[1]};
    for(unsigned i=0;i<HA8_CA;i++)gamma[1+i]=p146_base.ca[i];
    for(unsigned i=0;i<17;i++)irc[1+i]=p146_base.irc[i];
    for(unsigned i=0;i<10;i++)poc1[1+i]=p146_base.poc1[i];
    p1469_setbl_runs++;p1469_setbl_steps=0;p1469_setbl_failed=0;
    bool ok=dsim_send(key2,sizeof(key2));
    if(ok)ok=p1469_setbl_step(0,0,gamma,sizeof(gamma));
    if(ok)ok=p1469_setbl_step(1,0,aor,sizeof(aor));
    if(ok)ok=p1469_setbl_step(2,0,b5,sizeof(b5));
    if(ok)ok=p1469_setbl_step(3,22,elvss_t,sizeof(elvss_t));
    if(ok)ok=p1469_setbl_step(4,0,f4,sizeof(f4));
    if(ok)ok=p1469_setbl_step(5,0,b4,sizeof(b4));
    if(ok)ok=p1469_setbl_step(6,0x0f,acl_dim,sizeof(acl_dim));
    if(ok)ok=p1469_setbl_step(7,0,acl_on,sizeof(acl_on));
    if(ok)ok=p1469_setbl_step(8,18,irc,sizeof(irc));
    if(ok)ok=p1469_setbl_step(9,0,irc_on,sizeof(irc_on));
    if(ok)ok=p1469_setbl_step(10,0x06,poc1,sizeof(poc1));
    if(ok)ok=p1469_setbl_step(11,0x53,poc2,sizeof(poc2));
    if(ok)ok=p1469_setbl_step(12,0,take,sizeof(take));
    bool origin=dsim_packet(0x15u|(0xb0u<<8),NULL,0);
    bool closed=dsim_send(close2,sizeof(close2));
    ok=ok && origin && closed;
    if(ok)p146_applied|=P146_CA|P146_BL;
    else p144_ddic_fenced=true;
    say("p1271469-setbl: run=%u ok=%u captured=%x steps=%x failed=%u level=%d origin=%u close=%u\n",
        p1469_setbl_runs,ok,p146_base.bl_valid,p1469_setbl_steps,p1469_setbl_failed,p146_base_level,origin,closed);
    return ok;
}
/* Direct awake capture: a fresh terminal IRQ and the full response
 * window, followed by an empty RX/TX FIFO, stopped data lanes and the
 * same held DPU frame. BTA_TOUT alone is not data provenance. The real
 * Rev1462 ID reply had BTA_TOUT without DONE or BUS_TURN. Do not require
 * these latter flags for a complete candidate in this narrow window.
 * No BTA at all during Deep OFF/ON; no PHY/FIFO reset or global bypass. */
#define P1464_RX_FATAL (LPRX_TIMEOUT|RX_ECC_ERROR|(1u<<27)|(1u<<23)|(1u<<22)|(1u<<19))
static bool p1464_continue(void){
    return p1464_window && !p1464_transport_bad &&
        p146_probe_continue() && !hakios_p1271463_thermal_stopped();
}
static bool p1464_boundary(void){
    return p1464_window && hakios_p1278_dpu_held_idle(p1464_frame) &&
        p1278_fifo_idle() && (rd(DSIM_FIFOCTRL)&EMPTY_RX) &&
        p1278_phy_drained(rd(0x1c));
}
static bool p1466_accept_late_boot_tail(const uint32_t *w,unsigned n){
    if(!p1466_boot_tail_armed || !n || n>P1466_TAIL_WORDS)return false;
    p1466_late_tail_n=n;p1466_late_tail_bad=0;
    for(unsigned i=0;i<n;i++){
        p1466_late_tail_word[i]=w[i];
        if(!p1466_tail_word_ok(w[i]))p1466_late_tail_bad=1;
    }
    return p1466_late_tail_bad==0;
}
static void p1464_retain(uint8_t reg,unsigned len,const uint32_t *w,unsigned n,
                         uint32_t pre,uint32_t first,uint32_t irq,unsigned reason,bool clean){
    if(p1464_trace_count>=8)return;
    struct p1464_rx_trace *t=&p1464_traces[p1464_trace_count++];
    t->reg=reg;t->len=len;t->n=n;t->pre=pre;t->first=first;t->irq=irq;t->reason=reason;t->clean=clean;
    for(unsigned i=0;i<n && i<RX_WORDS;i++)t->word[i]=w[i];
}
static bool p1464_rx_once(uint8_t reg,uint8_t *out,unsigned len){
    uint32_t w[RX_WORDS],irq=0,first=0;unsigned n=0,why=0;
    uint32_t pre=0;bool clean=false;
    if(!p1464_continue() || !len || len>40)return false;
    p1464_last_reg=reg;p146_rx_reads++;p1462_rx_sub=p1462_rx_n=0;
    p1461_rx_pre=p1461_rx_first=p146_rx_irq=0;
    bool preclean=p146_rx_collect(w,&n,deadline_us(10000));
    if(!preclean || !p1464_boundary()){
        p146_rx_stale+=n;why=6;p1466_boot_tail_armed=false;goto unsafe;
    }
    if(n){
        p146_rx_stale+=n;
        if(!p1466_accept_late_boot_tail(w,n)){why=6;p1466_boot_tail_armed=false;goto unsafe;}
        /* The only tolerated residue is a recognized terminal tail from
         * the one compatibility boot-ID transaction. Prove another quiet
         * boundary before issuing the first new BTA. */
        n=0;IOSleep(2);
        if(!(rd(DSIM_FIFOCTRL)&EMPTY_RX) || !p1464_boundary()){
            why=6;p1466_boot_tail_armed=false;goto unsafe;
        }
    }
    p1466_boot_tail_armed=false;
    wr(DSIM_INTSRC,RX_IRQ_OWNED);pre=rd(DSIM_INTSRC);p1461_rx_pre=pre;
    if(pre&(RX_IRQ_OWNED|P1464_RX_FATAL)){why=6;goto unsafe;}
    if(!p1464_continue()){why=10;goto rejected;}
    if(!dsim_packet(MAX_RETURN|len<<8,NULL,0) ||
       !dsim_packet(DCS_READ|(uint32_t)reg<<8|PKTHDR_BTA,NULL,0)){
        why=7;goto unsafe;
    }
    /* Wait the entire bounded response window, draining as data arrives.
     * A late word after the window cannot turn a timeout into success. */
    uint64_t until=deadline_us(20000);
    while(mach_absolute_time()<until){
        uint32_t observed=rd(DSIM_INTSRC);irq|=observed;
        if(!first && (observed&RX_IRQ_OWNED))first=observed;
        if(irq&P1464_RX_FATAL){why=9;goto unsafe;}
        if(!(rd(DSIM_FIFOCTRL)&EMPTY_RX)){
            if(n>=RX_WORDS){why=8;goto unsafe;}
            w[n++]=rd(DSIM_RXFIFO);
        }else IOSleep(1);
    }
    unsigned timely_n=n;
    uint32_t timely_irq=irq;
    clean=p146_rx_collect(w,&n,deadline_us(10000)) && p1464_boundary();
    irq|=rd(DSIM_INTSRC);
    if(!clean || (irq&P1464_RX_FATAL)){why=8;goto unsafe;}
    /* Complete clean boundary even for an unsupported register. A read
     * fence can prohibit further BTA without forbidding safe DCS writes. */
    wr(DSIM_INTSRC,RX_IRQ_OWNED);
    /* Keep another quiet interval after W1C. A late IRQ or word must
     * not be mistaken for the next independently requested response. */
    uint64_t quiet=deadline_us(3000);
    do {
        if((rd(DSIM_INTSRC)&(RX_IRQ_OWNED|P1464_RX_FATAL)) || !p1464_boundary()){
            why=6;goto unsafe;
        }
        if(mach_absolute_time()>=quiet)break;
        IOSleep(1);
    }while(true);
    if(!(timely_irq&(BTA_TIMEOUT|RX_DATA_DONE))){
        /* A clean but unacknowledged transaction is never provenance.
         * Stop BTA for this boot; the proven physical boundary permits
         * only serialized key cleanup and the non-calibration fallback. */
        why=12;p146_rx_fenced=true;goto rejected;
    }
    if(timely_n!=n){why=11;p146_rx_fenced=true;goto rejected;}
    why=p1464_parse_dcs(w,n,out,len);
    if(why){
        if(why!=1)p146_rx_fenced=true;
        goto rejected;
    }
    if(irq&BTA_TIMEOUT)p1464_candidates++;
    p146_rx_ok++;p146_rx_reason=0;p1464_last_reason=0;
    p1461_rx_first=first;p146_rx_irq=irq;p1464_last_irq=irq;
    p1462_record_rx(w,n);p1464_retain(reg,len,w,n,pre,first,irq,0,clean);
    return true;
unsafe:
    /* No more DCS/BTA on an unproved transport. Caller retains the
     * guard/fault owner rather than silently reopening the trigger. */
    p1464_transport_bad=true;p146_rx_fenced=true;
rejected:
    p146_rx_reason=why;p1464_last_reason=why;
    p1461_rx_first=first;p146_rx_irq=irq;p1464_last_irq=irq;
    p146_rx_discard+=n;p1462_record_rx(w,n);p1464_retain(reg,len,w,n,pre,first,irq,why,clean && !p1464_transport_bad);
    say("p1271464-rx: reg=%02x reason=%u clean=%u unsafe=%u words=%u irq=%x\n",reg,why,clean,p1464_transport_bad,n,irq);
    return false;
}
static bool p1464_match_id(uint8_t reg,const uint8_t *data,unsigned len){
    if(reg!=REG_ID)return true;
    if(len==3 && (((uint32_t)data[0]<<16)|((uint32_t)data[1]<<8)|data[2])==panel_id)return true;
    p1464_id_conflict=true;return false;
}
static bool p1464_pair(uint8_t reg,uint8_t *out,unsigned len,bool vendor){
    uint8_t a[40],b[40];
    if(!p1464_continue() || !len || len>40)return false;
    if(vendor && (!p1464_boundary() || (rd(DSIM_INTSRC)&P1464_RX_FATAL) ||
        !dsim_packet(0x15u|(0xb0u<<8),NULL,0))){p1464_transport_bad=true;return false;}
    if(!p1464_rx_once(reg,a,len) || !p1464_match_id(reg,a,len) || !p1464_continue())return false;
    if(vendor && (!p1464_boundary() || (rd(DSIM_INTSRC)&P1464_RX_FATAL) ||
        !dsim_packet(0x15u|(0xb0u<<8),NULL,0))){p1464_transport_bad=true;return false;}
    if(!p1464_rx_once(reg,b,len) || !p1464_match_id(reg,b,len) || !p1464_continue())return false;
    if(!p146_bytes_same(a,b,len)){
        p1464_mismatches++;
        if(reg==REG_ID)p1464_id_conflict=true;
        return false;
    }
    for(unsigned i=0;i<len;i++)out[i]=a[i];
    p1464_pairs++;return true;
}
/* Rev14.6.9: pair-read a vendor register at an exact Samsung GPARA
 * offset. This is used only by the explicit awake probe. Resetting B0
 * before each read prevents a previous offset from being accepted as
 * another register's state. */
static bool p1464_pair_at(uint8_t reg,uint8_t *out,unsigned len,uint8_t offset){
    uint8_t a[40],b[40];
    if(!p1464_continue() || !len || len>40)return false;
    uint32_t gpara=0x15u|(0xb0u<<8)|((uint32_t)offset<<16);
    if(!p1464_boundary() || (rd(DSIM_INTSRC)&P1464_RX_FATAL) || !dsim_packet(gpara,NULL,0)){
        p1464_transport_bad=true;return false;
    }
    if(!p1464_rx_once(reg,a,len) || !p1464_continue())return false;
    if(!p1464_boundary() || (rd(DSIM_INTSRC)&P1464_RX_FATAL) || !dsim_packet(gpara,NULL,0)){
        p1464_transport_bad=true;return false;
    }
    if(!p1464_rx_once(reg,b,len) || !p1464_continue())return false;
    if(!p146_bytes_same(a,b,len)){p1464_mismatches++;return false;}
    for(unsigned i=0;i<len;i++)out[i]=a[i];
    p1464_pairs++;return true;
}
/* Read twice with exact same bytes, and never continue a diagnostic
 * after display request changed. No BTA in the critical OFF/ON path. */
static bool p146_read_pair(uint8_t reg,uint8_t *out,unsigned len){
    uint8_t a[40],b[40];
    if(!p146_probe_continue() || !len || len>40)return false;
    if(!dsim_read_bounded(reg,a,len,20000) || !p146_probe_continue() ||
       !dsim_read_bounded(reg,b,len,20000) || !p146_bytes_same(a,b,len))return false;
    for(unsigned i=0;i<len;i++)out[i]=a[i];
    return true;
}
static uint32_t p146_aor_for_level(int level){
    uint32_t dimmest=gamma_panel?gamma_panel->aor[0]:AOR_DIMMEST;
    return dimmest-(dimmest-AOR_BRIGHTEST)*(uint32_t)(level*level)/(255*255);
}
static bool p146_origin(void){
    return p146_probe_continue() &&
        dsim_packet(0x15u|(0xb0u<<8),NULL,0);
}
static bool p146_vendor_pair(uint8_t reg,uint8_t *out,unsigned len){
    uint8_t a[40],b[40];
    if(!len || len>40 || !p146_origin() || !dsim_read_bounded(reg,a,len,20000) ||
       !p146_origin() || !dsim_read_bounded(reg,b,len,20000) ||
       !p146_bytes_same(a,b,len))return false;
    for(unsigned i=0;i<len;i++)out[i]=a[i];
    return true;
}
/* Explicit awake probe, with exclusive DPU hold and a new transport
 * drain after reads. Read support for vendor C5 is not assumed. A
 * nonmatching, unsupported or ambiguous result never authorizes replay. */
static unsigned p146_probe_locked(unsigned phase,unsigned scope){
    struct p146_ddic *v=phase==1?&p146_base:&p146_after;
    struct p1278_dpu_state d={0};struct p1278_link_state l={0};
    uint8_t id[3];unsigned reason=0;
    bool captured=false,admission_closed=false;
    p146_probe_seq++;*v=(struct p146_ddic){0};p146_probe_until=deadline_us(500000);
    if(phase==1){p146_ready=0;p146_base_level=-1;}
    admission_closed=hakios_p1271462_prepare_awake();
    if(!admission_closed || hakios_display_requested_on()!=1 || !hakios_p1278_dpu_hold_begin()){reason=1;goto done;}
    p1278_link_capture(&l);captured=hakios_p1278_dpu_capture(&d);
    if(!captured || p1278_admission(captured,&l,&d) ||
       !p1278_drain_held(d.frame)){reason=2;goto release;}
    bool clk=p144_dphy && p144_clock_witness();
    uint32_t pll[5];for(unsigned i=0;i<5;i++)pll[i]=p144_pll[i];
    if(!p146_read_pair(0x04,id,3) || (((uint32_t)id[0]<<16)|((uint32_t)id[1]<<8)|id[2])!=panel_id){reason=3;goto release;}
    v->valid|=1u<<8;
    for(unsigned i=0;i<5;i++)if((!scope || i==0 || i==4) && p146_read_pair((uint8_t)(0x0a+i),&v->status[i],1))v->valid|=1u<<i;
    if(scope && p146_probe_continue()){
        bool keys=panel_keys(true),origin_ok=true;
        if(keys){
            /* Known GPARA offset zero before each vendor read pair.
             * Same keys closed even on failure. No CA/C5 writes. */
            if(scope&P146_CA){
                if(p146_vendor_pair(REG_GAMMA,v->ca,HA8_CA) && p146_ca_valid(v->ca))v->valid|=1u<<5;
                if(p146_vendor_pair(REG_AOR,v->aor,2))v->valid|=1u<<6;
            }
            if((scope&P146_FFC) && p146_vendor_pair(0xc5,v->ffc,5))v->valid|=1u<<7;
            /* Reset pointer to origin if an RX transaction completed.
             * Never issue another read after a transport fence. */
            if(!p146_rx_fenced)origin_ok=dsim_packet(0x15u|(0xb0u<<8),NULL,0);
        }
        /* If link ownership is uncertain, do not issue more packets.
         * A key-close failure is fenced, never retried blindly. */
        bool closed=p1278_fifo_idle() && p1278_phy_drained(rd(0x1c)) && panel_keys(false);
        if(!keys || !closed || !origin_ok){reason=4;if(!closed || !origin_ok)p146_rx_fenced=true;goto release;}
    }
    bool live_clk=p144_clock_witness();
    if(phase==1 && !p146_rx_fenced && clk && live_clk &&
       p146_live_ffc_ok(p144_pll_stable,p144_pll_enable,p144_pll,pll,true)){
        for(unsigned i=0;i<5;i++)p146_pre_pll[i]=pll[i];
        if((v->valid&(1u<<7)) && p146_ffc_bytes(v->ffc) &&
           p146_live_ffc_ok(p146_boot_stable,p146_boot_enable,p146_boot_pll,pll,true))p146_ready|=P146_FFC;
    }
    if(phase==1 && !p146_rx_fenced && !gamma_ready && panel_level>=0 &&
       (v->valid&0x60u)==0x60u && (((unsigned)v->aor[0]<<8)|v->aor[1])==p146_aor_for_level(panel_level)){
        for(unsigned i=0;i<HA8_CA;i++)p146_restore_gamma[i]=v->ca[i];
        p146_base_level=panel_level;p146_ready|=P146_CA;
    }
    if(p146_rx_fenced)reason=5;
release:
    if(captured && !p1278_drain_held(d.frame) && !reason){reason=6;p146_rx_fenced=true;}
done:
    if(admission_closed && !hakios_p1271465_awake_abort()){reason=7;p146_rx_fenced=true;}
    if(hakios_display_requested_on()!=1 && !reason)reason=8;
    if(mach_absolute_time()>=p146_probe_until && !reason)reason=9;
    if(reason && phase==1)p146_ready=0;
    p146_probe_reason=reason;
    say("p127146-ddic: phase=%u scope=%u valid=%x reason=%u ready=%x status=%02x/%02x/%02x/%02x/%02x aor=%02x%02x ffc=%02x/%02x/%02x/%02x/%02x level=%d\n",
        phase,scope,v->valid,reason,p146_ready,v->status[0],v->status[1],v->status[2],v->status[3],v->status[4],v->aor[0],v->aor[1],v->ffc[0],v->ffc[1],v->ffc[2],v->ffc[3],v->ffc[4],panel_level);
    if(v->valid&(1u<<5))say_bytes(phase==1?"p127146 baseline CA":"p127146 after CA",v->ca,HA8_CA);
    return reason;
}
static bool p146_profile_valid(void){
    if(p144_ddic_fenced || ((p146_profile&(P146_FFC|P146_CA|P146_BL)) & ~p146_ready) ||
       ((p146_profile&(P146_FFC|P146_CA|P146_BL)) && p146_rx_fenced))return false;
    if((p146_profile&P146_CA) && (gamma_ready || panel_level!=p146_base_level))return false;
    if((p146_profile&P146_BL) &&
       (p146_base.bl_valid!=P1469_BL_ALL || panel_level!=p146_base_level ||
        (p146_ready&(P146_FFC|P146_CA|P146_BL))!=(P146_FFC|P146_CA|P146_BL)))return false;
    if((p146_profile&P146_FFC) && (!p144_dphy || !p144_clock_witness() ||
       !p146_live_ffc_ok(p144_pll_stable,p144_pll_enable,p144_pll,p146_pre_pll,true)))return false;
    return true;
}
/* Select only independently qualified optional fields. Do this under
 * panel_lock immediately before OFF, and never use a stale CA/AOR pair
 * after an awake brightness change or a changed PLL tuple. */
static uint32_t p1464_choose_profile(void){
    uint32_t profile=P146_DSU|P146_SHORT;
    /* Rev14.6.8 variant2 isolates the two-byte packet encoding while
     * retaining the same WQHD DSU geometry. Variants0/1 remain profile12. */
    if(p1463_direct && p1468_selected==P1468_STOCK_LONG2)profile&=~P146_SHORT;
    /* Optional vendor state can extend the base profile only after an
     * explicit awake probe completed with a restored presenter/DPU lifecycle. */
    if(!p1465_vendor_qualified || p146_rx_fenced || p1464_transport_bad || p1464_id_conflict)return profile;
    if((p146_ready&P146_CA) && !gamma_ready && panel_level==p146_base_level)profile|=P146_CA;
    if((p146_ready&P146_FFC) && p144_dphy){
        (void)p144_clock_witness();
        if(p146_live_ffc_ok(p144_pll_stable,p144_pll_enable,p144_pll,p146_pre_pll,true))profile|=P146_FFC;
    }
    if(p1469_selected==P1469_CAPTURED_SETBL &&
       (profile&(P146_FFC|P146_CA))==(P146_FFC|P146_CA) &&
       (p146_ready&P146_BL) && p146_base.bl_valid==P1469_BL_ALL &&
       panel_level==p146_base_level)profile|=P146_BL;
    return profile;
}
static bool p1462_frame_same(const struct p1278_dpu_state *d){
    return (p147_uses_guard(p1278_off_mode) || p147_is_shallow(p1278_off_mode))?p1462_dpu_frame_same(&p1278_pre_dpu,d):
        p1278_dpu_same(&p1278_pre_dpu,d);
}
static bool p1278_completed(uint32_t gen,uint64_t now){
    struct p1278_link_state l;
    struct p1278_dpu_state d;
    uint32_t frame=0,submitted=0;
    if(p1277_panel_failed || !p1278_replay_ok || now<p1278_not_before)return false;
    if(!p1278_fifo_idle()){p1278_refusal|=P78_FIFO;p146_note_refusal(P78_FIFO);return false;}
    if(!hakios_p1278_dpu_full_latched(gen,&frame,&submitted)){p1278_refusal|=P78_FRAME;p146_note_refusal(P78_FRAME);return false;}
    p1278_link_capture(&l);
    bool captured=hakios_p1278_dpu_capture(&d);
    uint32_t why=p1278_admission(captured,&l,&d);
    if(!captured || d.frame!=frame || !p1278_link_same(&p1278_pre_link,&l) ||
       !p1462_frame_same(&d))why|=P78_CHANGED;
    if(why){p1278_refusal|=why;p146_note_refusal(why);return false;}
    p1278_first_frame=submitted;p1278_done_frame=frame;return true;
}
/* A timeout is a compatibility wake, never success evidence. */
/* A new normal GPU-backed full-window submission after 29.
 * Timeout is visible but unqualified; never force another DCS. */
static void p144_post_finish(unsigned result){
    uint32_t gen=p144_post_gen;
    p144_post_result=result;p144_post_gen=0;
    __atomic_store_n(&fresh_ready,0,__ATOMIC_RELEASE);
    /* Rev14.6.7: post29 generation is retained as host telemetry, but the
     * DPU-only resync no longer depends on result==1. A clean direct wake
     * must also release its pilot owner on a strict witness timeout. */
    if(p1463_direct && p1278_off_mode==2 && p1278_replay_ok &&
       !p1277_panel_wake_uncertain && !p144_ddic_fenced && !panel_asleep){
        if(result==1)p1464_host_done=1;
        p143_review_pending=false;
        hakios_p12711_pilot_release(2);
    }
    if(p147_is_shallow(p1278_off_mode) && result!=1){
        p143_review_pending=false;p1277_panel_retire();p1278_reviewed=0;
        if(!p1277_panel_wake_uncertain && !p144_ddic_fenced)hakios_p12711_pilot_release(2);
    }
    say("p127144-post29: gen=%u result=%u submit=%u done=%u at=%llu\n",gen,result,p144_post_submit,p144_post_done,(unsigned long long)mach_absolute_time());
}
static void fresh_worker(thread_call_param_t a __unused,thread_call_param_t b __unused){
    P545_DISP_GUARD_VOID(true);
    static const uint8_t key_on[]={0x9f,0xa5,0xa5},key_off[]={0x9f,0x5a,0x5a},on[]={0x29};
    lck_mtx_lock(panel_lock);
    uint32_t gen=hakios_p127545_panel_generation();
    if(p144_post_gen){
        uint32_t frame=0,submit=0;
        if(gen!=p144_post_gen || hakios_display_requested_on()!=1 || panel_asleep)p144_post_finish(3);
        else if(mach_absolute_time()>=p144_post_until)p144_post_finish(2);
        else if(hakios_p1278_dpu_full_latched(gen,&frame,&submit)){
            struct p1278_link_state l;struct p1278_dpu_state d;
            bool held=hakios_p1278_dpu_hold_begin();
            bool ok=false;
            if(held){
                p1278_link_capture(&l);
                ok=hakios_p1278_dpu_capture(&d) && d.frame==frame &&
                    p1278_dpu_wqhd(&d) && p1462_frame_same(&d) &&
                    p1278_link_same(&p1278_pre_link,&l) && p1278_drain_held(frame);
                if(ok){p1278_snapshot("post29",&l,&d);p146_host_snapshot(5);}
                if(!hakios_p1278_dpu_hold_end()){
                    p1278_reason=8;p1277_panel_retire();
                    __atomic_store_n(&p1277_panel_wake_uncertain,1,__ATOMIC_RELEASE);
                    p144_post_finish(4);lck_mtx_unlock(panel_lock);return;
                }
            }
            if(hakios_p1278_dpu_hold_faulted()){
                p1278_reason=8;p1277_panel_retire();
                __atomic_store_n(&p1277_panel_wake_uncertain,1,__ATOMIC_RELEASE);
                p144_post_finish(4);
            }else if(ok && hakios_display_requested_on()==1){
                p144_post_submit=submit;p144_post_done=frame;p144_post_finish(1);
            }else fresh_schedule();
        }else fresh_schedule();
        lck_mtx_unlock(panel_lock);return;
    }
    if(!gen || hakios_display_requested_on()!=1 || panel_asleep){lck_mtx_unlock(panel_lock);return;}
    uint64_t now=mach_absolute_time();
    bool rev8=p1278_permission && p1278_off_mode && p1277_panel_persistent;
    bool latched=now<fresh_deadline && (rev8?p1278_completed(gen,now):
        (rd(DSIM_CONFIG)==fresh_dsim && hakios_p127545_frame_latched(gen)));
    if(!latched && now<fresh_deadline){fresh_schedule();lck_mtx_unlock(panel_lock);return;}
    bool held=false;
    if(rev8 && latched){
        /* Close the last race: drain and mask TE before 29. Never
         * turn on while a subsequent transfer is still in progress. */
        held=hakios_p1278_dpu_hold_begin();
        struct p1278_link_state l;struct p1278_dpu_state d;
        if(held)p1278_link_capture(&l);
        latched=held && hakios_p1278_dpu_capture(&d) && d.frame==p1278_done_frame &&
            p1278_dpu_wqhd(&d) && p1462_frame_same(&d) &&
            p1278_link_same(&p1278_pre_link,&l) && p1278_drain_held(d.frame) &&
            !p1277_panel_failed && hakios_display_requested_on()==1;
        if(latched){p1278_snapshot("complete",&l,&d);if(p1278_off_mode==2)p146_host_snapshot(4);}
        else {uint32_t why=held?P78_DRAIN:P78_HOLD;p1278_refusal|=why;p146_note_refusal(why);}
        if(!latched && held){if(!hakios_p1278_dpu_hold_end()){p1278_wake_cmd_ok=false;p1278_refusal|=P78_RESTORE;}held=false;}
        if(hakios_p1278_dpu_hold_faulted()){p1278_wake_cmd_ok=false;p1278_refusal|=P78_RESTORE;}
        if(!latched && mach_absolute_time()<fresh_deadline && p1278_wake_cmd_ok){fresh_schedule();lck_mtx_unlock(panel_lock);return;}
    }
    __atomic_store_n(&fresh_ready,0,__ATOMIC_RELEASE);
    if(hakios_display_requested_on()!=1){if(held)(void)hakios_p1278_dpu_hold_end();if(rev8){p1277_panel_retire();p1278_reason=7;p1278_reviewed=0;panel_asleep=true;__atomic_store_n(&p1277_panel_wake_uncertain,1,__ATOMIC_RELEASE);if(p147_is_shallow(p1278_off_mode))p144_ddic_fenced=true;}lck_mtx_unlock(panel_lock);return;}
    if(rev8)say("p12713-panel-wake: phase=before29 at=%llu gen=%u latch=%u held=%u replay=%u cmd_ok=%u refusal=%x deadline=%llu not_before=%llu\n",
        (unsigned long long)mach_absolute_time(),gen,latched,held,p1278_replay_ok,p1278_wake_cmd_ok,p1278_refusal,
        (unsigned long long)fresh_deadline,(unsigned long long)p1278_not_before);
    /* A compatibility 29 is only permissible after command restore.
     * A deep sleep with failed decoder/hold/drain is not a recoverable
     * command sequence. Keep the fence; never expose that stale image. */
    bool allow29=!rev8 || (p1278_wake_cmd_ok && (latched || p1278_off_mode==1));
    if(rev8 && p147_is_shallow(p1278_off_mode))allow29=p1278_wake_cmd_ok && held && latched;
    bool ok=false;
    /* All ordinary brightness requests are deferred until the serialized
     * 29 transaction and hold release finish. Flush the latest request
     * here under the same proven mask, before exposing the frame. */
    if(allow29 && p1463_direct && rev8 && p1278_off_mode==2){
        if(!held || !latched || p146_applied!=p146_profile)allow29=false;
        else if(panel_level!=p1464_brightness_sent){
            int desired=panel_level;
            if(panel_set_impl(desired,true) || !p1278_drain_held(p1278_done_frame))allow29=false;
            else p1464_brightness_sent=desired;
        }
    }
    if(rev8 && allow29 && p147_is_shallow(p1278_off_mode) && panel_level!=p147_sent_level){
        int desired=panel_level;
        if(panel_set_impl(desired,true) || !p1278_drain_held(p1278_done_frame))allow29=false;
        else {p147_sent_level=desired;p147_brightness_updates++;}
    }
    if(allow29){
        ok=dsim_send(key_on,sizeof(key_on)) && dsim_send(on,sizeof(on));
        ok=dsim_send(key_off,sizeof(key_off)) && ok;
    }else{p143_wake_blocked++;p1278_refusal|=P78_COMMAND;}
    if(rev8 && ok && p147_is_shallow(p1278_off_mode))p147_dcs29++;
    if(rev8 && !latched)p143_wake_timeout++;
    if(rev8)say("p127143-panel-wake: gen=%u mode=%u allow29=%u latch=%u timeout=%u sleepout_at=%llu release_at=%llu fifo=%x irq=%x\n",
        gen,p1278_off_mode,allow29,latched,!latched,(unsigned long long)p143_sleepout_at,
        (unsigned long long)p143_release_at,rd(DSIM_FIFOCTRL),rd(DSIM_INTSRC));
    if(rev8 && (p1278_off_mode==2 || p147_is_shallow(p1278_off_mode)) && ok && held){
        p144_display29_at=mach_absolute_time();
        IOSleep(20);
        if(fresh_gen!=gen || !hakios_p1278_dpu_held_idle(p1278_done_frame)){
            ok=false;p1278_wake_cmd_ok=false;p1278_refusal|=P78_CHANGED;
        }
    }
    if(held && !hakios_p1278_dpu_hold_end()){ok=false;p1278_wake_cmd_ok=false;p1278_refusal|=P78_RESTORE;}
    if(rev8 && p1278_off_mode==2){
        p144_post_release_at=mach_absolute_time();
        if(p1463_direct && ok)p1463_brightness_blocked=false;
    }
    if(rev8 && p147_is_shallow(p1278_off_mode)){
        p144_post_release_at=mach_absolute_time();
        if(ok)p147_shallow_blocked=false;
        else p144_ddic_fenced=true;
    }
    if(rev8)p146_note_refusal(p1278_refusal);
    if(rev8)say("p12713-panel-wake: phase=after29 at=%llu gen=%u latch=%u command_restore_ok=%u refusal=%x\n",
        (unsigned long long)mach_absolute_time(),gen,latched,ok,p1278_refusal);
    bool persistent=__atomic_load_n(&p1277_panel_persistent,__ATOMIC_ACQUIRE)!=0;
    if(latched && ok){fresh_ok++;if(rev8){p1278_clean_cycles++;p1278_reason=0;p1278_refusal=0;}}else{
        if(rev8){p1278_reason=ok?5:6;p1278_reviewed=0;p1278_refusal|=ok?P78_FRAME:P78_COMMAND;
            if(p1278_off_mode==2 && !ok)p144_ddic_fenced=true;
        }
        fresh_fallback++;if(!ok)fresh_fault++;
        if(persistent)p1277_panel_retire();
    }
    /* A verified fresh frame keeps Rev7 armed across screen cycles.
     * Any timeout/failed DCS retires it, never certifies success. */
    if(ok && persistent && (!rev8 || (latched && p1278_replay_ok)))__atomic_store_n(&p1277_panel_wake_uncertain,0,__ATOMIC_RELEASE);
    /* Rev14.6.7: exercise the no-DDIC repair immediately after the clean
     * DCS29 wake has been published as certain, independent of the later
     * full-latched post29 witness. The awake-specific acquisition drains
     * accepted shadow work with HW trigger still unmasked before masking. */
    if(rev8 && p1278_off_mode==2 && p1463_direct && latched && ok &&
       p1278_replay_ok && hakios_display_requested_on()==1 &&
       !p1277_panel_wake_uncertain && !p144_ddic_fenced){
        p1466_auto_resync++;
        if(!hakios_p1271466_scanout_resync(3000))p1466_resync_fail++;
    }
    if(rev8 && ok && !latched && p1278_wake_cmd_ok && p1278_off_mode==1){/* shallow visible compatibility path is not qualified */
        __atomic_store_n(&p1277_panel_wake_uncertain,0,__ATOMIC_RELEASE);
    }
    if(ok && (!rev8 || p1278_wake_cmd_ok) && (!persistent || !latched))fresh_disarm();
    if(rev8 && latched && ok){
        /* One physical review per successful wake. Do not leave a sleep
         * owner armed across the next OFF while review is outstanding. */
        p143_review_pending=true;
        __atomic_store_n(&p1277_panel_request,0,__ATOMIC_RELEASE);
        fresh_disarm();
        if((p1278_off_mode==2 || p147_is_shallow(p1278_off_mode)) && hakios_display_requested_on()!=1)p144_post_finish(3);
        else if(p1278_off_mode==2 || p147_is_shallow(p1278_off_mode)){
            if(++fresh_gen==0)++fresh_gen;
            p144_post_gen=fresh_gen;p145_post_last_gen=fresh_gen;p144_post_result=0;
            p144_post_submit=p144_post_done=0;
            clock_interval_to_deadline(2000,NSEC_PER_MSEC,&p144_post_until);
            __atomic_store_n(&fresh_ready,p144_post_gen,__ATOMIC_RELEASE);
            fresh_schedule();
        }
    }
    say("p127545-panel: gen=%u latch=%u display29=%u fallback=%u\n",gen,latched,ok,!latched||!ok);
    if(rev8)say("p12781-panel: mode=%u gen=%u submit=%u done=%u replay=%u dcs29=%u clean=%u reason=%u refusal=%x drain=%u irq_raw=%08x diag=%x raw=%02x/%02x/%02x/%02x\n",p1278_off_mode,gen,p1278_first_frame,p1278_done_frame,p1278_replay_ok,ok,p1278_clean_cycles,p1278_reason,p1278_refusal,p1278_drain_samples,p1278_frame_irq_raw,p1278_diag_valid,p1278_diag_raw[0],p1278_diag_raw[1],p1278_diag_raw[2],p1278_diag_raw[3]);
    lck_mtx_unlock(panel_lock);
}

int
hakios_p9_panel_auto_on(void)
{
    return (int)((p1463_direct && p1467_direct_armed &&
                  !__atomic_load_n(&p1463_attempted,__ATOMIC_ACQUIRE)) ||
        __atomic_load_n(&p9_panel_auto, __ATOMIC_ACQUIRE) || __atomic_load_n(&fresh_mode,__ATOMIC_ACQUIRE) ||
        __atomic_load_n(&p1277_panel_request,__ATOMIC_ACQUIRE) || __atomic_load_n(&p1277_panel_wake_uncertain,__ATOMIC_ACQUIRE));
}

/* Rev8 persistent path. Caller holds panel_lock and stock DISP scope.
 * The sleep/wake commands use a bounded TE mask owned by DPU, never
 * change host DSC registers, and always release the mask before waiting
 * for fresh presentation. A failed witness retires the pilot. */
static int p1278_power_locked(bool on){
    static const uint8_t key[]={0x9f,0xa5,0xa5},close[]={0x9f,0x5a,0x5a};
    static const uint8_t off[]={0x28},in[]={0x10},out[]={0x11};
    if(p144_ddic_fenced)return EIO;
    if(!on && fresh_ready && !panel_asleep){
        __atomic_store_n(&fresh_ready,0,__ATOMIC_RELEASE);
        p1277_panel_retire();p1278_reviewed=0;p1278_reason=7;
        __atomic_store_n(&p1278_off_verified,0,__ATOMIC_RELEASE);
        __atomic_store_n(&p1277_panel_sleep_verified,0,__ATOMIC_RELEASE);
        __atomic_store_n(&p1277_panel_wake_uncertain,1,__ATOMIC_RELEASE);
        if(p147_is_shallow(p1278_off_mode))p144_ddic_fenced=true; /* no retry after interrupted guarded trial */
        panel_asleep=true; /* DCS29 was not sent: next ON recovers legacy paths only */
        return EBUSY;
    }
    if(on && fresh_ready && !panel_asleep)return 0;
    if(on==!panel_asleep && !(on && p1277_panel_wake_uncertain))return 0;
    if(!on && p1277_panel_failed)return EIO;
    if(++fresh_gen==0)++fresh_gen;
    __atomic_store_n(&fresh_ready,0,__ATOMIC_RELEASE);
    __atomic_store_n(&p1278_off_verified,0,__ATOMIC_RELEASE);
    __atomic_store_n(&p1277_panel_sleep_verified,0,__ATOMIC_RELEASE);
    if(!on){
        p1278_refusal=0;p1278_drain_samples=0;p1278_frame_irq_raw=0;
        p146_refusal_or=p146_refusal_first=p146_refusal_last=p146_refusal_count=0;
        p146_host_seq=p146_host_changed=p146_applied=0;
        if(p1278_mode==2 && p1463_direct){
            uint32_t old=p146_profile;
            p146_profile=p1464_choose_profile();
            p1464_dropped|=old&~p146_profile;
        }
        if(p1278_mode==2 && !p146_profile_valid()){
            p1278_refusal=P78_COMMAND;p1278_reason=1;p1277_panel_retire();fresh_disarm();
            if(p1279_panel)hakios_p12711_pilot_release(2);
            say("p127146: profile invalid before OFF; no DCS profile=%u ready=%u\n",p146_profile,p146_ready);
            return EPERM;
        }
        if(!p1278_panel_id_ok(panel_id) || !panel_write || panel_level<0 ||
           (p1278_mode==2 && !(p1278_reviewed&1u) && !(p1463_direct && p1463_attempted))){
            p1278_refusal=P78_ID;p1278_reason=1;p1277_panel_retire();fresh_disarm();
            if(p1279_panel && !panel_asleep && !p1277_panel_wake_uncertain)hakios_p12711_pilot_release(2);
            return EBUSY;
        }
        const bool guard=p147_uses_guard(p1278_mode);
        if(guard && !hakios_p1271462_prepare()){
            p1278_refusal=P78_HOLD;p1278_reason=1;p1277_panel_retire();fresh_disarm();
            if(p1279_panel && !panel_asleep && !p1277_panel_wake_uncertain)hakios_p12711_pilot_release(2);
            return EBUSY;
        }
        if(p1278_mode==2)say("p127145-off: begin gen=%u requested=%d at=%llu\n",fresh_gen,hakios_display_requested_on(),(unsigned long long)mach_absolute_time());
        if(!(guard?hakios_p127144_dpu_hold_quiet():hakios_p1278_dpu_hold_begin())){
            if(guard)p144_shadow_refused++;
            p1278_refusal=P78_HOLD;p1278_reason=1;
            if(hakios_p1278_dpu_hold_faulted()){p1278_refusal|=P78_RESTORE;p1278_reason=8;
                __atomic_store_n(&p1277_panel_wake_uncertain,1,__ATOMIC_RELEASE);}
            p1277_panel_retire();fresh_disarm();
            if(guard)hakios_p1271462_cancel();
            /* A pre-DCS refusal with no hold fault is a safe retirement.
             * Leave failed sticky, release exclusive owner only if awake. */
            if(p1279_panel && !panel_asleep && !p1277_panel_wake_uncertain)hakios_p12711_pilot_release(2);
            return EBUSY;
        }
        p1278_link_capture(&p1278_pre_link);
        p1278_pre_valid=hakios_p1278_dpu_capture(&p1278_pre_dpu);
        if(p1278_pre_valid)p1278_snapshot("before-off",&p1278_pre_link,&p1278_pre_dpu);
        p1278_refusal=p1278_admission(p1278_pre_valid,&p1278_pre_link,&p1278_pre_dpu);
        if(guard && p1278_pre_valid && p1278_pre_dpu.shadow)p1278_refusal|=P78_CHANGED;
        if(!p1278_refusal && !p1278_drain_held(p1278_pre_dpu.frame))p1278_refusal|=P78_DRAIN;
        if(p1278_refusal){
            bool released=hakios_p1278_dpu_hold_end();
            if(!released){p1278_refusal|=P78_RESTORE;__atomic_store_n(&p1277_panel_wake_uncertain,1,__ATOMIC_RELEASE);}
            p1278_reason=released?2:8;p1277_panel_retire();fresh_disarm();
            if(guard)hakios_p1271462_cancel();
            say("p12781-panel: pre-off refused mask=%x released=%u (no DCS)\n",p1278_refusal,released);
            if(p1279_panel && released && !panel_asleep && !p1277_panel_wake_uncertain)hakios_p12711_pilot_release(2);
            return EIO;
        }
        /* BTA diagnostic reads perturb the transport after the initial
         * drain (observed refusal128). Rev9 does NOT execute optional BTA
         * in either critical DCS transition. Mandatory drain unchanged. */
        if(!p1279_panel && !(p1278_diag_valid&3u))p1278_read_diag(0);
        bool link_drain=p1278_drain_held(p1278_pre_dpu.frame);
        bool dpu_quiet=!guard || hakios_p127144_dpu_held_quiet(p1278_pre_dpu.frame);
        int requested=hakios_display_requested_on();
        bool direct_safe=!p1463_direct || (!hakios_p1271463_thermal_stopped() && hakios_p1271463_power_idle());
        if(!link_drain || !dpu_quiet || requested!=0 || !direct_safe){
            if(!direct_safe)p1463_direct_reason=6;
            if(p1278_mode==2)say("p127145-off: pre28 refused link_drain=%u dpu_quiet=%u requested=%d at=%llu\n",link_drain,dpu_quiet,requested,(unsigned long long)mach_absolute_time());
            if(guard)p144_shadow_refused++;
            bool released=hakios_p1278_dpu_hold_end();
            p1278_refusal|=P78_DRAIN;
            if(!released){p1278_refusal|=P78_RESTORE;__atomic_store_n(&p1277_panel_wake_uncertain,1,__ATOMIC_RELEASE);}
            p1278_reason=released?2:8;p1277_panel_retire();fresh_disarm();
            if(guard)hakios_p1271462_cancel();
            if(p1279_panel && released && !panel_asleep && !p1277_panel_wake_uncertain)hakios_p12711_pilot_release(2);
            return EIO;
        }
        p1278_off_mode=p1278_mode;p1278_replay_ok=false;p1278_wake_cmd_ok=false;
        p143_sleepout_at=p143_release_at=0;
        p144_sync_mask=p144_sync_failed=p144_ffc_blocked=0;p144_post_result=p144_post_submit=p144_post_done=p145_post_last_gen=0;
        p144_ffc_pre=p1278_off_mode==2 && p144_clock_witness();
        if(p1278_off_mode==2)p146_host_snapshot(1);
        p144_display29_at=p144_post_release_at=0;
        if(p1278_off_mode==2)p1463_brightness_blocked=true;
        if(p147_is_shallow(p1278_off_mode)){p147_shallow_blocked=true;p147_sent_level=panel_level;}
        bool first=dsim_send(key,sizeof(key)) && dsim_send(off,sizeof(off));
        first=dsim_send(close,sizeof(close)) && first;
        IOSleep(20);
        bool second=true;
        if(p1278_off_mode==2){
            p147_sleep_in_attempts++;
            /* After 28 commits, finish the serialized sleep sequence even if an ON
             * request arrived; the queued ON will restore the known state. */
            second=first && hakios_p1278_dpu_held_idle(p1278_pre_dpu.frame) &&
                dsim_send(key,sizeof(key)) && dsim_send(in,sizeof(in));
            second=dsim_send(close,sizeof(close)) && second;
        }
        if(p1278_off_mode==2){
            IOSleep(100);
            if(!hakios_p1278_dpu_held_idle(p1278_pre_dpu.frame))second=false;
        }
        /* Deep OFF transfers the mask to a persistent owner without
         * releasing TE. No mutex is held while the panel sleeps. */
        if(first && p147_is_shallow(p1278_off_mode))p147_dcs28++;
        bool released=guard ?
            hakios_p1271462_park(p1278_pre_dpu.frame,first&&second&&p1278_drain_held(p1278_pre_dpu.frame)) :
            hakios_p1278_dpu_hold_end();
        panel_asleep=true;fresh_off_ok=first&&second&&released;
        if(fresh_off_ok){
            p1278_off_count++;
            if(p147_is_shallow(p1278_off_mode)){
                p147_off_at=mach_absolute_time();
                say("p127147-off: selector=%u guard=%u at=%llu frame=%u\n",p147_selector,guard,(unsigned long long)p147_off_at,p1278_pre_dpu.frame);
            }
            if(p1278_off_mode==2){fresh_sleep++;__atomic_store_n(&p1277_panel_sleep_verified,1,__ATOMIC_RELEASE);}
            __atomic_store_n(&p1278_off_verified,1,__ATOMIC_RELEASE);
            __atomic_store_n(&p1277_panel_wake_uncertain,0,__ATOMIC_RELEASE);
            if(p1278_off_mode==P147_OFF_GUARDED_SHALLOW)
                __atomic_store_n(&p148_off_live,1,__ATOMIC_RELEASE);
        }else{
            p1278_reason=3;fresh_fault++;p1277_panel_retire();p1278_reviewed=0;
            if(p1278_off_mode==2 || p147_is_shallow(p1278_off_mode))p144_ddic_fenced=true;
            p1278_refusal|=P78_COMMAND;if(!released)p1278_refusal|=P78_RESTORE;
            __atomic_store_n(&p1277_panel_wake_uncertain,1,__ATOMIC_RELEASE);
        }
        say("p1278-panel: off mode=%u gen=%u dcs28=%u dcs10=%u released=%u verified=%u\n",p1278_off_mode,fresh_gen,first,p1278_off_mode==2&&second,released,fresh_off_ok);
        return fresh_off_ok?0:EIO;
    }
    __atomic_store_n(&p1277_panel_wake_uncertain,1,__ATOMIC_RELEASE);
    struct p1278_link_state l;
    struct p1278_dpu_state d;
    const bool guard=p147_uses_guard(p1278_off_mode);
    const bool shallow_trial=p147_is_shallow(p1278_off_mode);
    if(shallow_trial && p147_off_at){
        uint64_t ns=0;absolutetime_to_nanoseconds(mach_absolute_time()-p147_off_at,&ns);
        p147_off_ms=ns/NSEC_PER_MSEC;
        say("p127147-wake: selector=%u guard=%u off_ms=%llu at=%llu\n",p147_selector,guard,(unsigned long long)p147_off_ms,(unsigned long long)mach_absolute_time());
    }
    bool held=guard?hakios_p1271462_adopt():hakios_p1278_dpu_hold_begin();
    bool valid=false;
    if(held){
        p1278_link_capture(&l);
        bool captured=hakios_p1278_dpu_capture(&d);
        if(captured)p1278_snapshot("before-wake",&l,&d);
        if(p1278_off_mode==2)p146_host_snapshot(2);
        p1278_refusal=p1278_admission(captured,&l,&d);
        if(!p1278_pre_valid || !captured || !p1278_link_same(&p1278_pre_link,&l) ||
           !p1278_dpu_same(&p1278_pre_dpu,&d))p1278_refusal|=P78_CHANGED;
        if(!p1278_refusal && !p1278_drain_held(d.frame))p1278_refusal|=P78_DRAIN;
        valid=p1278_refusal==0;
    }else p1278_refusal|=P78_HOLD;
    p146_note_refusal(p1278_refusal);
    bool replay=valid && fresh_off_ok && !p1277_panel_failed;
    /* Never send Sleep-Out without a proven adopted mask and exact
     * pre-wake link/DSC invariants. No compatibility 11 on this path. */
    if((guard || shallow_trial) && (!held || !replay || hakios_display_requested_on()!=1)){
        if(held){if(guard)(void)hakios_p1271462_finish(false);else (void)hakios_p1278_dpu_hold_end();}
        p144_ddic_fenced=true;p1278_reason=4;p1277_panel_retire();p1278_reviewed=0;
        p1278_refusal|=P78_COMMAND;p146_note_refusal(p1278_refusal);
        return EIO;
    }
    bool sleepout=true;
    if(p1278_off_mode==2){
        if(replay){p147_decoder_attempts++;replay=p1278_dsc_decoder();} /* COMP + PPS before 11 */
        p147_sleep_out_attempts++;
        bool started=replay && hakios_p1278_dpu_held_idle(d.frame) &&
            hakios_display_requested_on()==1;
        if(p1463_direct){
            /* Both stock S0/S1 init tables close L1 before standard
             * DCS11. Do not open a vendor page around Sleep-Out. */
            sleepout=started && dsim_send(out,sizeof(out));
        }else{
            sleepout=started && dsim_send(key,sizeof(key)) && dsim_send(out,sizeof(out));
            if(started && p1278_fifo_idle())sleepout=dsim_send(close,sizeof(close)) && sleepout;
            else sleepout=false;
        }
        p143_sleepout_at=mach_absolute_time();
        p1278_not_before=deadline_us(120000);
        /* The old path unmasked TE after only 30ms, so a frame could
         * be sent during the DDIC's sleep-out settling window. Wait
         * before full-area replay and publication of fresh_ready.
         * DPU transition mutex is held, no spin lock across sleep. */
        IOSleep(120);
        if(mach_absolute_time()<p1278_not_before || hakios_display_requested_on()!=1)replay=false;
        if(replay && sleepout && (p146_profile&P146_DSU) && !p1278_drain_held(d.frame))replay=false;
        if(replay && sleepout){p147_replay_attempts++;replay=p1278_full_area();if(replay)p1278_replays++;}
        if(held)p146_host_snapshot(3);
    }else p1278_not_before=deadline_us(20000);
    if(!p1279_panel && held && !(p1278_diag_valid&12u) && (p1278_off_mode!=2 || (replay && sleepout)))p1278_read_diag(2);
    /* After an incomplete deep replay (especially GPARA), do not send
     * brightness or other target commands into uncertain DDIC state. */
    int desired=panel_level;
    p146_restore_ca=p1278_off_mode==2 && (p146_profile&P146_CA) && (p146_ready&P146_CA) &&
        !gamma_ready && (p1463_direct || panel_level==p146_base_level);
    /* Replay the captured CA at its proven AOR first. A request received
     * during sleep then uses the ordinary AOR-only path, never a fabricated
     * CA for a different level. Keep the latest desired level on error. */
    int restore_level=(p1463_direct && p146_restore_ca)?p146_base_level:desired;
    bool full_bl=p1278_off_mode==2 && (p146_profile&P146_BL);
    int brightness_error=shallow_trial?0:
        (p1278_off_mode==2 && (!replay || !sleepout))?EIO:
        full_bl?(p1469_set_bl_replay()?0:EIO):
        restore_level>=0?panel_set_impl(restore_level,true):EINVAL;
    if(!full_bl && p146_restore_ca && !brightness_error)p146_applied|=P146_CA;
    p146_restore_ca=false;
    if(p1463_direct && p1278_off_mode==2){
        if(!brightness_error && restore_level!=desired)
            brightness_error=panel_set_impl(desired,true);
        p1464_brightness_sent=brightness_error?-1:desired;
        panel_level=desired;
    }
    if(p1278_off_mode==2)IOSleep(5);
    bool drained=held && ((guard || shallow_trial)?p1278_drain_held(d.frame):p1278_fifo_idle()) && hakios_display_requested_on()==1;
    /* Publish the new generation before releasing TE: a normal renderer
     * may queue a fresh buffer while the trigger is still held. The worker
     * cannot run until panel_lock is released, after restore is witnessed. */
    p1278_drain_samples=0;p1278_first_frame=p1278_done_frame=0;
    clock_interval_to_deadline(650,NSEC_PER_MSEC,&fresh_deadline);
    if((!guard && !shallow_trial) || (drained && sleepout && replay && !brightness_error))
        __atomic_store_n(&fresh_ready,fresh_gen,__ATOMIC_RELEASE);
    bool released=held && (guard ?
        hakios_p1271462_finish(drained && sleepout && replay && !brightness_error) :
        hakios_p1278_dpu_hold_end());
    p143_release_at=mach_absolute_time();
    if(!drained)p1278_refusal|=P78_FIFO;
    if(!released)p1278_refusal|=P78_RESTORE;
    if(!sleepout || brightness_error || !replay)p1278_refusal|=P78_COMMAND;
    p146_note_refusal(p1278_refusal);
    if((p1278_off_mode==2 && !released) || (shallow_trial && (!released || !drained || !replay))){
        __atomic_store_n(&fresh_ready,0,__ATOMIC_RELEASE);
        p144_ddic_fenced=true;p1278_reason=4;p1277_panel_retire();p1278_reviewed=0;
        /* panel_asleep remains true/uncertain; no wake worker or 29. */
        say("p1271462: deep restore failed; admission closed, recovery required refusal=%x\n",p1278_refusal);
        return EIO;
    }
    if(p1278_off_mode==2 && !p1463_direct)p1463_brightness_blocked=false;
    panel_asleep=false;
    p1278_wake_cmd_ok=sleepout && !brightness_error && held && released && drained &&
        (p1278_off_mode==1 || replay) && !hakios_p1278_dpu_hold_faulted();
    p1278_replay_ok=replay && p1278_wake_cmd_ok && drained && released;
    if(!p1278_replay_ok){
        p1278_reason=4;p1277_panel_retire();p1278_reviewed=0;
        if(p1278_off_mode==2 || shallow_trial)p144_ddic_fenced=true;
    }
    /* Still recover visibly if a diagnostic/refused replay occurs.
     * It is never a qualified wake and the policy cannot repeat. */
    fresh_schedule();
    say("p1278-panel: wake mode=%u gen=%u held=%u match=%u sleepout=%u replay=%u brightness=%d drained=%u released=%u refusal=%x\n",p1278_off_mode,fresh_gen,held,valid,sleepout,p1278_replay_ok,brightness_error,drained,released,p1278_refusal);
    return p1278_replay_ok?0:EIO;
}

int hakios_s6e3ha8_power(bool on);

int
hakios_s6e3ha8_power(bool on)
{
    /* Never wait for the governor with panel_lock or a DPU hold mutex.
     * The persistent guard stays parked while the independent lease
     * is revoked and the original clock/audio rollback is witnessed. */
    if(on){
        __atomic_store_n(&p148_off_live,0,__ATOMIC_RELEASE);
        /* Serialize a park-only clock pulse before any panel/DPU access. */
        if(!hakios_p152_disp_wake())return EIO;
        if(!hakios_p148_auto_wake())return EIO;
    }
	P545_DISP_GUARD(true,EBUSY);
	static const uint8_t key1_on[] = { 0x9F, 0xA5, 0xA5 }, key1_off[] = { 0x9F, 0x5A, 0x5A };
	static const uint8_t display_off[] = { 0x28 }, sleep_in[] = { 0x10 }, sleep_out[] = { 0x11 }, display_on[] = { 0x29 };
	bool first, second;
	int level;
	uint32_t gen=0;

	if (dsim == 0 || panel_lock == NULL) return ENODEV;
	lck_mtx_lock(panel_lock);
    if(!on && p144_post_gen)p144_post_finish(3);
    /* Direct mode is selected explicitly by p1278=2 in this build.
     * The first eligible real OFF consumes the single attempt. No
     * Shallow prerequisite, no host probe, no manufactured review. */
    if(!on && p1463_direct && !p1463_attempted && !panel_sleep && !panel_asleep &&
       !fresh_ready && !p1277_panel_request && !p1277_panel_persistent &&
       !p143_review_pending && !p1277_panel_failed && !p1277_panel_wake_uncertain &&
       !p144_ddic_fenced && !p9_panel_auto && !panel_sleep_boot && !fresh_mode){
        unsigned why=0;
        if(!p1278_panel_id_ok(panel_id) || p1462_id_source!=1 || !panel_write || panel_level<0)why=1;
        else if(!p1467_direct_armed)why=9;
        else if(!p147_off_mode_for_selector(p147_selector))why=12;
        else if(mach_absolute_time()>=p1467_arm_until){
            p1467_direct_armed=false;p1467_arm_expired++;why=10;
        }
        else if(hakios_p1271463_thermal_stopped())why=2;
        else if(p1465_direct_disabled)why=7;
        else if(__atomic_load_n(&p1464_state,__ATOMIC_ACQUIRE)==0 ||
                __atomic_load_n(&p1464_state,__ATOMIC_ACQUIRE)==1)why=8;
        else if(p147_selector==P147_DEEP && p1469_restore==P1469_CAPTURED_SETBL && !p1469_restore_ready())why=11;
        else if(!hakios_p1271463_power_idle() || hakios_p1271462_present_phase()!=0 ||
                !hakios_p1271463_present_available())why=3;
        else if(__atomic_load_n(&hakios_p12711_pilot_owner,__ATOMIC_ACQUIRE)!=0 ||
                !hakios_p12711_pilot_claim(2))why=4;
        p1463_direct_reason=why;
        if(why){
            say("p1271463: direct OFF deferred reason=%u (no DCS)\n",why);
            lck_mtx_unlock(panel_lock);return ENODEV;
        }
        p1278_mode=p147_off_mode_for_selector(p147_selector);
        p1468_selected=p1468_variant;p1469_selected=p1469_restore;
        p146_profile=p147_selector==P147_DEEP?p1464_choose_profile():0;
        if(p147_selector==P147_DEEP && p1469_selected==P1469_CAPTURED_SETBL && !(p146_profile&P146_BL)){
            p1463_direct_reason=11;p1467_direct_armed=false;
            hakios_p12711_pilot_release(2);
            say("p1271469: full restore admission lost qualification; no DCS profile=%u ready=%x bl=%x\n",
                p146_profile,p146_ready,p146_base.bl_valid);
            lck_mtx_unlock(panel_lock);return ENODEV;
        }
        p1464_selected=p146_profile;
        p1467_direct_armed=false;p1467_arm_consumed++;
        __atomic_store_n(&p1463_attempted,true,__ATOMIC_RELEASE);
        __atomic_store_n(&p1277_panel_request,1,__ATOMIC_RELEASE);
        if(p147_selector!=P147_DEEP)say("p127147: shallow admitted selector=%u mode=%u id=%06x guard=%u no_sleep=1\n",p147_selector,p1278_mode,panel_id,p147_uses_guard(p1278_mode));
        else say("p1271469: direct repair admitted id=%06x variant=%u restore=%u profile=%u vendor_qualified=%u bl=%x\n",
            panel_id,p1468_selected,p1469_selected,p146_profile,p1465_vendor_qualified,p146_base.bl_valid);
    }
	/* Delay activation until an actual OFF request after panel init.
	 * No early-boot DCS writes, no fake display event. */
	if(!on && !panel_sleep && !panel_asleep && fresh_boot && fresh_call &&
	   __atomic_load_n(&p1277_panel_request,__ATOMIC_ACQUIRE) &&
	   !__atomic_load_n(&p1277_panel_failed,__ATOMIC_ACQUIRE) &&
	   !fresh_mode && !p9_panel_auto && !panel_sleep_boot && panel_write && panel_level>=0 &&
	   hakios_display_requested_on()==0){
#if __has_include(<kern/hakios_p125.h>)
	    if(!__atomic_load_n(&hakios_p12753_busy,__ATOMIC_ACQUIRE) && !hakios_p127_mode())
#endif
	    {fresh_arm_until=UINT64_MAX;panel_sleep=1;
	     __atomic_store_n(&p1277_panel_persistent,1,__ATOMIC_RELEASE);
	     __atomic_store_n(&fresh_mode,1,__ATOMIC_RELEASE);}
	}
	if(!panel_sleep){
        if(p1463_direct && p1463_attempted && p1277_panel_request){
            /* Admission was consumed but activation lost a race; no DCS. */
            p1463_direct_reason=5;p1277_panel_retire();fresh_disarm();
            hakios_p12711_pilot_release(2);
        }
        lck_mtx_unlock(panel_lock);return p1463_direct?0:ENODEV;
    }
	if(p1278_permission && p1277_panel_persistent){int error=p1278_power_locked(on);lck_mtx_unlock(panel_lock);return error;}
	/* Failed DCS wake: do not issue another sleep sequence until recovery. */
	if(!on && !panel_asleep && p1277_panel_persistent && p1277_panel_failed){lck_mtx_unlock(panel_lock);return EIO;}
	/* A failed DCS wake is not equivalent to a fully awake panel. An
	 * explicit ON may retry the compatibility sequence, never qualify it. */
	if(on && fresh_ready && !panel_asleep){lck_mtx_unlock(panel_lock);return 0;}
	if (on == !panel_asleep && !(on && p1277_panel_wake_uncertain)) {
		lck_mtx_unlock(panel_lock);
		return 0;                       /* (already so) */
	}
	if (!on && !panel_asleep && __atomic_load_n(&fresh_mode,__ATOMIC_ACQUIRE) && mach_absolute_time()>=fresh_arm_until){
		fresh_disarm();lck_mtx_unlock(panel_lock);return 0;
	}
	if(p1277_panel_persistent){
	    __atomic_store_n(&p1277_panel_sleep_verified,0,__ATOMIC_RELEASE);
	    if(on)__atomic_store_n(&p1277_panel_wake_uncertain,1,__ATOMIC_RELEASE);
	}
	if (__atomic_load_n(&fresh_mode,__ATOMIC_ACQUIRE)){
		if(++fresh_gen==0)++fresh_gen;
		gen=fresh_gen;
		__atomic_store_n(&fresh_ready,0,__ATOMIC_RELEASE);
		if(!on)fresh_dsim=rd(DSIM_CONFIG);
	}
	if (!on) {
		first = dsim_send(key1_on, sizeof(key1_on)) && dsim_send(display_off, sizeof(display_off));
		first = dsim_send(key1_off, sizeof(key1_off)) && first;
		delay(20 * 1000);               /* a frame and more at 60 Hz */
		second = dsim_send(key1_on, sizeof(key1_on)) && dsim_send(sleep_in, sizeof(sleep_in));
		second = dsim_send(key1_off, sizeof(key1_off)) && second;
		delay(100 * 1000);              /* Samsung's wait after sleep-in */
		panel_asleep = true;
		if(p1277_panel_persistent){
		    __atomic_store_n(&p1277_panel_sleep_verified,first&&second,__ATOMIC_RELEASE);
		    if(first&&second)__atomic_store_n(&p1277_panel_wake_uncertain,0,__ATOMIC_RELEASE);
		}
		if(gen){fresh_off_ok=first&&second;if(fresh_off_ok)fresh_sleep++;else{
		    fresh_fault++;if(__atomic_load_n(&p1277_panel_persistent,__ATOMIC_ACQUIRE))p1277_panel_retire();
		}}
		level = panel_level;
	} else {
		first = dsim_send(key1_on, sizeof(key1_on)) && dsim_send(sleep_out, sizeof(sleep_out));
		first = dsim_send(key1_off, sizeof(key1_off)) && first;
		delay(30 * 1000);               /* Samsung's 10 ms, and a frame more */
		panel_asleep = false;
		level = panel_level;
		second = true;
	}
	lck_mtx_unlock(panel_lock);
	if (on) {
		int brightness_error=level>=0?panel_set(level):EINVAL;
		lck_mtx_lock(panel_lock);
		if(gen){
			if(gen!=fresh_gen || hakios_display_requested_on()!=1 || panel_asleep){lck_mtx_unlock(panel_lock);return EBUSY;}
			if(fresh_off_ok && first && !brightness_error && panel_write && rd(DSIM_CONFIG)==fresh_dsim && fresh_call && !p1277_panel_failed){
				clock_interval_to_deadline(250,NSEC_PER_MSEC,&fresh_deadline);
				__atomic_store_n(&fresh_ready,gen,__ATOMIC_RELEASE);
				fresh_schedule();lck_mtx_unlock(panel_lock);return 0;
			}
			fresh_fallback++;fresh_fault++;
			if(__atomic_load_n(&p1277_panel_persistent,__ATOMIC_ACQUIRE))p1277_panel_retire();
		}
		delay(20 * 1000);
		second = dsim_send(key1_on, sizeof(key1_on)) && dsim_send(display_on, sizeof(display_on));
		second = dsim_send(key1_off, sizeof(key1_off)) && second;
		if(p1277_panel_persistent && first && second && !brightness_error)__atomic_store_n(&p1277_panel_wake_uncertain,0,__ATOMIC_RELEASE);
		if(gen && first && second && (!p1277_panel_persistent || !p1277_panel_wake_uncertain))fresh_disarm();
		if(p1277_panel_wake_uncertain)second=false;
		lck_mtx_unlock(panel_lock);
	}
	say("s6e3ha8: panel_sleep: %s: %s %s, %s %s (brightness %d; FIFOCTRL %x, INTSRC %x)\n", on ? "screen on" : "screen off",
	    on ? "sleep-out (11)" : "display off (28)", first ? "sent" : "NOT SENT", on ? "display on (29)" : "sleep-in (10)",
	    second ? "sent" : "NOT SENT", level, rd(DSIM_FIFOCTRL), rd(DSIM_INTSRC));
	return first && second ? 0 : EIO;
}

/* P9: use the ALREADY IMPLEMENTED Samsung 28/10 and 11/29 sequence,
 * instead of pretending a brightness change is panel sleep. Run-time
 * opt-in needs panel=1 initialized. Refuse mutation while the display
 * request is OFF so disabling never lights the locked screen unexpectedly.
 * On failed wake, leave the mode armed for another ON retry/rollback.
 * This is panel DCS only: NOT a DECON/DSIM clock-gating claim.
 */
static int
p9_panel_mode_sysctl(__unused struct sysctl_oid *oidp, __unused void *arg1,
    __unused int arg2, struct sysctl_req *req)
{
    int value=(int)__atomic_load_n(&p9_panel_auto,__ATOMIC_RELAXED);
    int err=sysctl_io_number(req,value,sizeof(value),&value,NULL);
    if(err || req->newptr==USER_ADDR_NULL)return err;
    if(value!=0 && value!=1)return EINVAL;
    if(value && p1278_permission)return EPERM; /* old sleep path lacks Rev8 recovery */
    P545_DISP_GUARD(true,EBUSY);
    if(__atomic_load_n(&fresh_mode,__ATOMIC_ACQUIRE))return EBUSY;
    if(!dsim || !panel_lock)return ENODEV;
    /* No asynchronous panel state transition from a kernel sysctl. The
     * normal GenericARMPE display event is the sole OFF/ON executor. */
    if(hakios_display_requested_on()!=1)return EBUSY;
    if(value==0 && panel_asleep){
        err=hakios_s6e3ha8_power(true);
        if(err)return err;
    }
    lck_mtx_lock(panel_lock);
    if(__atomic_load_n(&p1277_panel_request,__ATOMIC_ACQUIRE) || __atomic_load_n(&fresh_mode,__ATOMIC_ACQUIRE) || hakios_display_requested_on()!=1){lck_mtx_unlock(panel_lock);return EBUSY;}
    panel_sleep=value?1u:panel_sleep_boot;
    __atomic_store_n(&p9_panel_auto,(uint32_t)value,__ATOMIC_RELEASE);
    lck_mtx_unlock(panel_lock);
    say("p9-panel: mode=%d DCS_28_10_off=1 DCS_11_29_on=1 "
        "power_rails_unchanged=1 DECON_DSIM_clocks_unmodified=1\n",value);
    return 0;
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p9_panel_mode,
    CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,
    p9_panel_mode_sysctl,"I","P9 live opt-in Samsung panel sleep on display OFF (requires panel=1)");

static int
p9_panel_stats_sysctl(__unused struct sysctl_oid *oidp,__unused void *arg1,
    __unused int arg2,struct sysctl_req *req)
{
    char out[200];
    snprintf(out,sizeof(out),"mode=%u panel_sleep=%u panel_asleep=%u "
        "display_requested=%d panel_ready=%u DCS_only=1 DECON_DSIM_gated=unproven",
        (unsigned)hakios_p9_panel_auto_on(),panel_sleep,
        panel_asleep?1u:0u,hakios_display_requested_on(),
        dsim&&panel_lock?1u:0u);
    return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p9_panel_stats,
    CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,
    p9_panel_stats_sysctl,"A","P9 panel request/DCS state; does not imply DECON or power-rail OFF");

/* Only exclusive DISP owner at verified stock rate can sample DSIM.
 * No panel DCS change is mixed into the DISP experiment. */
bool hakios_p545_disp_panel_quiet(void);
bool hakios_p545_disp_panel_quiet(void){
    if(!dsim || !panel_lock || panel_sleep || panel_asleep || p9_panel_auto || fresh_mode || fresh_ready ||
       __atomic_load_n(&p1277_panel_request,__ATOMIC_ACQUIRE) || __atomic_load_n(&p1277_panel_wake_uncertain,__ATOMIC_ACQUIRE))return false;
    uint32_t f=rd(DSIM_FIFOCTRL);
    return (f&(EMPTY_PH|EMPTY_PL|EMPTY_RX|FULL_PH|FULL_PL))==(EMPTY_PH|EMPTY_PL|EMPTY_RX);
}

/* Separate runtime opt-in, not a P9 mode or rail-power change. */
static int p127545_panel_sysctl(__unused struct sysctl_oid *oidp,__unused void *arg1,__unused int arg2,struct sysctl_req *req){
    int v=(int)__atomic_load_n(&fresh_mode,__ATOMIC_ACQUIRE);
    int e=sysctl_io_number(req,v,sizeof(v),&v,NULL);
    if(e || req->newptr==USER_ADDR_NULL)return e;
    if(v!=0 && v!=1)return EINVAL;
    if(v && p1278_permission)return EPERM;
    P545_DISP_GUARD(true,EBUSY);
    if(!fresh_boot || !panel_lock || !dsim || !fresh_call)return ENODEV;
    lck_mtx_lock(panel_lock);
    if(__atomic_load_n(&p1277_panel_request,__ATOMIC_ACQUIRE) ||
       __atomic_load_n(&p1277_panel_persistent,__ATOMIC_ACQUIRE)){lck_mtx_unlock(panel_lock);return EBUSY;}
#if __has_include(<kern/hakios_p125.h>)
    if(v && (__atomic_load_n(&hakios_p12753_busy,__ATOMIC_ACQUIRE) || hakios_p127_mode())){lck_mtx_unlock(panel_lock);return EBUSY;}
#endif
    if(hakios_display_requested_on()!=1 || panel_asleep || fresh_ready || p1277_panel_wake_uncertain || p9_panel_auto || panel_sleep_boot || (v && (!panel_write || panel_level<0))){lck_mtx_unlock(panel_lock);return EBUSY;}
    if(v){
        if(fresh_mode){lck_mtx_unlock(panel_lock);return EBUSY;}
        clock_interval_to_deadline(60,NSEC_PER_SEC,&fresh_arm_until);
        panel_sleep=1;__atomic_store_n(&fresh_mode,1,__ATOMIC_RELEASE);
    }else{fresh_disarm();}
    lck_mtx_unlock(panel_lock);return 0;
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p127545_panel,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p127545_panel_sysctl,"I","Experimental fresh scanout wake, default off");
static int p127545_panel_stats_sysctl(__unused struct sysctl_oid *oidp,__unused void *arg1,__unused int arg2,struct sysctl_req *req){
    char out[192];if(!panel_lock)return ENODEV;
    lck_mtx_lock(panel_lock);
    snprintf(out,sizeof(out),"version=1 mode=%u gen=%u pending=%u sleep=%u latch29=%u fallback=%u fault=%u",fresh_mode,fresh_gen,fresh_ready,fresh_sleep,fresh_ok,fresh_fallback,fresh_fault);
    lck_mtx_unlock(panel_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p127545_panel_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p127545_panel_stats_sysctl,"A","DCS transmission and scanout evidence, not panel retention or power qualification");
/* Opt-in control: enabling requests the next normal OFF, not a DCS
 * command from sysctl. Disable only when awake and no pending frame. */
static int p1277_panel_sysctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    int v=(int)__atomic_load_n(&p1277_panel_request,__ATOMIC_ACQUIRE);
    int e=sysctl_io_number(req,v,sizeof(v),&v,NULL);
    if(e || !req->newptr)return e;
    if(v!=0 && v!=1)return EINVAL;
    if(!p1277_panel_permission || !fresh_boot || !panel_lock || !dsim || !fresh_call)return ENODEV;
    P545_DISP_GUARD(true,EBUSY);
    lck_mtx_lock(panel_lock);
    if(hakios_display_requested_on()!=1 || panel_asleep || fresh_ready || p1277_panel_wake_uncertain || p9_panel_auto || panel_sleep_boot ||
       (fresh_mode && !__atomic_load_n(&p1277_panel_persistent,__ATOMIC_ACQUIRE))){
        lck_mtx_unlock(panel_lock);return EBUSY;
    }
    if(p143_review_pending || (v && p1463_direct)){lck_mtx_unlock(panel_lock);return EBUSY;}
    if(v && p1278_permission && (!p1278_panel_id_ok(panel_id) || p144_ddic_fenced ||
       (p1278_mode==2 && (!(p1278_reviewed&1u) || !p146_profile_valid())))){lck_mtx_unlock(panel_lock);return EPERM;}
    if(v && (__atomic_load_n(&p1277_panel_failed,__ATOMIC_ACQUIRE) || !panel_write || panel_level<0)){
        lck_mtx_unlock(panel_lock);return EPERM;
    }
    if(!v && __atomic_load_n(&p1277_panel_persistent,__ATOMIC_ACQUIRE)){
        /* A failed 29 leaves uncertain panel state; require recovery. */
        if(__atomic_load_n(&p1277_panel_failed,__ATOMIC_ACQUIRE)){lck_mtx_unlock(panel_lock);return EIO;}
        fresh_disarm();
    }
    if(p1279_panel){
        if(v && !hakios_p12711_pilot_claim(2)){lck_mtx_unlock(panel_lock);return EBUSY;}
        if(!v && __atomic_load_n(&p1277_panel_failed,__ATOMIC_ACQUIRE)){lck_mtx_unlock(panel_lock);return EIO;}
    }
    __atomic_store_n(&p1277_panel_request,(uint32_t)v,__ATOMIC_RELEASE);
    if(p1279_panel && !v)hakios_p12711_pilot_release(2);
    lck_mtx_unlock(panel_lock);return 0;
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1277_panel,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1277_panel_sysctl,"I","Rev7 persistent DCS sleep with fresh-frame wake");
static int p1277_panel_stats_sysctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(!panel_lock)return ENODEV;
    lck_mtx_lock(panel_lock);
    char out[280];snprintf(out,sizeof(out),"version=1 permission=%u request=%u persistent=%u failed=%u asleep=%u pending=%u sleep=%u latch29=%u fallback=%u fault=%u sleep_verified=%u wake_uncertain=%u",
        p1277_panel_permission,p1277_panel_request,p1277_panel_persistent,p1277_panel_failed,
        panel_asleep?1u:0u,fresh_ready,fresh_sleep,fresh_ok,fresh_fallback,fresh_fault,p1277_panel_sleep_verified,p1277_panel_wake_uncertain);
    lck_mtx_unlock(panel_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1277_panel_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1277_panel_stats_sysctl,"A","Rev7 panel state, DCS/temporal witness not rail power");
static int p1278_panel_mode_sysctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    int v=(int)p1278_mode;
    int e=sysctl_io_number(req,v,sizeof(v),&v,NULL);
    if(e || !req->newptr)return e;
    if(v!=1 && v!=2)return EINVAL;
    if(!p1278_permission || !panel_lock)return ENODEV;
    lck_mtx_lock(panel_lock);
    if(p143_review_pending || p1277_panel_request || p1277_panel_persistent || panel_asleep || fresh_ready ||
       p1277_panel_wake_uncertain || p1277_panel_failed || hakios_display_requested_on()!=1 ||
       (v==2 && !(p1278_reviewed&1u))){lck_mtx_unlock(panel_lock);return EPERM;}
    p1278_mode=(uint32_t)v;p1278_diag_valid=0;
    lck_mtx_unlock(panel_lock);return 0;
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1278_panel_mode,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1278_panel_mode_sysctl,"I","Rev8 1 DCS28 only; 2 full WQHD sleep with checked decoder restore (requires visual review)");
static uint32_t p1278_review_command,p1524_host_reviews;
extern bool hakios_p1524_disp_no_attempt(void);
extern bool hakios_p1538_disp_host_ready(void);
extern bool hakios_p1538_disp_host_review(void);
extern bool hakios_p1539_disp_rearm_ready(void);
static int p1278_panel_review_sysctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    int v=(int)p1278_review_command;
    int e=sysctl_io_number(req,v,sizeof(v),&v,NULL);
    if(e || !req->newptr)return e;
    if(v!=1 && v!=2 && v!=3 && v!=4)return EINVAL;
    if(!p1278_permission || !panel_lock)return ENODEV;
    /* Host-only closure never approves a clock pilot. Check before panel_lock
     * to preserve ACPM -> panel ordering. Guarded OFF is already revoked. */
    if(v==3 && (hakios_display_requested_on()!=1 || !hakios_p1524_disp_no_attempt()))return EPERM;
    /* Explicit unattended ladder closure: only restored isolated clocks, never optical. */
    if(v==4 && (hakios_display_requested_on()!=1 || !hakios_p1538_disp_host_ready()))return EPERM;
    lck_mtx_lock(panel_lock);
    if((v==3 || v==4) && (p147_selector!=P147_GUARDED_SHALLOW || p1278_off_mode!=P147_OFF_GUARDED_SHALLOW ||
       p144_post_result!=1 || p144_post_gen || p144_visual_fail || p146_rx_fenced ||
       p147_sleep_in_attempts || p147_sleep_out_attempts || p147_decoder_attempts || p147_replay_attempts ||
       p147_dcs28!=p1278_clean_cycles || p147_dcs29!=p1278_clean_cycles ||
       p147_shallow_blocked || p1278_refusal || p1465_direct_disabled ||
       hakios_p1271462_present_phase()!=0 || hakios_p1271463_thermal_stopped())){lck_mtx_unlock(panel_lock);return EPERM;}
    if(v==2){
        if(p144_post_gen)p144_post_finish(3);
        if(p143_review_pending)p144_visual_fail++;
        p1277_panel_retire();p1278_reviewed=0;p1278_review_command=2;p1278_reason=9;p143_review_pending=false;
        if(!panel_asleep && !fresh_ready && !p1277_panel_wake_uncertain){fresh_disarm();if(p1279_panel)hakios_p12711_pilot_release(2);}
        lck_mtx_unlock(panel_lock);return 0;
    }
    /* Repeated acceptance of the exact already-reviewed clean cycle
     * is an idempotent no-op, not a new visual pass or owner release. */
    if(p1278_review_command==(uint32_t)v && !p143_review_pending && p1278_clean_cycles &&
       p1278_clean_cycles==p1278_review_cycle && p1278_off_mode>=1 && p1278_off_mode<=P147_OFF_GUARDED_SHALLOW &&
       (p1278_reviewed&(1u<<(p1278_off_mode-1u))) && hakios_display_requested_on()==1 &&
       !panel_asleep && !fresh_ready && !p1277_panel_wake_uncertain &&
       !p1277_panel_failed && !p144_ddic_fenced){
        lck_mtx_unlock(panel_lock);return 0;
    }
    if(hakios_display_requested_on()!=1 || panel_asleep || fresh_ready || p1277_panel_wake_uncertain ||
       p1277_panel_failed || !p143_review_pending || !p1278_replay_ok || p1278_reason ||
       p1278_clean_cycles==p1278_review_cycle || !p1278_off_mode || (p1278_off_mode==2 && p144_post_result!=1) || (p147_is_shallow(p1278_off_mode) && p144_post_result!=1) ||
       (p1278_off_mode==2 && p146_applied!=p146_profile) || p144_ddic_fenced){
        lck_mtx_unlock(panel_lock);return EPERM;
    }
    p1278_review_cycle=p1278_clean_cycles;p1278_reviewed|=1u<<(p1278_off_mode-1u);p1278_review_command=(uint32_t)v;
    if(v==3 || v==4)p1524_host_reviews++;else p144_visual_pass++;
    p143_review_pending=false;if(p1279_panel)hakios_p12711_pilot_release(2);
    lck_mtx_unlock(panel_lock);
    /* Actual kernel visual approval, outside panel_lock. */
    if(v==1){hakios_p152_disp_review();return 0;}
    if(v==4 && !hakios_p1538_disp_host_review())return EIO;
    return 0;
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1278_panel_review,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1278_panel_review_sysctl,"I","1 optical accept, 2 reject, 3 guarded host-only closure (no DISP attempt), 4 restored isolated DISP host-only closure");
static int p1278_panel_stats_sysctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(!panel_lock)return ENODEV;
    lck_mtx_lock(panel_lock);
    char out[480];
    snprintf(out,sizeof(out),"version=1 permission=%u mode=%u off_mode=%u off_verified=%u off_count=%u replays=%u clean=%u reviewed=%u reason=%u first=%u done=%u diag=%u raw=%02x/%02x/%02x/%02x id=%06x pending=%u failed=%u refusal=%u drain=%u irq_raw=%08x",
        p1278_permission,p1278_mode,p1278_off_mode,p1278_off_verified,p1278_off_count,p1278_replays,p1278_clean_cycles,p1278_reviewed,p1278_reason,p1278_first_frame,p1278_done_frame,p1278_diag_valid,p1278_diag_raw[0],p1278_diag_raw[1],p1278_diag_raw[2],p1278_diag_raw[3],panel_id,fresh_ready,p1277_panel_failed,p1278_refusal,p1278_drain_samples,p1278_frame_irq_raw);
    lck_mtx_unlock(panel_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1278_panel_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1278_panel_stats_sysctl,"A","Rev8 physical display recovery witnesses, visual review and input power are separate");
static int p127143_panel_stats(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(!panel_lock)return ENODEV;
    char out[256];lck_mtx_lock(panel_lock);
    snprintf(out,sizeof(out),"version=1 review_pending=%u blocked29=%u timeout=%u sleepout_at=%llu release_at=%llu clean=%u reviewed=%u scope=host_not_gram",
        p143_review_pending,p143_wake_blocked,p143_wake_timeout,(unsigned long long)p143_sleepout_at,
        (unsigned long long)p143_release_at,p1278_clean_cycles,p1278_reviewed);
    lck_mtx_unlock(panel_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p127143_panel_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p127143_panel_stats,"A","Rev14.3 single-cycle panel wake review fence");
static int p127144_panel_stats(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(!panel_lock)return ENODEV;
    char out[480];lck_mtx_lock(panel_lock);
    snprintf(out,sizeof(out),"version=1 host_clean=%u visual_pass=%u visual_fail=%u pending=%u fenced=%u sync=%x sync_failed=%x ffc_blocked=%u ffc_pre=%u stable=%x enable=%x pll=%x/%x/%x/%x/%x shadow_refused=%u post_gen=%u post_active=%u post_result=%u post_submit=%u post_done=%u display29_at=%llu post_release_at=%llu",
        p1278_clean_cycles,p144_visual_pass,p144_visual_fail,p143_review_pending,p144_ddic_fenced,p144_sync_mask,p144_sync_failed,p144_ffc_blocked,p144_ffc_pre,p144_pll_stable,p144_pll_enable,
        p144_pll[0],p144_pll[1],p144_pll[2],p144_pll[3],p144_pll[4],p144_shadow_refused,p145_post_last_gen,p144_post_gen,p144_post_result,p144_post_submit,p144_post_done,
        (unsigned long long)p144_display29_at,(unsigned long long)p144_post_release_at);
    lck_mtx_unlock(panel_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p127144_panel_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p127144_panel_stats,"A","Rev14.4 host and visual review plus post29 normal frame witness");
static bool p146_awake_idle(void){
    return p1279_panel && p1278_panel_id_ok(panel_id) && panel_write && panel_level>=0 &&
        !panel_asleep && !fresh_ready && !fresh_mode && !p1277_panel_request && !p1277_panel_persistent &&
        !p1277_panel_failed && !p1277_panel_wake_uncertain && !p144_ddic_fenced &&
        hakios_display_requested_on()==1
#if __has_include(<kern/hakios_p125.h>)
        && !__atomic_load_n(&hakios_p12753_busy,__ATOMIC_ACQUIRE) && !hakios_p127_mode()
#endif
        ;
}
/* One automatic awake capture, no manual probe/thermal benchmark.
 * Admission retries are read-only and bounded; once any BTA starts
 * there is never another automatic capture in this boot. */
static void p1464_capture_locked(void){
    struct p1278_dpu_state d={0};struct p1278_link_state l={0};
    uint8_t id[3];unsigned reason=0;bool gate=false,keys=false;
    p146_probe_seq++;p146_probe_scope=P146_FFC|P146_CA|(p1469_restore?P146_BL:0);
    p146_baseline_attempt=true;p146_ready=0;p146_base_level=-1;
    p1465_vendor_qualified=false;p1465_cleanup_ok=false;p1465_stage=1;
    p146_base=(struct p146_ddic){0};
    gate=hakios_p1271462_prepare_awake();
    if(!gate || hakios_display_requested_on()!=1){reason=1;goto done;}
    p1465_stage=2;
    if(!hakios_p1278_dpu_hold_begin()){reason=1;goto done;}
    p1465_stage=3;
    p1278_link_capture(&l);
    if(!hakios_p1278_dpu_capture(&d) || p1278_admission(true,&l,&d) ||
       !p1278_drain_held(d.frame)){reason=2;goto release;}
    p1464_frame=d.frame;p1464_window=true;p1465_stage=4;
    p146_probe_until=deadline_us(p1469_restore?2500000:500000);
    bool clk=p144_dphy && p144_clock_witness();
    uint32_t pll[5];for(unsigned i=0;i<5;i++)pll[i]=p144_pll[i];
    if(!p1464_pair(REG_ID,id,3,false)){reason=3;goto release;}
    p1465_stage=5;
    if((((uint32_t)id[0]<<16)|((uint32_t)id[1]<<8)|id[2])!=panel_id){
        p1464_id_conflict=true;reason=3;goto release;
    }
    p146_base.valid|=1u<<8;
    if(!p1464_continue()){reason=8;goto release;}
    keys=panel_keys(true);
    if(!keys){reason=4;goto close_keys;}
    p1465_stage=6;
    /* C5 first, then CA/B1. Unsupported clean ACK does not by itself
     * poison other reads. No additional read after a transport fence. */
    if(p1464_pair(0xc5,p146_base.ffc,5,true))p146_base.valid|=1u<<7;
    if(!p1464_transport_bad && p1464_pair(REG_GAMMA,p146_base.ca,HA8_CA,true) &&
       p146_ca_valid(p146_base.ca))p146_base.valid|=1u<<5;
    if(!p1464_transport_bad && p1464_pair(REG_AOR,p146_base.aor,2,true))p146_base.valid|=1u<<6;
    if(!p1464_transport_bad && p1469_restore==P1469_CAPTURED_SETBL){
        if(p1464_pair_at(0xb5,p146_base.b5,3,0))p146_base.bl_valid|=P1469_BL_B5;
        if(!p1464_transport_bad && p1464_pair_at(0xb5,&p146_base.elvss_t,1,22))p146_base.bl_valid|=P1469_BL_ELVSS_T;
        if(!p1464_transport_bad && p1464_pair_at(0xf4,p146_base.f4,2,0))p146_base.bl_valid|=P1469_BL_F4;
        if(!p1464_transport_bad && p1464_pair_at(0xb4,p146_base.b4,6,0))p146_base.bl_valid|=P1469_BL_B4;
        if(!p1464_transport_bad && p1464_pair_at(0xb4,&p146_base.acl_dim,1,0x0f))p146_base.bl_valid|=P1469_BL_ACL_DIM;
        if(!p1464_transport_bad && p1464_pair_at(0x55,&p146_base.acl_on,1,0))p146_base.bl_valid|=P1469_BL_ACL_ON;
        if(!p1464_transport_bad && p1464_pair_at(0xb8,p146_base.irc,17,18))p146_base.bl_valid|=P1469_BL_IRC;
        if(!p1464_transport_bad && p1464_pair_at(0xb8,&p146_base.irc_on,1,0))p146_base.bl_valid|=P1469_BL_IRC_ON;
        if(!p1464_transport_bad && p1464_pair_at(0xb1,p146_base.poc1,10,0x06))p146_base.bl_valid|=P1469_BL_POC1;
        if(!p1464_transport_bad && p1464_pair_at(0xb8,p146_base.poc2,2,0x53))p146_base.bl_valid|=P1469_BL_POC2;
    }
close_keys:
    /* Even a clean read fence requires closing the keys and resetting
     * GPARA. No write if the transport/ownership is actually uncertain. */
    if(p1464_transport_bad || !p1464_boundary() ||
       !dsim_packet(0x15u|(0xb0u<<8),NULL,0) || !panel_keys(false) ||
       !p1278_drain_held(d.frame)){
        p1464_transport_bad=true;reason=4;goto release;
    }
    if(!keys)goto release;
    bool live_clk=p144_clock_witness();
    if(!p146_rx_fenced && clk && live_clk && (p146_base.valid&(1u<<7)) &&
       p146_ffc_bytes(p146_base.ffc) &&
       p146_live_ffc_ok(p144_pll_stable,p144_pll_enable,p144_pll,pll,true) &&
       p146_live_ffc_ok(p146_boot_stable,p146_boot_enable,p146_boot_pll,pll,true)){
        for(unsigned i=0;i<5;i++)p146_pre_pll[i]=pll[i];
        p146_ready|=P146_FFC;
    }
    if(!p146_rx_fenced && !gamma_ready && panel_level>=0 &&
       (p146_base.valid&0x60u)==0x60u &&
       (((unsigned)p146_base.aor[0]<<8)|p146_base.aor[1])==p146_aor_for_level(panel_level)){
        for(unsigned i=0;i<HA8_CA;i++)p146_restore_gamma[i]=p146_base.ca[i];
        p146_base_level=panel_level;p146_ready|=P146_CA;
    }
    p1469_capture_ok=!p146_rx_fenced && p146_base.bl_valid==P1469_BL_ALL &&
        (p146_ready&(P146_FFC|P146_CA))==(P146_FFC|P146_CA) &&
        p146_base_level==panel_level;
    if(p1469_capture_ok)p146_ready|=P146_BL;
    if(p1469_restore==P1469_CAPTURED_SETBL)
        say("p1271469-capture: bl_valid=%x all=%x ready=%x level=%d b5=%02x/%02x/%02x f4=%02x/%02x acl=%02x irc_on=%02x poc2=%02x/%02x\n",
            p146_base.bl_valid,P1469_BL_ALL,p146_ready,p146_base_level,
            p146_base.b5[0],p146_base.b5[1],p146_base.b5[2],p146_base.f4[0],p146_base.f4[1],
            p146_base.acl_on,p146_base.irc_on,p146_base.poc2[0],p146_base.poc2[1]);
    if(p146_rx_fenced)reason=5;
    else if(!p1464_continue())reason=8;
release:
    if(p1464_window && !p1464_transport_bad &&
       (!p1464_boundary() || !p1278_drain_held(d.frame)))p1464_transport_bad=true;
    p1464_window=false;
done:
    /* This was an awake optional read: regardless of RX outcome, unwind
     * its temporary DPU/presenter ownership instead of parking the Deep
     * Sleep guard. RX fencing may reject future BTA but must not freeze
     * scanout, brightness, or normal power requests. */
    p1465_stage=7;
    p1465_cleanup_ok=!gate || hakios_p1271465_awake_abort();
    if(!p1465_cleanup_ok){p1464_transport_bad=true;if(!reason)reason=7;}
    if(p1464_transport_bad){
        p146_rx_fenced=true;p146_ready=0;p1465_direct_disabled=true;
    }
    if(reason || p1464_id_conflict || hakios_display_requested_on()!=1)p146_ready=0;
    p1465_vendor_qualified=p1465_cleanup_ok && !p1464_transport_bad &&
        !p1464_id_conflict && !p146_rx_fenced;
    p146_probe_reason=p1464_reason=reason;p1465_stage=8;
    __atomic_store_n(&p1464_state,p1464_transport_bad?4u:2u,__ATOMIC_RELEASE);
    say("p1271465-probe: reason=%u ready=%x valid=%x candidates=%u pairs=%u mismatch=%u conflict=%u unsafe=%u cleanup=%u qualified=%u disabled=%u level=%d\n",
        reason,p146_ready,p146_base.valid,p1464_candidates,p1464_pairs,p1464_mismatches,p1464_id_conflict,p1464_transport_bad,p1465_cleanup_ok,p1465_vendor_qualified,p1465_direct_disabled,p146_base_level);
}
static void p1464_capture_worker(thread_call_param_t a __unused,thread_call_param_t b __unused){
    /* Rev14.6.5: explicit one-shot only. Never poll the Home Screen in
     * the background and never let optional BTA block the main profile12
     * repair path. */
    __atomic_store_n(&p1464_queued,0,__ATOMIC_RELEASE);
    P545_DISP_GUARD_VOID(true);
    lck_mtx_lock(panel_lock);
    if(!p1463_direct || p1463_attempted || p1465_direct_disabled ||
       __atomic_load_n(&p1464_state,__ATOMIC_ACQUIRE)!=0){
        lck_mtx_unlock(panel_lock);return;
    }
    bool claimed=false;
    if(p146_awake_idle() && !p146_rx_fenced && !hakios_p1271463_thermal_stopped() &&
       hakios_p1271463_present_available() && hakios_p1271463_power_idle() &&
       (claimed=hakios_p12711_pilot_claim(2))){
        __atomic_store_n(&p1464_state,1,__ATOMIC_RELEASE);
        p1464_capture_locked();
        if(claimed)hakios_p12711_pilot_release(2);
        lck_mtx_unlock(panel_lock);return;
    }
    p1464_reason=13;p1465_stage=0;
    __atomic_store_n(&p1464_state,3,__ATOMIC_RELEASE);
    lck_mtx_unlock(panel_lock);
}
static void p1464_kick(void){
    thread_call_t call=__atomic_load_n(&p1464_capture_call,__ATOMIC_ACQUIRE);
    if(!call || __atomic_load_n(&p1464_state,__ATOMIC_ACQUIRE)!=0)return;
    uint32_t empty=0;
    if(!__atomic_compare_exchange_n(&p1464_queued,&empty,1,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))return;
    uint64_t t;clock_interval_to_deadline(10,NSEC_PER_MSEC,&t);
    thread_call_enter_delayed(call,t);
}
/* Retained ABI for the XNU/DPU hint. Rev14.6.5 deliberately does not
 * start vendor BTA from presentation or brightness activity. */
void hakios_p1271464_present_hint(void);
void hakios_p1271464_present_hint(void){}

/* Rev14.6.8 DDIC wake selector. It is deliberately runtime-only and may
 * only change before the explicit arm/one-shot attempt.
 * 0 stock post-11 half + SHORT (default)
 * 1 legacy post-11 COMP0/COMP1/PPS reprime + SHORT
 * 2 stock post-11 half without SHORT. */
static int p1468_variant_sysctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    int v=(int)p1468_variant,e=sysctl_io_number(req,v,sizeof(v),&v,NULL);
    if(e || !req->newptr)return e;
    if(v<P1468_STOCK_SHORT || v>P1468_STOCK_LONG2)return EINVAL;
    if(!panel_lock || !dsim || !p1463_direct)return ENODEV;
    P545_DISP_GUARD(true,EBUSY);
    lck_mtx_lock(panel_lock);
    if(p1467_direct_armed || p1463_attempted || !p146_awake_idle() ||
       p143_review_pending || panel_asleep || fresh_ready ||
       __atomic_load_n(&p1277_panel_request,__ATOMIC_ACQUIRE) ||
       __atomic_load_n(&p1277_panel_persistent,__ATOMIC_ACQUIRE) ||
       __atomic_load_n(&hakios_p12711_pilot_owner,__ATOMIC_ACQUIRE)!=0){
        lck_mtx_unlock(panel_lock);return EBUSY;
    }
    if(p1468_variant!=(uint32_t)v)p1468_variant_changes++;
    p1468_variant=(uint32_t)v;p1468_selected=p1468_variant;
    say("p1271468-variant: selected=%u changes=%u\n",p1468_variant,p1468_variant_changes);
    lck_mtx_unlock(panel_lock);return 0;
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1271468_variant,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1468_variant_sysctl,"I","Rev14.6.8 DDIC wake variant: 0 stock-short, 1 legacy-reprime-short, 2 stock-no-short");

/* Rev14.6.9 full live SET_BL restore selector. Default 1 is the new
 * experiment. Mode0 retains Rev14.6.8. Selection is frozen before any
 * vendor probe so a capture can never be reinterpreted under another mode. */
static int p1469_restore_sysctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    int v=(int)p1469_restore,e=sysctl_io_number(req,v,sizeof(v),&v,NULL);
    if(e || !req->newptr)return e;
    if(v<P1469_BASELINE || v>P1469_CAPTURED_SETBL)return EINVAL;
    if(!panel_lock || !dsim || !p1463_direct)return ENODEV;
    P545_DISP_GUARD(true,EBUSY);
    lck_mtx_lock(panel_lock);
    if(p1467_direct_armed || p1463_attempted || p146_probe_seq ||
       __atomic_load_n(&p1464_state,__ATOMIC_ACQUIRE)==0 ||
       __atomic_load_n(&p1464_state,__ATOMIC_ACQUIRE)==1 ||
       !p146_awake_idle() || p143_review_pending || panel_asleep || fresh_ready){
        lck_mtx_unlock(panel_lock);return EBUSY;
    }
    if(p1469_restore!=(uint32_t)v)p1469_changes++;
    p1469_restore=(uint32_t)v;p1469_selected=p1469_restore;
    say("p1271469-restore: selected=%u changes=%u\n",p1469_restore,p1469_changes);
    lck_mtx_unlock(panel_lock);return 0;
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1271469_restore,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1469_restore_sysctl,"I","Rev14.6.9 restore: 0 Rev1468 baseline, 1 captured full Samsung PANEL_SET_BL");

static bool p1469_restore_ready(void){
    if(p1469_restore==P1469_BASELINE)return true;
    if(!p1465_vendor_qualified || p146_rx_fenced || p1464_transport_bad ||
       p146_base.bl_valid!=P1469_BL_ALL || panel_level!=p146_base_level ||
       (p146_ready&(P146_FFC|P146_CA|P146_BL))!=(P146_FFC|P146_CA|P146_BL) ||
       !p144_dphy || !p144_clock_witness())return false;
    return p146_live_ffc_ok(p144_pll_stable,p144_pll_enable,p144_pll,p146_pre_pll,true);
}

/* Rev14.7 controls are explicit, never boot arguments. A mode cannot
 * be changed after arm or consumption; mode 3+ is intentionally unsupported
 * until the board/link/rail lifecycle has hardware qualification. */
static int p147_mode_sysctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    int v=(int)p147_selector,e=sysctl_io_number(req,v,sizeof(v),&v,NULL);
    if(e || !req->newptr)return e;
    if(v<0)return EINVAL;
    if(v>P147_GUARDED_SHALLOW)return ENOTSUP;
    if(!panel_lock || !dsim || !p1463_direct)return ENODEV;
    P545_DISP_GUARD(true,EBUSY);
    lck_mtx_lock(panel_lock);
    if(p1467_direct_armed || p1463_attempted || !p146_awake_idle() ||
       p143_review_pending || __atomic_load_n(&p1464_state,__ATOMIC_ACQUIRE)==1 ||
       __atomic_load_n(&hakios_p12711_pilot_owner,__ATOMIC_ACQUIRE)!=0){
        lck_mtx_unlock(panel_lock);return EBUSY;
    }
    if(v!=P147_DEEP && (p146_probe_seq || __atomic_load_n(&p1464_state,__ATOMIC_ACQUIRE)!=3)){
        lck_mtx_unlock(panel_lock);return EBUSY;
    }
    if(p148_rearms && v!=P147_GUARDED_SHALLOW){lck_mtx_unlock(panel_lock);return EPERM;}
    p147_selector=(uint32_t)v;
    say("p127147: selected=%u (0 Deep, 1 shallow, 2 guarded shallow)\n",p147_selector);
    lck_mtx_unlock(panel_lock);return 0;
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p127147_mode,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p147_mode_sysctl,"I","Rev14.7 runtime one-shot selector; hardware lifecycle modes unsupported");

/* P127147.4/5: exact starlte EUR rev26 DTS and Exynos9810 CAL source.
 * GPA3-4 is lcd-reset; GPG2-2 is disp-det (not GPA3-2 PCIe wake).
 * S2DOS05 is on dedicated I2C_CMGP02, GPM12/13 function3.
 * Only GPIO/CMU snapshots here; no MMIO write, controller access, pinmux
 * change, PMIC transaction, clock forcing or rail/reset assertion.
 * Raw clocks are NOT proof of bus ownership or physical rail voltage. */
static vm_offset_t p147_gpio_alive,p147_gpio_peric0,p147_gpio_cmgp,p147_cmu_cmgp;
static uint32_t p147_board_seq,p147_board_valid,p147_board_words[19];
static uint32_t p147_read_word(vm_offset_t base,unsigned off){
    return *(volatile uint32_t *)(base+off);
}
static void p147_read_bank(vm_offset_t base,unsigned bank,uint32_t *out){
    for(unsigned i=0;i<3;i++)out[i]=p147_read_word(base,bank+4*i);
}
static int p147_board_probe_sysctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    int v=0,e=sysctl_io_number(req,v,sizeof(v),&v,NULL);
    if(e || !req->newptr)return e;
    if(v!=1)return EINVAL;
    if(!panel_lock || !dsim || !p1279_panel || strcmp(HAKIOS_DEVICE,"starlte"))return ENODEV;
    P545_DISP_GUARD(true,EBUSY);
    lck_mtx_lock(panel_lock);
    if(!p146_awake_idle() || p1467_direct_armed || p143_review_pending ||
       hakios_p1271463_thermal_stopped() ||
       __atomic_load_n(&hakios_p12711_pilot_owner,__ATOMIC_ACQUIRE)!=0){
        lck_mtx_unlock(panel_lock);return EBUSY;
    }
    p147_board_seq++;p147_board_valid=0;bzero(p147_board_words,sizeof(p147_board_words));
    if(!p147_gpio_alive)p147_gpio_alive=ml_io_map(EXYNOS_GPIO_ALIVE_PA,0x1000);
    if(!p147_gpio_peric0)p147_gpio_peric0=ml_io_map(EXYNOS_GPIO_PERIC0_PA,0x1000);
    if(!p147_gpio_cmgp)p147_gpio_cmgp=ml_io_map(0x14220000ULL,0x1000);
    if(!p147_cmu_cmgp)p147_cmu_cmgp=ml_io_map(EXYNOS_CMU_CMGP_PA,0x4000);
    if(p147_gpio_alive){p147_read_bank(p147_gpio_alive,0x80,&p147_board_words[0]);p147_board_valid|=1;}
    if(p147_gpio_peric0){p147_read_bank(p147_gpio_peric0,0xc0,&p147_board_words[3]);p147_board_valid|=2;}
    if(p147_gpio_cmgp){
        p147_read_bank(p147_gpio_cmgp,0x140,&p147_board_words[6]);
        p147_read_bank(p147_gpio_cmgp,0x160,&p147_board_words[9]);p147_board_valid|=4;
    }
    if(p147_cmu_cmgp){
        static const uint16_t offsets[]={0x1008,0x1804,0x2004,0x203c,0x2040,0x205c,0x3020};
        for(unsigned i=0;i<7;i++)p147_board_words[12+i]=p147_read_word(p147_cmu_cmgp,offsets[i]);
        p147_board_valid|=8;
    }
    say("p127147-board: seq=%u valid=%x reset=%x/%u det=%x/%u scl=%x/%u sda=%x/%u ownership=0 pmic_read=0 reset_write=0 rail_write=0\n",
        p147_board_seq,p147_board_valid,(p147_board_words[0]>>16)&15u,(p147_board_words[1]>>4)&1u,
        (p147_board_words[3]>>8)&15u,(p147_board_words[4]>>2)&1u,
        p147_board_words[6]&15u,p147_board_words[7]&1u,p147_board_words[9]&15u,p147_board_words[10]&1u);
    lck_mtx_unlock(panel_lock);return 0;
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p127147_board_probe,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p147_board_probe_sysctl,"I","Rev14.7 explicit passive GPIO and CMGP clock snapshot");
static int p147_board_stats_sysctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(!panel_lock)return ENODEV;
    char out[448];lck_mtx_lock(panel_lock);
    snprintf(out,sizeof(out),"version=1 seq=%u valid=%x gpa3=%x/%x/%x gpg2=%x/%x/%x gpm12=%x/%x/%x gpm13=%x/%x/%x mux=%x div=%x gates=%x/%x/%x/%x qch=%x ownership=0 pmic_read=0 reset_write=0 rail_write=0",
        p147_board_seq,p147_board_valid,p147_board_words[0],p147_board_words[1],p147_board_words[2],
        p147_board_words[3],p147_board_words[4],p147_board_words[5],p147_board_words[6],p147_board_words[7],p147_board_words[8],
        p147_board_words[9],p147_board_words[10],p147_board_words[11],p147_board_words[12],p147_board_words[13],
        p147_board_words[14],p147_board_words[15],p147_board_words[16],p147_board_words[17],p147_board_words[18]);
    lck_mtx_unlock(panel_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p127147_board_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p147_board_stats_sysctl,"A","Rev14.7 cached board snapshot; no regulator/ownership qualification");

/* Passive host geometry snapshot for external solid-colour/photo tests.
 * Do not synthesize a scanout buffer or write DSC/DPU registers. */
static int p147_scanout_probe_sysctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    int v=0,e=sysctl_io_number(req,v,sizeof(v),&v,NULL);
    if(e || !req->newptr)return e;
    if(v!=1)return EINVAL;
    if(!panel_lock || !dsim || !p1279_panel)return ENODEV;
    P545_DISP_GUARD(true,EBUSY);
    lck_mtx_lock(panel_lock);
    if(panel_asleep || fresh_ready || p1277_panel_wake_uncertain || p144_ddic_fenced ||
       hakios_display_requested_on()!=1 || hakios_p1271462_present_phase()!=0 ||
       hakios_p1271463_thermal_stopped()){
        lck_mtx_unlock(panel_lock);return EBUSY;
    }
    struct p1278_dpu_state d;struct p1278_link_state l;
    p1278_link_capture(&l);
    bool ok=hakios_p1278_dpu_capture(&d);
    if(ok){
        p1278_snapshot("rev147-scanout",&l,&d);
        say("p127147-scanout: wqhd=%u frame=%u slice01=%x slice23=%x host_only=1\n",
            p1278_dpu_wqhd(&d),d.frame,l.slice01,l.slice23);
    }
    lck_mtx_unlock(panel_lock);return ok?0:EBUSY;
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p127147_scanout_probe,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p147_scanout_probe_sysctl,"I","Rev14.7 passive DPU/DSC/DSIM geometry snapshot");

static int p147_stats_sysctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(!panel_lock)return ENODEV;
    char out[640];lck_mtx_lock(panel_lock);
    snprintf(out,sizeof(out),"version=1 selector=%u mode=%u guard=%u attempted=%u armed=%u dcs28=%u dcs29=%u sleep_in_attempts=%u sleep_out_attempts=%u decoder_attempts=%u replay_attempts=%u off_ms=%llu sleep_verified=%u off_verified=%u phase=%u profile=%u applied=%u brightness_updates=%u brightness_blocked=%u clean=%u post_result=%u visual_pass=%u visual_fail=%u review_pending=%u fenced=%u hardware_modes=0",
        p147_selector,p1278_off_mode,p147_uses_guard(p1278_off_mode),p1463_attempted,p1467_direct_armed,
        p147_dcs28,p147_dcs29,p147_sleep_in_attempts,p147_sleep_out_attempts,p147_decoder_attempts,p147_replay_attempts,
        (unsigned long long)p147_off_ms,p1277_panel_sleep_verified,p1278_off_verified,p1279_panel?hakios_p1271462_present_phase():0,
        p146_profile,p146_applied,p147_brightness_updates,p147_shallow_blocked,p1278_clean_cycles,p144_post_result,
        p144_visual_pass,p144_visual_fail,p143_review_pending,p144_ddic_fenced);
    lck_mtx_unlock(panel_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p127147_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p147_stats_sysctl,"A","Rev14.7 one-shot panel trial and visual evidence");

/* Rev14.8 explicit rearm of a completely reviewed guarded cycle.
 * Keep all cumulative counters and original one-shot arm semantics.
 * No rearm after a visual refusal, missing post29, thermal stop or fault.
 * The next OFF still goes through the original 30s arm and admission. */
static bool p1539_review_closed(unsigned command){return command==1 || command==3 || command==4;}
static int p148_rearm_sysctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    int v=0,e=sysctl_io_number(req,v,sizeof(v),&v,NULL);
    if(e || !req->newptr)return e;
    if(v!=1)return EINVAL;
    if(!panel_lock || !dsim || !p1463_direct)return ENODEV;
    P545_DISP_GUARD(true,EBUSY);
    if(!hakios_p1539_disp_rearm_ready())return EBUSY;
    lck_mtx_lock(panel_lock);
    if(p147_selector!=P147_GUARDED_SHALLOW || !p1463_attempted || p1467_direct_armed ||
       p1278_off_mode!=P147_OFF_GUARDED_SHALLOW || !p146_awake_idle() ||
       p143_review_pending || p144_post_gen || p144_post_result!=1 ||
       !p1539_review_closed(p1278_review_command) || p1278_review_cycle!=p1278_clean_cycles ||
       !p1278_clean_cycles || p1278_clean_cycles!=p1278_off_count ||
       p144_visual_pass+p1524_host_reviews!=p1278_clean_cycles || p144_visual_fail ||
       p147_dcs28!=p1278_clean_cycles || p147_dcs29!=p1278_clean_cycles ||
       p147_sleep_in_attempts || p147_sleep_out_attempts || p147_decoder_attempts ||
       p147_replay_attempts || p147_shallow_blocked || p1278_reason || p1278_refusal ||
       p1465_direct_disabled || p146_rx_fenced ||
       hakios_p1271463_thermal_stopped() || hakios_p1271462_present_phase()!=0 ||
       !hakios_p1271463_present_available() || !hakios_p1271463_power_idle() ||
       __atomic_load_n(&hakios_p12711_pilot_owner,__ATOMIC_ACQUIRE)!=0 ||
       p148_rearms>=63){
        lck_mtx_unlock(panel_lock);return EPERM;
    }
    p148_rearms++;
    /* Clear only consumed admission; generations, visual proof and
     * command/guard counters are not reset. A fault remains sticky. */
    __atomic_store_n(&p1463_attempted,false,__ATOMIC_RELEASE);
    say("p127148-rearm: count=%u reviewed=%u (explicit arm still required)\n",p148_rearms,p1278_review_cycle);
    lck_mtx_unlock(panel_lock);return 0;
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p127148_rearm,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p148_rearm_sysctl,"I","Rearm reviewed Guarded Shallow only, max64 cycles per boot");
static int p148_panel_stats_sysctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(!panel_lock)return ENODEV;
    char out[256];lck_mtx_lock(panel_lock);
    snprintf(out,sizeof(out),"version=1 rearms=%u cycles=%u reviewed=%u attempted=%u armed=%u fenced=%u pending=%u host_reviews=%u",
        p148_rearms,p1278_clean_cycles,p1278_review_cycle,p1463_attempted,p1467_direct_armed,p144_ddic_fenced,p143_review_pending,p1524_host_reviews);
    lck_mtx_unlock(panel_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p127148_panel_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p148_panel_stats_sysctl,"A","Cumulative Guarded Shallow rearm witness");

/* Rev14.6.7: direct Deep recovery is no longer eligible merely because
 * p1278=2 was present at boot. The user must arm one attempt while the
 * display is already awake/interactive. The arm expires after 30 s so a
 * later unrelated system blank cannot consume it. */
static int p1467_arm_sysctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    int v=0,e=sysctl_io_number(req,v,sizeof(v),&v,NULL);
    if(e || !req->newptr)return e;
    if(v!=0 && v!=1)return EINVAL;
    if(!panel_lock || !dsim || !p1463_direct)return ENODEV;
    P545_DISP_GUARD(true,EBUSY);
    lck_mtx_lock(panel_lock);
    if(v==0){
        p1467_direct_armed=false;p1467_arm_until=0;
        lck_mtx_unlock(panel_lock);return 0;
    }
    if(p1463_attempted || p1465_direct_disabled || !p146_awake_idle() ||
       hakios_p1271463_thermal_stopped() || !hakios_p1271463_present_available() ||
       hakios_p1271462_present_phase()!=0 || (p147_selector==P147_DEEP && !p1469_restore_ready()) ||
       __atomic_load_n(&hakios_p12711_pilot_owner,__ATOMIC_ACQUIRE)!=0 ||
       __atomic_load_n(&p1464_state,__ATOMIC_ACQUIRE)==0 ||
       __atomic_load_n(&p1464_state,__ATOMIC_ACQUIRE)==1){
        p1467_arm_rejected++;
        lck_mtx_unlock(panel_lock);return EBUSY;
    }
    p1467_direct_armed=true;p1467_arm_seq++;
    clock_interval_to_deadline(30000,NSEC_PER_MSEC,&p1467_arm_until);
    p1463_direct_reason=0;
    say("p1271467-arm: seq=%u armed=1 variant=%u restore=%u ready=%x expires_at=%llu\n",p1467_arm_seq,p1468_variant,p1469_restore,p146_ready,(unsigned long long)p1467_arm_until);
    lck_mtx_unlock(panel_lock);return 0;
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1271467_arm,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1467_arm_sysctl,"I","Rev14.6.7 explicit 30-second one-shot arm for direct Deep OFF");

/* Explicit optional vendor qualification. This never participates in
 * the default p1278=2 path. One request per boot, before direct OFF. */
static int p1465_vendor_probe_sysctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    int v=0,e=sysctl_io_number(req,v,sizeof(v),&v,NULL);
    if(e || !req->newptr)return e;
    if(v!=1)return EINVAL;
    if(!panel_lock || !dsim || !p1463_direct || !p1464_capture_call)return ENODEV;
    P545_DISP_GUARD(true,EBUSY);
    lck_mtx_lock(panel_lock);
    if(p147_selector!=P147_DEEP || p1467_direct_armed || p1463_attempted || p1465_direct_disabled || p146_rx_fenced ||
       p146_probe_seq || __atomic_load_n(&p1464_state,__ATOMIC_ACQUIRE)!=3 ||
       !p146_awake_idle() || hakios_p1271463_thermal_stopped() ||
       !hakios_p1271463_present_available() || !hakios_p1271463_power_idle() ||
       __atomic_load_n(&hakios_p12711_pilot_owner,__ATOMIC_ACQUIRE)!=0){
        lck_mtx_unlock(panel_lock);return EBUSY;
    }
    p1465_probe_requests++;p1464_reason=0;p1465_stage=0;
    __atomic_store_n(&p1464_state,0,__ATOMIC_RELEASE);
    lck_mtx_unlock(panel_lock);
    p1464_kick();
    return 0;
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1271465_vendor_probe,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1465_vendor_probe_sysctl,"I","Explicit awake C5/CA/B1 qualification; Rev14.6.9 restore1 also captures full live PANEL_SET_BL state");

/* No-DDIC A/B primitive. It is safe even after vendor qualification was
 * disabled because it never touches RXFIFO, packet headers or panel keys. */
static int p1466_resync_sysctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    int v=0,e=sysctl_io_number(req,v,sizeof(v),&v,NULL);
    if(e || !req->newptr)return e;
    if(v!=1)return EINVAL;
    if(!panel_lock || !dsim || !p1463_direct)return ENODEV;
    P545_DISP_GUARD(true,EBUSY);
    lck_mtx_lock(panel_lock);
    if(!p146_awake_idle() || panel_asleep || fresh_ready ||
       __atomic_load_n(&p1277_panel_request,__ATOMIC_ACQUIRE) ||
       __atomic_load_n(&p1277_panel_persistent,__ATOMIC_ACQUIRE) ||
       hakios_display_requested_on()!=1 || hakios_p1271463_thermal_stopped() ||
       !hakios_p1271463_present_available() ||
       __atomic_load_n(&hakios_p12711_pilot_owner,__ATOMIC_ACQUIRE)!=0 ||
       !hakios_p12711_pilot_claim(2)){
        lck_mtx_unlock(panel_lock);return EBUSY;
    }
    p1466_manual_resync++;
    bool ok=hakios_p1271466_scanout_resync(3000);
    if(!ok)p1466_resync_fail++;
    hakios_p12711_pilot_release(2);
    lck_mtx_unlock(panel_lock);
    return ok?0:EIO;
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1271466_scanout_resync,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1466_resync_sysctl,"I","Rev14.6.6 no-BTA/no-DCS awake trigger pause and re-arm");

static int p146_profile_sysctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    int v=(int)p146_profile,e=sysctl_io_number(req,v,sizeof(v),&v,NULL);
    if(e || !req->newptr)return e;
    if(v<0 || v>15)return EINVAL;
    if(!panel_lock || !dsim || !p1279_panel)return ENODEV;
    P545_DISP_GUARD(true,EBUSY);
    lck_mtx_lock(panel_lock);
    if(p1463_direct || !p146_awake_idle() || p143_review_pending || p1278_reviewed!=1 || p1278_off_count!=1 ||
       __atomic_load_n(&hakios_p12711_pilot_owner,__ATOMIC_ACQUIRE)!=0){
        lck_mtx_unlock(panel_lock);return EPERM;
    }
    uint32_t old=p146_profile;p146_profile=(uint32_t)v;
    if(!p146_profile_valid()){p146_profile=old;lck_mtx_unlock(panel_lock);return EPERM;}
    lck_mtx_unlock(panel_lock);return 0;
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p127146_profile,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p146_profile_sysctl,"I","Rev14.6 isolated deep variant bits 1 qualified FFC, 2 captured CA, 4 short init packets, 8 awake WQHD DSU");
static int p146_probe_sysctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    int v=(int)p146_probe_cmd,e=sysctl_io_number(req,v,sizeof(v),&v,NULL);
    if(e || !req->newptr)return e;
    if(v<1 || v>5)return EINVAL;
    if(!panel_lock || !dsim || !p1279_panel)return ENODEV;
    P545_DISP_GUARD(true,EBUSY);
    lck_mtx_lock(panel_lock);
    bool post=v==4;
    unsigned owner=__atomic_load_n(&hakios_p12711_pilot_owner,__ATOMIC_ACQUIRE);
    if(p1463_direct || !p146_awake_idle() || p146_rx_fenced ||
       (!post && (p146_baseline_attempt || p143_review_pending || p1278_reviewed!=1 || p1278_off_count!=1 || owner!=0)) ||
       (post && (p146_after_attempt || !p146_baseline_attempt || !p143_review_pending ||
          p1278_off_mode!=2 || p144_post_result!=1 || owner!=2))){
        lck_mtx_unlock(panel_lock);return EPERM;
    }
    if(!post && !hakios_p12711_pilot_claim(2)){lck_mtx_unlock(panel_lock);return EBUSY;}
    if(post)p146_after_attempt=true;
    else{p146_baseline_attempt=true;p146_probe_scope=v==5?0u:(uint32_t)v;}
    p146_probe_cmd=(uint32_t)v;
    unsigned why=p146_probe_locked(post?2u:1u,p146_probe_scope);
    if(!post && !p1277_panel_wake_uncertain && !p144_ddic_fenced)hakios_p12711_pilot_release(2);
    lck_mtx_unlock(panel_lock);return why?EIO:0;
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p127146_probe,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p146_probe_sysctl,"I","Explicit awake BTA one-shot: baseline 1 FFC,2 CA,3 both,5 status; 4 post29");
static int p146_stats(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(!panel_lock)return ENODEV;
    char out[700];lck_mtx_lock(panel_lock);
    unsigned common=p146_base.valid&p146_after.valid,changed=0;
    for(unsigned i=0;i<5;i++)if((common&(1u<<i)) && p146_base.status[i]!=p146_after.status[i])changed|=1u<<i;
    if((common&0x20u) && !p146_bytes_same(p146_base.ca,p146_after.ca,HA8_CA))changed|=0x20u;
    if((common&0x40u) && !p146_bytes_same(p146_base.aor,p146_after.aor,2))changed|=0x40u;
    if((common&0x80u) && !p146_bytes_same(p146_base.ffc,p146_after.ffc,5))changed|=0x80u;
    snprintf(out,sizeof(out),"version=1 profile=%u applied=%u ready=%u probe_seq=%u probe_reason=%u scope=%u baseline=%u after=%u base_valid=%x after_valid=%x common=%x changed=%x level=%d gamma_ready=%u rx_reads=%u rx_ok=%u rx_reason=%u rx_fenced=%u rx_stale=%u rx_discard=%u rx_irq=%x boot_stable=%x boot_enable=%x boot_pll=%x/%x/%x/%x/%x base_pll=%x/%x/%x/%x/%x link_seq=%u link_changed=%x refusal_or=%x refusal_first=%x refusal_last=%x refusal_count=%u",
        p146_profile,p146_applied,p146_ready,p146_probe_seq,p146_probe_reason,p146_probe_scope,p146_baseline_attempt,p146_after_attempt,
        p146_base.valid,p146_after.valid,common,changed,p146_base_level,gamma_ready,p146_rx_reads,p146_rx_ok,p146_rx_reason,p146_rx_fenced,p146_rx_stale,p146_rx_discard,p146_rx_irq,
        p146_boot_stable,p146_boot_enable,p146_boot_pll[0],p146_boot_pll[1],p146_boot_pll[2],p146_boot_pll[3],p146_boot_pll[4],
        p146_pre_pll[0],p146_pre_pll[1],p146_pre_pll[2],p146_pre_pll[3],p146_pre_pll[4],p146_host_seq,p146_host_changed,
        p146_refusal_or,p146_refusal_first,p146_refusal_last,p146_refusal_count);
    lck_mtx_unlock(panel_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p127146_panel_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p146_stats,"A","Rev14.6 bounded RX, exact baseline replay, read-only retained config and refusal history");
static int p1461_rx_stats(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(!panel_lock)return ENODEV;
    char out[256];lck_mtx_lock(panel_lock);
    snprintf(out,sizeof(out),"version=1 id=%06x verified=%u attempts=%u mixed=%u id_reason=%u rx_first=%x rx_pre=%x rx_final=%x rx_fenced=%u",
        panel_id,p1461_id_verified,p1461_id_attempts,p1461_id_mixed,p1461_id_reason,p1461_rx_first,p1461_rx_pre,p146_rx_irq,p146_rx_fenced);
    lck_mtx_unlock(panel_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1271461_rx_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1461_rx_stats,"A","Rev14.6.1 independent boot ID and RX boundary witness");
static int p1462_rx_stats(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(!panel_lock)return ENODEV;
    char out[360];lck_mtx_lock(panel_lock);
    snprintf(out,sizeof(out),"version=1 id=%06x source=%u attempts=%u id_reason=%u boot_vendor_skipped=%u rx_fenced=%u rx_reason=%u rx_sub=%x rx_n=%u rx_first=%x rx_pre=%x rx_final=%x",
        panel_id,p1462_id_source,p1462_id_count,p1461_id_reason,p1462_boot_calibration_skipped,p146_rx_fenced,p146_rx_reason,p1462_rx_sub,p1462_rx_n,p1461_rx_first,p1461_rx_pre,p146_rx_irq);
    lck_mtx_unlock(panel_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1271462_rx_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1462_rx_stats,"A","Rev14.6.2 actual legacy boot ID and strict vendor RX subgates");
static int p1463_repair_stats(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(!panel_lock)return ENODEV;
    char out[320];lck_mtx_lock(panel_lock);
    snprintf(out,sizeof(out),"version=1 direct=%u attempted=%u reason=%u reprime=%u origin=%u brightness_deferred=%u brightness_blocked=%u host_clean=%u pending=%u profile=%u applied=%u fenced=%u post_result=%u",
        p1463_direct,p1463_attempted,p1463_direct_reason,p1463_reprime,p1463_origin,p1463_deferred_brightness,p1463_brightness_blocked,p1278_clean_cycles,p143_review_pending,p146_profile,p146_applied,p144_ddic_fenced,p144_post_result);
    lck_mtx_unlock(panel_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1271463_repair_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1463_repair_stats,"A","Rev14.6.3 one-shot direct repair retained result");
static int p1464_stats(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(!panel_lock)return ENODEV;
    char out[512];lck_mtx_lock(panel_lock);
    snprintf(out,sizeof(out),"version=1 state=%u checks=%u reason=%u candidates=%u pairs=%u mismatches=%u last_reg=%02x last_reason=%u last_irq=%x conflict=%u unsafe=%u ready=%u selected=%u dropped=%u profile=%u applied=%u brightness_sent=%d brightness_blocked=%u host_done=%u visual_pass=%u",
        __atomic_load_n(&p1464_state,__ATOMIC_ACQUIRE),p1464_checks,p1464_reason,p1464_candidates,p1464_pairs,p1464_mismatches,p1464_last_reg,p1464_last_reason,p1464_last_irq,p1464_id_conflict,p1464_transport_bad,p146_ready,p1464_selected,p1464_dropped,p146_profile,p146_applied,p1464_brightness_sent,p1463_brightness_blocked,p1464_host_done,p144_visual_pass);
    lck_mtx_unlock(panel_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1271464_recovery_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1464_stats,"A","Rev14.6.4 automatic awake qualification and guarded recovery");
static int p1465_stats(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(!panel_lock)return ENODEV;
    char out[448];lck_mtx_lock(panel_lock);
    snprintf(out,sizeof(out),"version=1 direct=%u attempted=%u disabled=%u vendor_qualified=%u probe_requests=%u stage=%u cleanup=%u state=%u rx_fenced=%u unsafe=%u conflict=%u ready=%u selected=%u dropped=%u profile=%u applied=%u brightness_blocked=%u host_done=%u",
        p1463_direct,p1463_attempted,p1465_direct_disabled,p1465_vendor_qualified,p1465_probe_requests,p1465_stage,p1465_cleanup_ok,
        __atomic_load_n(&p1464_state,__ATOMIC_ACQUIRE),p146_rx_fenced,p1464_transport_bad,p1464_id_conflict,p146_ready,p1464_selected,p1464_dropped,p146_profile,p146_applied,p1463_brightness_blocked,p1464_host_done);
    lck_mtx_unlock(panel_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1271465_recovery_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1465_stats,"A","Rev14.6.5 profile12 default and explicit awake vendor probe lifecycle");
static int p1466_stats(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(!panel_lock)return ENODEV;
    char out[512];lck_mtx_lock(panel_lock);
    snprintf(out,sizeof(out),"version=1 auto_resync=%u manual_resync=%u resync_fail=%u boot_tail_armed=%u boot_late_tail=%u boot_late_bad=%u direct=%u attempted=%u disabled=%u vendor_qualified=%u ready=%u selected=%u dropped=%u profile=%u applied=%u",
        p1466_auto_resync,p1466_manual_resync,p1466_resync_fail,p1466_boot_tail_armed,
        p1466_late_tail_n,p1466_late_tail_bad,p1463_direct,p1463_attempted,p1465_direct_disabled,
        p1465_vendor_qualified,p146_ready,p1464_selected,p1464_dropped,p146_profile,p146_applied);
    lck_mtx_unlock(panel_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1271466_recovery_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1466_stats,"A","Rev14.6.6 boot RX tail, qualified vendor state and scanout resync summary");
static int p1467_stats(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(!panel_lock)return ENODEV;
    char out[560];lck_mtx_lock(panel_lock);
    snprintf(out,sizeof(out),"version=1 armed=%u arm_seq=%u consumed=%u expired=%u rejected=%u arm_until=%llu auto_resync=%u manual_resync=%u resync_fail=%u direct=%u attempted=%u reason=%u disabled=%u vendor_qualified=%u profile=%u applied=%u post_result=%u",
        p1467_direct_armed,p1467_arm_seq,p1467_arm_consumed,p1467_arm_expired,p1467_arm_rejected,
        (unsigned long long)p1467_arm_until,p1466_auto_resync,p1466_manual_resync,p1466_resync_fail,
        p1463_direct,p1463_attempted,p1463_direct_reason,p1465_direct_disabled,p1465_vendor_qualified,
        p146_profile,p146_applied,p144_post_result);
    lck_mtx_unlock(panel_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1271467_recovery_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1467_stats,"A","Rev14.6.7 explicit arm and pre-mask shadow-drain resync summary");
static int p1468_stats(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(!panel_lock)return ENODEV;
    char out[560];lck_mtx_lock(panel_lock);
    snprintf(out,sizeof(out),"version=1 variant=%u selected=%u changes=%u stock_replays=%u legacy_replays=%u profile=%u applied=%u reprime=%u armed=%u attempted=%u vendor_qualified=%u auto_resync=%u resync_fail=%u post_result=%u",
        p1468_variant,p1468_selected,p1468_variant_changes,p1468_stock_replays,p1468_legacy_replays,
        p146_profile,p146_applied,p1463_reprime,p1467_direct_armed,p1463_attempted,p1465_vendor_qualified,
        p1466_auto_resync,p1466_resync_fail,p144_post_result);
    lck_mtx_unlock(panel_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1271468_recovery_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1468_stats,"A","Rev14.6.8 stock-faithful/legacy/no-short DDIC wake selector summary");
static int p1469_stats(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(!panel_lock)return ENODEV;
    char out[640];lck_mtx_lock(panel_lock);
    snprintf(out,sizeof(out),"version=1 restore=%u selected=%u changes=%u capture_ok=%u bl_valid=%x bl_all=%x setbl_runs=%u steps=%x failed=%u variant=%u profile=%u applied=%u ready=%x qualified=%u level=%d base_level=%d post_result=%u",
        p1469_restore,p1469_selected,p1469_changes,p1469_capture_ok,p146_base.bl_valid,P1469_BL_ALL,
        p1469_setbl_runs,p1469_setbl_steps,p1469_setbl_failed,p1468_selected,p146_profile,p146_applied,
        p146_ready,p1465_vendor_qualified,panel_level,p146_base_level,p144_post_result);
    lck_mtx_unlock(panel_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1271469_recovery_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1469_stats,"A","Rev14.6.9 captured full Samsung PANEL_SET_BL restore summary");
static int p1464_raw(__unused struct sysctl_oid *o,__unused void *a,int b,struct sysctl_req *req){
    if(!panel_lock)return ENODEV;
    char out[864];lck_mtx_lock(panel_lock);
    if(b<0 || (unsigned)b>=p1464_trace_count){lck_mtx_unlock(panel_lock);return ENOENT;}
    const struct p1464_rx_trace *t=&p1464_traces[b];
    size_t at=(size_t)snprintf(out,sizeof(out),"version=1 seq=%d reg=%02x len=%u reason=%u clean=%u words=%u pre=%x first=%x irq=%x",
        b,t->reg,t->len,t->reason,t->clean,t->n,t->pre,t->first,t->irq);
    for(unsigned i=0;i<t->n && i<RX_WORDS && at+10<sizeof(out);i++)
        at+=(size_t)snprintf(out+at,sizeof(out)-at," %08x",t->word[i]);
    lck_mtx_unlock(panel_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
#define P1464_RAW(name,slot) SYSCTL_PROC(_kern_hakios,OID_AUTO,name,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,slot,p1464_raw,"A","Rev14.6.4 retained awake RX transaction")
P1464_RAW(p1271464_rx0,0);
P1464_RAW(p1271464_rx1,1);
P1464_RAW(p1271464_rx2,2);
P1464_RAW(p1271464_rx3,3);
P1464_RAW(p1271464_rx4,4);
P1464_RAW(p1271464_rx5,5);
P1464_RAW(p1271464_rx6,6);
P1464_RAW(p1271464_rx7,7);
#undef P1464_RAW
static int p1462_id_words(__unused struct sysctl_oid *o,__unused void *a,int b,struct sysctl_req *req){
    if(!panel_lock)return ENODEV;
    char out[864];lck_mtx_lock(panel_lock);
    unsigned n=0;const uint32_t *w=NULL;size_t at=0;
    if(b==8){
        n=p1462_rx_n;w=p1462_rx_word;
        at=(size_t)snprintf(out,sizeof(out),"version=1 words=%u reason=%u sub=%x",n,p146_rx_reason,p1462_rx_sub);
    }else{
        unsigned i=(unsigned)b&3u;
        if(i>=3 || i>=p1462_id_count){lck_mtx_unlock(panel_lock);return ENOENT;}
        const struct p1462_id_trace *t=&p1462_id_trace[i];
        n=(b&4)?t->stale:t->n;w=(b&4)?t->stale_word:t->word;
        at=(size_t)snprintf(out,sizeof(out),"version=1 attempt=%u reason=%u got=%u stale=%u words=%u pre=%x first_irq=%x final_irq=%x fifo=%x",
            i+1,t->reason,t->got,t->stale,n,t->pre,t->first_irq,t->final_irq,t->fifo);
    }
    for(unsigned i=0;i<n && i<RX_WORDS && at+10<sizeof(out);i++)
        at+=(size_t)snprintf(out+at,sizeof(out)-at," %08x",w[i]);
    lck_mtx_unlock(panel_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
#define P1462_RAW(name,slot) SYSCTL_PROC(_kern_hakios,OID_AUTO,name,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,slot,p1462_id_words,"A","Rev14.6.2 retained bounded RX words")
P1462_RAW(p1271462_id0,0);
P1462_RAW(p1271462_id1,1);
P1462_RAW(p1271462_id2,2);
P1462_RAW(p1271462_stale0,4);
P1462_RAW(p1271462_stale1,5);
P1462_RAW(p1271462_stale2,6);
P1462_RAW(p1271462_rx_last,8);
#undef P1462_RAW
static int p1466_boot_rx_stats(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(!panel_lock)return ENODEV;
    char out[640];lck_mtx_lock(panel_lock);
    if(!p1462_id_count){lck_mtx_unlock(panel_lock);return ENOENT;}
    const struct p1462_id_trace *t=&p1462_id_trace[p1462_id_count-1];
    size_t at=(size_t)snprintf(out,sizeof(out),"version=1 attempt=%u id_source=%u tail=%u tail_bad=%u tail_irq=%x tail_fifo=%x late_tail=%u late_bad=%u armed=%u",
        p1462_id_count,p1462_id_source,t->tail_n,t->tail_bad,t->tail_irq,t->tail_fifo,
        p1466_late_tail_n,p1466_late_tail_bad,p1466_boot_tail_armed);
    for(unsigned i=0;i<t->tail_n && i<P1466_TAIL_WORDS && at+10<sizeof(out);i++)
        at+=(size_t)snprintf(out+at,sizeof(out)-at," boot:%08x",t->tail_word[i]);
    for(unsigned i=0;i<p1466_late_tail_n && i<P1466_TAIL_WORDS && at+10<sizeof(out);i++)
        at+=(size_t)snprintf(out+at,sizeof(out)-at," late:%08x",p1466_late_tail_word[i]);
    lck_mtx_unlock(panel_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1271466_boot_rx,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1466_boot_rx_stats,"A","Rev14.6.6 retained late boot-ID RX tail and one-shot pre-probe residue");
void
hakios_s6e3ha8_init(void)
{
	P545_DISP_GUARD_VOID(true);
	uint32_t enabled = 0, level = 0, mode = 2, write_arg;

	if (!PE_parse_boot_argn("panel", &enabled, sizeof(enabled)) || enabled == 0) {
		return;
	}
	panel_lock = lck_mtx_alloc_init(lck_grp_alloc_init("s6e3ha8", LCK_GRP_ATTR_NULL), LCK_ATTR_NULL);
	dsim = ml_io_map(DSIM_PA, 0x1000);
	if (dsim == 0) {
		say("s6e3ha8: cannot map the DSIM at 0x%lx\n", DSIM_PA);
		return;
	}
	(void)PE_parse_boot_argn("panel_gamma", &mode, sizeof(mode));
	panel_write = 1;
	if (PE_parse_boot_argn("panel_write", &write_arg, sizeof(write_arg))) {
		panel_write = write_arg != 0;
	}
	say("s6e3ha8: DSIM0: FIFOCTRL %x, INTSRC %x; panel_gamma=%u; panel_write=%d; kern.hakios.brightness sets the panel's brightness\n",
	    rd(DSIM_FIFOCTRL), rd(DSIM_INTSRC), mode, panel_write);
	if (mode >= 1) {
		panel_gamma_init(mode);
	}
	(void)hakios_panel_register("s6e3ha8", panel_set);
	(void)PE_parse_boot_argn("panel_sleep", &panel_sleep, sizeof(panel_sleep));
	panel_sleep_boot=panel_sleep;
	uint32_t audit_boot=0;
	(void)PE_parse_boot_argn("p12754",&fresh_boot,sizeof(fresh_boot));
	(void)PE_parse_boot_argn("p12753",&audit_boot,sizeof(audit_boot));
	fresh_boot=(fresh_boot==1 && audit_boot==1);
	if(fresh_boot)fresh_call=thread_call_allocate(fresh_worker,NULL);
	uint32_t rev7_profile=0;
	(void)PE_parse_boot_argn("p1277",&rev7_profile,sizeof(rev7_profile));
	(void)PE_parse_boot_argn("p1277_panel",&p1277_panel_permission,sizeof(p1277_panel_permission));
	bool rev7_panel_boot=p1277_panel_permission==1;
	p1277_panel_permission=(rev7_panel_boot || rev7_profile==1) && fresh_boot && fresh_call && !panel_sleep_boot;
	uint32_t rev8_profile=0;
	(void)PE_parse_boot_argn("p1278",&rev8_profile,sizeof(rev8_profile));
	p1278_permission=(rev8_profile==1 || rev8_profile==2) && rev7_profile==1 && p1277_panel_permission && strcmp(HAKIOS_DEVICE,"starlte")==0;
    /* DTS DSIM second reg resource: DPHY 0x16160000 size 0x4000.
     * Read-only use of CTRL04..08 in the master half; no PHY writes. */
    if(p1278_permission)p144_dphy=ml_io_map(0x16160000ULL,0x1000);
    if(p144_dphy){(void)p144_clock_witness();p146_boot_stable=p144_pll_stable;p146_boot_enable=p144_pll_enable;
        for(unsigned i=0;i<5;i++)p146_boot_pll[i]=p144_pll[i];}
	uint32_t rev9_panel=0;
    p1279_panel=p1278_permission && PE_parse_boot_argn("p1279",&rev9_panel,sizeof(rev9_panel)) && rev9_panel==1;
    p1463_direct=p1279_panel && rev8_profile==2 && p1462_boot_calibration_skipped;
    if(p1463_direct){
        /* Default direct path is profile12 and performs no awake BTA.
         * Allocate the optional worker only for an explicit sysctl request. */
        say("p1271469: direct Deep requires explicit arm; default restore1 requires explicit vendor capture of FFC/CA/full live PANEL_SET_BL; Rev1468 baseline remains restore0\n");
        say("p127147: runtime mode 0 Deep, 1 shallow, 2 guarded shallow; board probe passive; hardware lifecycle disabled\n");
        thread_call_t call=thread_call_allocate(p1464_capture_worker,NULL);
        __atomic_store_n(&p1464_capture_call,call,__ATOMIC_RELEASE);
        __atomic_store_n(&p1464_state,3,__ATOMIC_RELEASE);
    }
    if(p1278_permission)rev7_panel_boot=false;
	__atomic_store_n(&p1277_panel_request,rev7_panel_boot && p1277_panel_permission,__ATOMIC_RELEASE);
	if (panel_sleep) {
		say("s6e3ha8: panel_sleep=%u: the screen's off from iOS puts the panel to sleep (28, 10), its on wakes it (11, 29)\n",
		    panel_sleep);
	}
	if (PE_parse_boot_argn("panel_brightness", &level, sizeof(level))) {
		int error = panel_set((int)level);

		if (gamma_ready && level <= 255) {
			say("s6e3ha8: brightness %u: %s (the row of %u nits, AOR 0x%04x)\n", level, error == 0 ? "sent" :
			    "NOT SENT", gamma_panel->rows[ha8_row_of_level((int)level)].nits, gamma_panel->aor[level]);
		} else {
			say("s6e3ha8: brightness %u: %s\n", level, error == 0 ? "sent" : "NOT SENT");
		}
	}
}
