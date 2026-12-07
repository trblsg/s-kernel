/*
 * Darwin-on-hakios: what stands between the two sides of the station boundary
 * (sys/hakios.sta.h).
 *
 * Whoever wants a network asks from wherever it happens to be: an ioctl of wifid's, the thread
 * that brings the radio up. The station side wants to be called by one thread, one call at a
 * time, and a scan or a join takes seconds. So what is asked for is noted here and done by a
 * thread of this file's; the asker returns at once and hears the outcome as an event. One
 * request of each kind can wait: a second scan asked for while the first has not begun
 * replaces it, as does a second join.
 *
 * What the last scan heard is kept here, so that it can be read without entering the station
 * side, and so is the list of channels.
 *
 * While a network is joined the thread also asks the station side, every few seconds, how it is
 * being heard, and tells Darwin: nobody else would. wifid does not poll (it waits for Apple80211's
 * RSSI event and scales what that says), so without this the status bar's Wi-Fi bars stand where
 * they were when the network was joined.
 *
 * The network the kernel was given in a file is a standing request: joined at the start, and
 * again whenever the radio is turned back on (Settings' switch), until somebody asks for
 * another network -- as Darwin itself rejoins the networks it knows. If that other network cannot
 * be joined (a wrong passphrase), the standing one is joined again.
 */
#include <stdarg.h>
#include <kern/clock.h>
#include <kern/kalloc.h>
#include <kern/locks.h>
#include <kern/sched_prim.h>
#include <kern/thread.h>
#include <libkern/libkern.h>
#include <mach/mach_types.h>
#include <sys/errno.h>
#include <sys/hakios.input.h>
#include <sys/hakios.sta.h>
#include <sys/systm.h>
#include <sys/sysctl.h>
#include <sys/proc.h>
#include <sys/hakios.xnu.h>
#include "hakios.p1532_scan.h"


#define HEARD_MOST      128
#define CHANNELS_MOST   96
#define QUALITY_EVERY_S 5               /* how often the link is measured while joined */
#define QUALITY_SAY_DB  2               /* a change this big is told at once; ... */
#define QUALITY_SAY_MOST 6              /* ... a link that holds still, every so many measurements */

static LCK_GRP_DECLARE(sta_lock_group, "hakios-sta");
static LCK_MTX_DECLARE(sta_lock, &sta_lock_group);

static const struct hakios_sta_ops *sta_ops;   /* the station side, while there is one */
static bool sta_thread_made;
static bool sta_calls;                          /* the thread is in a call of the station side's */
static unsigned sta_reads;                      /* ... and so many others are in its state() */
static bool p1531_scan_last_valid;
static uint64_t p1531_scan_epoch;
static uint64_t p1532_scan_invalid[6];
static struct p1532_scan_row p1532_history[P1532_SCAN_HISTORY];
static uint64_t p1532_serial,p1532_matches,p1532_lag1,p1532_lag2,p1532_recent5,p1532_recent10,p1532_off_matches,p1532_no_key;
static uint64_t p1532_backend_n,p1532_backend_submit_ns,p1532_backend_wait_ns,p1532_backend_fail,p1532_backend_filtered,p1532_backend_all;
static unsigned p1532_scan_inflight,p1532_backend_count,p1532_backend_bands;
static uint64_t p1532_backend_hash,p1532_last_submit,p1532_last_wait;
static bool p1532_backend_seen;
static uint16_t p1533_effective_freq[64];static unsigned p1533_effective_n;
static uint64_t p1533_link_requests[2],p1533_link_off_requests[2],p1533_link_off_started[2],p1533_scan_block[7];
static uint64_t p1533_off_match,p1533_off_no_match;
/* Reuse only the exact latest fully published BSS list. All fields under sta_lock. */
static uint64_t p15371_wifi_until,p15371_published_at,p15371_published_epoch,p15371_published_serial;
static uint64_t p15371_reused,p15371_replay_cancelled,p15371_pending_same,p15371_pending_saved,p15371_strict_requests,p15371_strict_real,p15371_reuse_age_ms;
static bool p15371_asked_strict;
static struct hakios_sta_scan p15371_published_scan;
static void p1531_scan_invalidate(unsigned reason){p15371_published_serial=0;p1531_scan_last_valid=false;p1531_scan_epoch++;if(reason<6)p1532_scan_invalid[reason]++;}
static unsigned p143_country;
static uint64_t p143_country_until;
void hakios_p143_country_publish(unsigned country);
unsigned hakios_p143_country_current(void);
void hakios_p143_country_publish(unsigned country){
    lck_mtx_lock(&sta_lock);if(p143_country!=country)p1531_scan_invalidate(0);p143_country=country;
    clock_interval_to_deadline(60,NSEC_PER_SEC,&p143_country_until);
    lck_mtx_unlock(&sta_lock);
}
static bool sta_on;                             /* the radio's power, as last asked for */

unsigned hakios_p143_country_current(void){
    lck_mtx_lock(&sta_lock);
    unsigned country=sta_ops && sta_on && mach_absolute_time()<p143_country_until?p143_country:0;
    lck_mtx_unlock(&sta_lock);return country;
}

/* what has been asked for and not begun */
static bool asked_power, asked_power_on, asked_scan, asked_join, asked_leave;
static struct hakios_sta_scan asked_scan_what;
/* Count real station boundary work separately from iOS result callbacks.
 * Protected by sta_lock; no SSID, MAC, location data or new polling. */
extern int hakios_display_requested_on(void);
static uint64_t p1530_scan_requests,p1530_scan_replaced,p1530_scan_refused,p1530_scan_started,p1530_scan_done,p1530_scan_error,p1530_scan_off,p1530_scan_ticks;
static uint64_t p1530_scan_dropped;
/* Dry-run equivalence only. Never suppress a request or synthesize SCAN_DONE. */
static uint64_t p1531_scan_wifid,p1531_scan_other,p1531_scan_kernel,p1531_scan_passive,p1531_scan_wildcard,p1531_scan_repeat,p1531_scan_recent_off;
static uint64_t p1531_scan_last_done;
static struct hakios_sta_scan p1531_scan_last;
static struct hakios_sta_join asked_join_what;
static struct hakios_sta_join standing;        /* the network joined whenever the radio comes on (ssid_length 0: none) */
static struct hakios_sta_join fallback;        /* ... as it was before a join that has not come through yet */

static struct hakios_sta_bss *heard;           /* by the last scan that came to an end */
static unsigned heard_count;
static struct hakios_sta_channel channels[CHANNELS_MOST];
static unsigned channel_count;

/* the link's quality, while a network is joined (all under sta_lock) */
static bool sta_linked;
static uint64_t quality_due;                    /* mach_absolute_time() */
static bool quality_told;                       /* ... since the network was joined (only the thread) */

/* (under sta_lock) */
static bool
quality_can(void)
{
	return sta_ops != NULL && sta_ops->link_quality != NULL && sta_linked;
}

static void
quality_after(unsigned seconds)
{
	clock_interval_to_deadline(seconds, NSEC_PER_SEC, &quality_due);
}

/* Measured, on the thread; said to Darwin when it has moved, and now and then when it has not. */
static void
quality_measure(const struct hakios_sta_ops *ops)
{
	static struct hakios_sta_quality quality;
	static int16_t told_rssi;
	static unsigned since_told;

	if (ops->link_quality(&quality) == 0) {
		int moved = quality.rssi - told_rssi;

		if (!quality_told || moved >= QUALITY_SAY_DB || moved <= -QUALITY_SAY_DB || ++since_told >= QUALITY_SAY_MOST) {
			quality_told = true;
			told_rssi = quality.rssi;
			since_told = 0;
			hakios_apple80211_quality(&quality);
		}
	}
}

static void
heard_one(const struct hakios_sta_bss *bss, __unused void *context)
{
	/* (only the thread writes the list, and it reads the count without the lock) */
	if (heard_count < HEARD_MOST) {
		lck_mtx_lock(&sta_lock);
		heard[heard_count++] = *bss;
		lck_mtx_unlock(&sta_lock);
	}
}

/* No cached completion for another request, older history row, lost
 * link, stale country, incomplete/truncated list or a second replay.
 * Backend frequency proof must match the full explicit request. */
static bool p15371_reuse_locked(uint64_t now){
    if(!p15371_wifi_until || now>=p15371_wifi_until || !p15371_asked_strict ||
       !sta_ops || !sta_on || !sta_linked || asked_power || asked_leave || asked_join ||
       !p143_country || now>=p143_country_until || hakios_display_requested_on()!=0 ||
       !p15371_published_serial || p15371_published_serial!=p1532_serial ||
       p15371_published_epoch!=p1531_scan_epoch || now<p15371_published_at ||
       !heard_count || heard_count>=HEARD_MOST ||
       memcmp(&asked_scan_what,&p15371_published_scan,sizeof(asked_scan_what)))return false;
    uint64_t ns=0;absolutetime_to_nanoseconds(now-p15371_published_at,&ns);
    if(ns>3ULL*NSEC_PER_SEC)return false;
    unsigned age=(unsigned)((ns+NSEC_PER_MSEC-1)/NSEC_PER_MSEC);
    for(unsigned i=0;i<heard_count;i++)if(heard[i].age_ms>5000u-age)return false;
    for(unsigned i=0;i<heard_count;i++)heard[i].age_ms+=age;
    p15371_published_serial=0; /* exactly one replay per real scan */
    p15371_reuse_age_ms=age;
    return true;
}
static void
sta_runs(__unused void *parameter, __unused wait_result_t result)
{
	static struct hakios_sta_scan scan;
	static struct hakios_sta_join join;

	for (;;) {
		const struct hakios_sta_ops *ops;
		bool power = false, power_on = false, leave = false, do_join = false, do_scan = false, do_quality = false;
        bool reuse=false,strict=false;
		int error = 0;
        uint64_t scan_epoch=0;

		lck_mtx_lock(&sta_lock);
		while (sta_ops == NULL || !(asked_power || asked_leave || asked_join || asked_scan ||
		    (quality_can() && mach_absolute_time() >= quality_due))) {
			if (quality_can()) {
				lck_mtx_sleep_deadline(&sta_lock, LCK_SLEEP_DEFAULT, (event_t)&sta_ops, THREAD_UNINT, quality_due);
			} else {
				lck_mtx_sleep(&sta_lock, LCK_SLEEP_DEFAULT, (event_t)&sta_ops, THREAD_UNINT);
			}
		}
		ops = sta_ops;
		/* one thing at a time, in the order that makes sense when several wait */
		if (asked_power) {
			power = true;
			power_on = asked_power_on;
			asked_power = false;
			sta_linked = false;
		} else if (asked_leave) {
			leave = true;
			asked_leave = false;
			sta_linked = false;
		} else if (asked_join) {
			do_join = true;
			join = asked_join_what;
			bzero(&asked_join_what, sizeof(asked_join_what));
			asked_join = false;
			sta_linked = false;
		} else if (quality_can() && mach_absolute_time() >= quality_due) {
			/* (before a scan: Darwin asks for those one after the other for as long as it likes) */
			do_quality = true;
			quality_after(QUALITY_EVERY_S);
		} else if(p15371_reuse_locked(mach_absolute_time())){
            reuse=true;scan=asked_scan_what;scan_epoch=p1531_scan_epoch;asked_scan=false;p15371_asked_strict=false;
        } else {
			do_scan = true;
            strict=p15371_asked_strict;p15371_asked_strict=false;p15371_published_serial=0;
            if(strict)p15371_strict_real++;
			p1530_scan_started++;p1532_scan_inflight=1;p1532_backend_seen=false;
			if(hakios_display_requested_on()==0){p1530_scan_off++;p1533_link_off_started[sta_linked?1:0]++;}
			scan = asked_scan_what;scan_epoch=p1531_scan_epoch;
			asked_scan = false;
		}
		sta_calls = true;
		lck_mtx_unlock(&sta_lock);

		if (power) {
			struct hakios_sta_state *state = kalloc_data(sizeof(*state), Z_WAITOK | Z_ZERO);
			bool was_joined = false;

			if (state != NULL) {
				ops->state(state);
				was_joined = state->phase == HAKIOS_STA_JOINED;
				kfree_data(state, sizeof(*state));
			}
			error = ops->power(power_on);
			if (!power_on && was_joined) {
				hakios_apple80211_event(HAKIOS_STA_LINK, 0);
			}
			hakios_apple80211_event(HAKIOS_STA_POWER, error == 0 ? power_on : !power_on);
			lck_mtx_lock(&sta_lock);
			if (error == 0 && power_on && standing.ssid_length != 0 && !asked_join) {
				asked_join_what = standing;
				asked_join = true;
			}
			lck_mtx_unlock(&sta_lock);
		} else if (leave) {
			ops->leave();
			hakios_apple80211_event(HAKIOS_STA_LINK, 0);
		} else if (do_join) {
			error = ops->join(&join);
			bzero(&join, sizeof(join));
			hakios_apple80211_event(HAKIOS_STA_JOIN_DONE, error);
			if (error == 0) {
				hakios_apple80211_event(HAKIOS_STA_LINK, 1);
				quality_told = false;
				lck_mtx_lock(&sta_lock);
				sta_linked = true;
				quality_after(1);       /* (the bars' first value, soon) */
				lck_mtx_unlock(&sta_lock);
			}
			/* a join that did not come through (a wrong passphrase) leaves things as they were: the standing network again */
			lck_mtx_lock(&sta_lock);
			if (error != 0 && fallback.ssid_length != 0 && !asked_join && !asked_leave && !asked_power) {
				standing = asked_join_what = fallback;
				asked_join = true;
			}
			bzero(&fallback, sizeof(fallback));
			lck_mtx_unlock(&sta_lock);
		} else if(reuse){
            /* Same station-thread event and cursor reset as a real scan.
             * No fake backend count, no new sample age, no epoch refresh. */
            lck_mtx_lock(&sta_lock);
            uint64_t now=mach_absolute_time();
            bool emit=sta_ops==ops && sta_on && sta_linked && scan_epoch==p1531_scan_epoch &&
                !asked_power && !asked_leave && !asked_join && !asked_scan && p143_country &&
                now<p143_country_until && now<p15371_wifi_until && hakios_display_requested_on()==0;
            if(emit)p15371_reused++;
            else{
                p15371_replay_cancelled++;
                /* If only wake/expiry intervened, run the original request
                 * normally. A newer request or link change wins as before. */
                if(sta_ops==ops && sta_on && scan_epoch==p1531_scan_epoch && !asked_power && !asked_leave && !asked_join && !asked_scan){
                    asked_scan_what=scan;asked_scan=true;p15371_asked_strict=true;
                }
            }
            lck_mtx_unlock(&sta_lock);
            if(emit)hakios_apple80211_event(HAKIOS_STA_SCAN_DONE,0);
        } else if (do_scan) {
			uint64_t began=mach_absolute_time();
			error = ops->scan(&scan);
			uint64_t ended=mach_absolute_time();
			lck_mtx_lock(&sta_lock);
			p1530_scan_done++;p1532_scan_inflight=0;if(error)p1530_scan_error++;
            struct p1532_scan_shape key;
            uint64_t serial=++p1532_serial;
            if(!error && scan_epoch==p1531_scan_epoch && sta_ops==ops && sta_on && p1532_scan_key(&key,&scan)){
                struct p1532_scan_row *row=&p1532_history[serial%P1532_SCAN_HISTORY];
                row->key=key;row->epoch=scan_epoch;row->done=ended;row->serial=serial;row->ticks=ended>=began?ended-began:0;
                row->backend_seen=p1532_backend_seen;row->backend_hash=p1532_backend_seen?p1532_backend_hash:0;
                row->effective=p1532_backend_seen?p1532_backend_count:0;row->effective_bands=p1532_backend_seen?p1532_backend_bands:0;
                row->submit_ns=p1532_backend_seen?p1532_last_submit:0;row->wait_ns=p1532_backend_seen?p1532_last_wait:0;
                row->effective_n=p1532_backend_seen?p1533_effective_n:0;
                memcpy(row->effective_freq,p1533_effective_freq,row->effective_n*sizeof(row->effective_freq[0]));
            }
			p1531_scan_last=scan;p1531_scan_last_done=ended;
			p1531_scan_last_valid=!error && scan_epoch==p1531_scan_epoch && sta_ops==ops && sta_on && !asked_power && !asked_join && !asked_leave;
			if(ended>=began)p1530_scan_ticks+=ended-began;
			heard_count = 0;
			lck_mtx_unlock(&sta_lock);
			ops->heard(heard_one, NULL);
			hakios_apple80211_event(HAKIOS_STA_SCAN_DONE, error);
            lck_mtx_lock(&sta_lock);
            /* Publish authority only after the real result list and event. */
            if(strict && !error && sta_on && sta_linked && sta_ops==ops && scan_epoch==p1531_scan_epoch &&
               !asked_power && !asked_join && !asked_leave && p1532_backend_seen && heard_count && heard_count<HEARD_MOST &&
               p1532_scan_key(&key,&scan) && key.passive && key.n && key.n==p1533_effective_n &&
               !memcmp(key.freq,p1533_effective_freq,key.n*sizeof(key.freq[0]))){
                p15371_published_scan=scan;p15371_published_at=ended;p15371_published_epoch=scan_epoch;p15371_published_serial=serial;
            }
            lck_mtx_unlock(&sta_lock);
		} else if (do_quality) {
			quality_measure(ops);
		}

		lck_mtx_lock(&sta_lock);
		sta_calls = false;
		lck_mtx_unlock(&sta_lock);
		thread_wakeup((event_t)&sta_calls);
	}
}

/* ---- the station side ---------------------------------------------------------------------------------- */

void
hakios_sta_attach(const struct hakios_sta_ops *ops)
{
	thread_t thread;

	if (ops == NULL) {
		lck_mtx_lock(&sta_lock);
		sta_ops = NULL;p143_country=0;p143_country_until=0;p1531_scan_invalidate(1);
		if(asked_scan)p1530_scan_dropped++;
		asked_power = asked_scan = asked_join = asked_leave = false;
		sta_linked = false;
		while (sta_calls || sta_reads != 0) {
			lck_mtx_sleep(&sta_lock, LCK_SLEEP_DEFAULT, (event_t)&sta_calls, THREAD_UNINT);
		}
		heard_count = channel_count = 0;
		lck_mtx_unlock(&sta_lock);
		return;
	}
	if (heard == NULL) {
		heard = kalloc_data(HEARD_MOST * sizeof(*heard), Z_WAITOK | Z_ZERO);
	}
	if (heard == NULL) {
		hakios_wifi_tell("wifi: no memory for what a scan hears: nobody can ask the radio for a network\n");
		return;
	}
	if (!sta_thread_made) {
		if (kernel_thread_start(sta_runs, NULL, &thread) != KERN_SUCCESS) {
			hakios_wifi_tell("wifi: no thread for the station: nobody can ask the radio for a network\n");
			return;
		}
		thread_set_thread_name(thread, "wifi-station");
		thread_deallocate(thread);
		sta_thread_made = true;
	}
	channel_count = ops->channels(channels, CHANNELS_MOST);
	lck_mtx_lock(&sta_lock);
	p1531_scan_invalidate(1);sta_ops = ops;
	sta_on = true;
	lck_mtx_unlock(&sta_lock);
	thread_wakeup((event_t)&sta_ops);
	hakios_apple80211_event(HAKIOS_STA_POWER, 1);
}

void
hakios_sta_lost(int error)
{
	lck_mtx_lock(&sta_lock);
	sta_linked = false;p1531_scan_invalidate(2);
	lck_mtx_unlock(&sta_lock);
	hakios_apple80211_event(HAKIOS_STA_LINK, error != 0 ? error : ECONNRESET);
}

/* ---- who wants a network ------------------------------------------------------------------------------- */

bool
hakios_sta_present(void)
{
	return sta_ops != NULL;
}

bool
hakios_sta_powered(void)
{
	return sta_ops != NULL && sta_on;
}

bool
hakios_sta_busy(void)
{
	bool busy;

	lck_mtx_lock(&sta_lock);
	busy = sta_ops != NULL && (sta_calls || asked_power || asked_leave || asked_join || asked_scan);
	lck_mtx_unlock(&sta_lock);
	return busy;
}

int
hakios_sta_ask_power(bool on)
{
	lck_mtx_lock(&sta_lock);
	if (sta_ops == NULL) {
		lck_mtx_unlock(&sta_lock);
		return ENXIO;
	}
	p1531_scan_invalidate(3);sta_on = on;if(!on){p143_country=0;p143_country_until=0;}
	asked_power = true;
	asked_power_on = on;
	if (!on) {
		if(asked_scan)p1530_scan_dropped++;
		asked_scan = asked_join = asked_leave = false;
	}
	lck_mtx_unlock(&sta_lock);
	thread_wakeup((event_t)&sta_ops);
	return 0;
}

int hakios_sta_ask_scan_strict(const struct hakios_sta_scan *what,bool strict);
int
hakios_sta_ask_scan(const struct hakios_sta_scan *what)
{return hakios_sta_ask_scan_strict(what,false);}
int
hakios_sta_ask_scan_strict(const struct hakios_sta_scan *what,bool strict)
{
    int pid=proc_selfpid();
    bool wifi=false;
    proc_t p=pid>0?proc_find(pid):NULL;
    if(p){const char *n=proc_best_name(p);wifi=n && !strcmp(n,"wifid");proc_rele(p);}
	lck_mtx_lock(&sta_lock);
    p1530_scan_requests++;
    bool off=hakios_display_requested_on()==0;unsigned linked=sta_linked?1u:0u;
    p1533_link_requests[linked]++;if(off)p1533_link_off_requests[linked]++;
    if(wifi)p1531_scan_wifid++;else if(pid<=0)p1531_scan_kernel++;else p1531_scan_other++;
    if(what->passive)p1531_scan_passive++;
    if(!what->ssid_length)p1531_scan_wildcard++;
    /* Exact normalized input equality including padding (both call sites
     * zero initialize). No names, SSIDs, channels or BSSIDs are exported.
     * Candidate count is an upper bound, not a cache-freshness authority. */
    uint64_t now=mach_absolute_time(),recent_ns=0;
    if(now>=p1531_scan_last_done)absolutetime_to_nanoseconds(now-p1531_scan_last_done,&recent_ns);
    if(p1531_scan_last_valid && !memcmp(what,&p1531_scan_last,sizeof(*what))){
        p1531_scan_repeat++;
        if(wifi && what->passive && !what->ssid_length && sta_ops && sta_on && sta_linked &&
           !sta_calls && !asked_scan && !asked_power && !asked_join && !asked_leave &&
           p143_country && now<p143_country_until && now>=p1531_scan_last_done && recent_ns<=5ULL*NSEC_PER_SEC &&
           hakios_display_requested_on()==0)p1531_scan_recent_off++;
    }
	if (sta_ops == NULL || !sta_on) {
        p1530_scan_refused++;
		lck_mtx_unlock(&sta_lock);
		return sta_ops == NULL ? ENXIO : ENETDOWN;
	}
    struct p1532_scan_shape key;
    if(p1532_scan_key(&key,what)){
        const struct p1532_scan_row *best=NULL;
        for(unsigned i=0;i<P1532_SCAN_HISTORY;i++){
            const struct p1532_scan_row *r=&p1532_history[i];
            if(r->serial && r->epoch==p1531_scan_epoch && now>=r->done &&
               !memcmp(&r->key,&key,sizeof(key)) && (!best || r->serial>best->serial))best=r;
        }
        if(best){
            uint64_t ns=0;absolutetime_to_nanoseconds(now-best->done,&ns);
            p1532_matches++;
            if(best->serial==p1532_serial)p1532_lag1++;
            if(best->serial+1==p1532_serial)p1532_lag2++;
            if(ns<=5ULL*NSEC_PER_SEC)p1532_recent5++;
            if(ns<=10ULL*NSEC_PER_SEC)p1532_recent10++;
            if(off){
                p1533_off_match++;
                unsigned why=0;
                if(!linked)why|=1u;
                if(sta_calls || asked_scan || asked_power || asked_join || asked_leave)why|=2u;
                if(!p143_country || now>=p143_country_until)why|=4u;
                if(ns>10ULL*NSEC_PER_SEC)why|=8u;
                if(!key.passive)why|=16u;
                if(!wifi)why|=32u;
                for(unsigned i=0;i<6;i++)if(why&(1u<<i))p1533_scan_block[i]++;
                if(!why)p1532_off_matches++;
            }
        }else if(off)p1533_off_no_match++;
    }else {p1532_no_key++;if(off)p1533_scan_block[6]++;}
    strict=strict && wifi && what->passive && !what->ssid_length && what->frequency_count>0;
    if(strict)p15371_strict_requests++;
    if(asked_scan){
        p1530_scan_replaced++;
        if(strict && p15371_asked_strict && !memcmp(what,&asked_scan_what,sizeof(*what))){
            p15371_pending_same++;
            if(p15371_wifi_until>now && sta_linked && off && !asked_power && !asked_join && !asked_leave && p143_country && now<p143_country_until){
                /* Existing pending slot already represents this exact request;
                 * keep its one completion rather than replacing/waking again. */
                p15371_pending_saved++;lck_mtx_unlock(&sta_lock);return 0;
            }
        }
    }
    p15371_asked_strict=strict;
	asked_scan_what = *what;
	asked_scan = true;
	lck_mtx_unlock(&sta_lock);
	thread_wakeup((event_t)&sta_ops);
	return 0;
}

SYSCTL_DECL(_kern_hakios);
static int p15371_wifi_ctl(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    int v=0,e=sysctl_io_number(req,v,sizeof(v),&v,NULL);
    if(e || !req->newptr)return e;
    if(v!=0 && v!=60 && v!=120)return EINVAL;
    lck_mtx_lock(&sta_lock);
    uint64_t now=mach_absolute_time();
    if(v && (p15371_wifi_until>now || !sta_on || !sta_linked || !sta_ops || sta_calls || asked_scan || asked_join || asked_leave || asked_power)){
        lck_mtx_unlock(&sta_lock);return EBUSY;
    }
    p15371_published_serial=0; /* new lease must observe its own real scan */
    p15371_wifi_until=0;
    if(v)clock_interval_to_deadline((unsigned)v,NSEC_PER_SEC,&p15371_wifi_until);
    lck_mtx_unlock(&sta_lock);return 0;
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p15371_wifi_reuse,CTLTYPE_INT|CTLFLAG_RW|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p15371_wifi_ctl,"I","One latest exact linked passive result replay within 3s, bounded opt-in");
static int p15371_wifi_stats(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(req->newptr)return EPERM;
    lck_mtx_lock(&sta_lock);
    char out[384];snprintf(out,sizeof(out),"version=1 active=%u linked=%u on=%u epoch=%llu strict=%llu real=%llu replay=%llu cancelled=%llu pending_same=%llu pending_saved=%llu age_ms=%llu published=%llu eligible=%u scope=latest_only",
        (unsigned)(p15371_wifi_until>mach_absolute_time()),(unsigned)sta_linked,(unsigned)sta_on,(unsigned long long)p1531_scan_epoch,
        (unsigned long long)p15371_strict_requests,(unsigned long long)p15371_strict_real,(unsigned long long)p15371_reused,(unsigned long long)p15371_replay_cancelled,
        (unsigned long long)p15371_pending_same,(unsigned long long)p15371_pending_saved,(unsigned long long)p15371_reuse_age_ms,(unsigned long long)p15371_published_serial,
        (unsigned)(sta_ops && sta_on && sta_linked && !sta_calls && !asked_scan && !asked_join && !asked_leave && !asked_power && p143_country && mach_absolute_time()<p143_country_until));
    lck_mtx_unlock(&sta_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p15371_wifi_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p15371_wifi_stats,"A","Real scan versus cached latest completion, no identity data");
static int p1530_wifi_scan_stats(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(req->newptr)return EPERM;
    if(!lck_mtx_try_lock(&sta_lock))return EBUSY;
    char out[320];snprintf(out,sizeof(out),"version=1 requests=%llu replaced=%llu refused=%llu started=%llu done=%llu errors=%llu off_started=%llu ticks=%llu dropped=%llu pending=%u scope=station_boundary_not_firmware_internal",
        (unsigned long long)p1530_scan_requests,(unsigned long long)p1530_scan_replaced,(unsigned long long)p1530_scan_refused,
        (unsigned long long)p1530_scan_started,(unsigned long long)p1530_scan_done,(unsigned long long)p1530_scan_error,
        (unsigned long long)p1530_scan_off,(unsigned long long)p1530_scan_ticks,(unsigned long long)p1530_scan_dropped,(unsigned)asked_scan);
    lck_mtx_unlock(&sta_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1530_wifi_scan_stats,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1530_wifi_scan_stats,"A","Station scan request/replacement/completion counters, no SSID");
static int p1531_wifi_scan_shape(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(req->newptr)return EPERM;
    if(!lck_mtx_try_lock(&sta_lock))return EBUSY;
    char out[384];snprintf(out,sizeof(out),"version=1 wifid=%llu other=%llu kernel=%llu passive=%llu wildcard=%llu equal_last=%llu recent_off_candidate=%llu scope=normalized_request_dryrun_no_suppression",
        (unsigned long long)p1531_scan_wifid,(unsigned long long)p1531_scan_other,(unsigned long long)p1531_scan_kernel,
        (unsigned long long)p1531_scan_passive,(unsigned long long)p1531_scan_wildcard,
        (unsigned long long)p1531_scan_repeat,(unsigned long long)p1531_scan_recent_off);
    lck_mtx_unlock(&sta_lock);return SYSCTL_OUT(req,out,strlen(out)+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1531_wifi_scan_shape,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1531_wifi_scan_shape,"A","Request origin and dry-run equality; no coalescing");
/* Backend observation is called on the serialized station path only. */
void hakios_p1532_scan_backend(unsigned named,unsigned effective,unsigned bands,uint64_t hash,uint64_t submit_ns,uint64_t wait_ns,int error,const unsigned short *freq,unsigned unique);
void hakios_p1532_scan_backend(unsigned named,unsigned effective,unsigned bands,uint64_t hash,uint64_t submit_ns,uint64_t wait_ns,int error,const unsigned short *freq,unsigned unique){
    lck_mtx_lock(&sta_lock);
    p1532_backend_n++;p1532_backend_submit_ns+=submit_ns;p1532_backend_wait_ns+=wait_ns;
    if(error)p1532_backend_fail++;
    if(named>effective)p1532_backend_filtered++;
    if(!effective)p1532_backend_all++;
    p1532_backend_count=effective;p1532_backend_bands=bands;p1532_backend_hash=hash;
    p1532_backend_seen=p1532_scan_inflight!=0;p1532_last_submit=submit_ns;p1532_last_wait=wait_ns;
    p1533_effective_n=freq && unique<=64?unique:0;
    if(p1533_effective_n)memcpy(p1533_effective_freq,freq,p1533_effective_n*sizeof(p1533_effective_freq[0]));
    lck_mtx_unlock(&sta_lock);
}
static int p1532_wifi_history(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(req->newptr)return EPERM;
    if(!lck_mtx_try_lock(&sta_lock))return EBUSY;
    char out[512];
#define P32_W(v) (unsigned long long)(v)
    int n=snprintf(out,sizeof(out),"version=1 requests=%llu started=%llu done=%llu off_started=%llu errors=%llu replaced=%llu refused=%llu dropped=%llu pending=%u inflight=%u epoch=%llu match=%llu lag1=%llu lag2=%llu recent5=%llu recent10=%llu off_candidate=%llu no_key=%llu scope=dryrun",
        P32_W(p1530_scan_requests),P32_W(p1530_scan_started),P32_W(p1530_scan_done),P32_W(p1530_scan_off),P32_W(p1530_scan_error),P32_W(p1530_scan_replaced),P32_W(p1530_scan_refused),P32_W(p1530_scan_dropped),(unsigned)asked_scan,p1532_scan_inflight,P32_W(p1531_scan_epoch),P32_W(p1532_matches),P32_W(p1532_lag1),P32_W(p1532_lag2),P32_W(p1532_recent5),P32_W(p1532_recent10),P32_W(p1532_off_matches),P32_W(p1532_no_key));
    lck_mtx_unlock(&sta_lock);if(n<0 || (size_t)n>=sizeof(out))return EOVERFLOW;
    return SYSCTL_OUT(req,out,(size_t)n+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1532_wifi_history,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1532_wifi_history,"A","Coherent station counters and semantic history; no reuse");
static int p1532_wifi_backend(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(req->newptr)return EPERM;
    if(!lck_mtx_try_lock(&sta_lock))return EBUSY;
    char out[512];
    int n=snprintf(out,sizeof(out),"version=1 backend=%llu submit_ns=%llu wait_ns=%llu backend_fail=%llu filtered=%llu all=%llu effective=%u bands=%u effective_hash=%llx invalid=%llu,%llu,%llu,%llu,%llu,%llu scope=boundary_not_rf",
        P32_W(p1532_backend_n),P32_W(p1532_backend_submit_ns),P32_W(p1532_backend_wait_ns),P32_W(p1532_backend_fail),P32_W(p1532_backend_filtered),P32_W(p1532_backend_all),p1532_backend_count,p1532_backend_bands,P32_W(p1532_backend_hash),P32_W(p1532_scan_invalid[0]),P32_W(p1532_scan_invalid[1]),P32_W(p1532_scan_invalid[2]),P32_W(p1532_scan_invalid[3]),P32_W(p1532_scan_invalid[4]),P32_W(p1532_scan_invalid[5]));
#undef P32_W
    lck_mtx_unlock(&sta_lock);if(n<0 || (size_t)n>=sizeof(out))return EOVERFLOW;
    return SYSCTL_OUT(req,out,(size_t)n+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1532_wifi_backend,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1532_wifi_backend,"A","Backend submit/wait and last effective shape, separate snapshot");
static int p1532_wifi_row(__unused struct sysctl_oid *o,__unused void *a,int i,struct sysctl_req *req){
    if(req->newptr || i<0 || (unsigned)i>=P1532_SCAN_HISTORY)return EINVAL;
    if(!lck_mtx_try_lock(&sta_lock))return EBUSY;
    struct p1532_scan_row row=p1532_history[i];uint64_t epoch=p1531_scan_epoch;
    lck_mtx_unlock(&sta_lock);
    char out[512];size_t at=snprintf(out,sizeof(out),"version=1 slot=%d serial=%llu epoch=%llu current=%u done=%llu ticks=%llu dwell=%u passive=%u named=%u bands=%u freq=",i,(unsigned long long)row.serial,(unsigned long long)row.epoch,(unsigned)(row.serial && row.epoch==epoch),(unsigned long long)row.done,(unsigned long long)row.ticks,row.key.dwell,row.key.passive,row.key.n,row.key.bands);
    for(unsigned j=0;j<row.key.n && at<sizeof(out);j++)at+=snprintf(out+at,sizeof(out)-at,"%s%u",j?",":"",row.key.freq[j]);
    if(at>=sizeof(out))return EOVERFLOW;
    if(!row.key.n)at+=snprintf(out+at,sizeof(out)-at,"-");
    if(at>=sizeof(out))return EOVERFLOW;
    /* Full list may approach the 512-byte USB envelope. Backend has its own row node. */
    return SYSCTL_OUT(req,out,strlen(out)+1);
}
#define P32_ROW(n) SYSCTL_PROC(_kern_hakios,OID_AUTO,p1532_wifi_row##n,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,n,p1532_wifi_row,"A","Recent wildcard request shape, not scan results")
P32_ROW(0);P32_ROW(1);P32_ROW(2);P32_ROW(3);P32_ROW(4);P32_ROW(5);P32_ROW(6);P32_ROW(7);
#undef P32_ROW
static int p1532_wifi_timing_row(__unused struct sysctl_oid *o,__unused void *a,int i,struct sysctl_req *req){
    if(req->newptr || i<0 || (unsigned)i>=P1532_SCAN_HISTORY)return EINVAL;
    if(!lck_mtx_try_lock(&sta_lock))return EBUSY;
    struct p1532_scan_row row=p1532_history[i];lck_mtx_unlock(&sta_lock);
    char out[256];snprintf(out,sizeof(out),"version=1 slot=%d serial=%llu epoch=%llu backend_seen=%u effective=%u bands=%u effective_hash=%llx submit_ns=%llu wait_ns=%llu",i,(unsigned long long)row.serial,(unsigned long long)row.epoch,row.backend_seen,row.effective,row.effective_bands,(unsigned long long)row.backend_hash,(unsigned long long)row.submit_ns,(unsigned long long)row.wait_ns);
    return SYSCTL_OUT(req,out,strlen(out)+1);
}
#define P32_TIMING(n) SYSCTL_PROC(_kern_hakios,OID_AUTO,p1532_wifi_timing##n,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,n,p1532_wifi_timing_row,"A","Match slot serial and epoch to requested shape; backend observation only")
P32_TIMING(0);P32_TIMING(1);P32_TIMING(2);P32_TIMING(3);P32_TIMING(4);P32_TIMING(5);P32_TIMING(6);P32_TIMING(7);
#undef P32_TIMING
static int p1533_wifi_link(__unused struct sysctl_oid *o,__unused void *a,__unused int b,struct sysctl_req *req){
    if(req->newptr)return EPERM;
    if(!lck_mtx_try_lock(&sta_lock))return EBUSY;
    char out[512];
#define P33_W(v) (unsigned long long)(v)
    int n=snprintf(out,sizeof(out),"version=1 linked=%u on=%u epoch=%llu req0=%llu req1=%llu off0=%llu off1=%llu start0=%llu start1=%llu off_match=%llu no_match=%llu block_unlinked=%llu block_busy=%llu block_country=%llu block_age=%llu block_active=%llu block_caller=%llu block_key=%llu scope=overlapping_reasons",(unsigned)sta_linked,(unsigned)sta_on,P33_W(p1531_scan_epoch),P33_W(p1533_link_requests[0]),P33_W(p1533_link_requests[1]),P33_W(p1533_link_off_requests[0]),P33_W(p1533_link_off_requests[1]),P33_W(p1533_link_off_started[0]),P33_W(p1533_link_off_started[1]),P33_W(p1533_off_match),P33_W(p1533_off_no_match),P33_W(p1533_scan_block[0]),P33_W(p1533_scan_block[1]),P33_W(p1533_scan_block[2]),P33_W(p1533_scan_block[3]),P33_W(p1533_scan_block[4]),P33_W(p1533_scan_block[5]),P33_W(p1533_scan_block[6]));
#undef P33_W
    lck_mtx_unlock(&sta_lock);if(n<0 || (size_t)n>=sizeof(out))return EOVERFLOW;return SYSCTL_OUT(req,out,(size_t)n+1);
}
SYSCTL_PROC(_kern_hakios,OID_AUTO,p1533_wifi_link,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,0,p1533_wifi_link,"A","Linked/unlinked scan and overlapping dry-run refusal reasons");
static int p1533_wifi_effective(__unused struct sysctl_oid *o,__unused void *a,int i,struct sysctl_req *req){
    if(req->newptr || i<0 || (unsigned)i>=P1532_SCAN_HISTORY)return EINVAL;
    if(!lck_mtx_try_lock(&sta_lock))return EBUSY;
    struct p1532_scan_row r=p1532_history[i];lck_mtx_unlock(&sta_lock);
    char out[512];size_t at=snprintf(out,sizeof(out),"version=1 slot=%d serial=%llu epoch=%llu backend_seen=%u effective=%u unique=%u freq=",i,(unsigned long long)r.serial,(unsigned long long)r.epoch,r.backend_seen,r.effective,r.effective_n);
    for(unsigned j=0;j<r.effective_n && at<sizeof(out);j++)at+=snprintf(out+at,sizeof(out)-at,"%s%u",j?",":"",r.effective_freq[j]);
    if(at>=sizeof(out))return EOVERFLOW;
    if(!r.effective_n)at+=snprintf(out+at,sizeof(out)-at,"-");
    if(at>=sizeof(out))return EOVERFLOW;return SYSCTL_OUT(req,out,at+1);
}
#define P33_EFFECTIVE(n) SYSCTL_PROC(_kern_hakios,OID_AUTO,p1533_wifi_effective##n,CTLTYPE_STRING|CTLFLAG_RD|CTLFLAG_LOCKED|CTLFLAG_KERN,NULL,n,p1533_wifi_effective,"A","Exact sorted backend frequency list, no reuse authority")
P33_EFFECTIVE(0);P33_EFFECTIVE(1);P33_EFFECTIVE(2);P33_EFFECTIVE(3);P33_EFFECTIVE(4);P33_EFFECTIVE(5);P33_EFFECTIVE(6);P33_EFFECTIVE(7);
#undef P33_EFFECTIVE
int
hakios_sta_ask_join_standing(const struct hakios_sta_join *what)
{
	int error = hakios_sta_ask_join(what);

	lck_mtx_lock(&sta_lock);
	if (error == 0) {
		standing = *what;
	}
	lck_mtx_unlock(&sta_lock);
	return error;
}

int
hakios_sta_ask_join(const struct hakios_sta_join *what)
{
	lck_mtx_lock(&sta_lock);
	if (sta_ops == NULL || !sta_on) {
		lck_mtx_unlock(&sta_lock);
		return sta_ops == NULL ? ENXIO : ENETDOWN;
	}
	if (standing.ssid_length != 0) {
		fallback = standing;
	}
	bzero(&standing, sizeof(standing));     /* (whoever asks for a network now has the say) */
	p1531_scan_invalidate(4);asked_join_what = *what;
	asked_join = true;
	asked_leave = false;
	lck_mtx_unlock(&sta_lock);
	thread_wakeup((event_t)&sta_ops);
	return 0;
}

int
hakios_sta_ask_leave(void)
{
	lck_mtx_lock(&sta_lock);
	if (sta_ops == NULL) {
		lck_mtx_unlock(&sta_lock);
		return ENXIO;
	}
	p1531_scan_invalidate(5);asked_leave = true;
	asked_join = false;
	bzero(&asked_join_what, sizeof(asked_join_what));
	bzero(&fallback, sizeof(fallback));
	lck_mtx_unlock(&sta_lock);
	thread_wakeup((event_t)&sta_ops);
	return 0;
}

bool
hakios_sta_heard(unsigned index, struct hakios_sta_bss *bss)
{
	bool there;

	lck_mtx_lock(&sta_lock);
	if ((there = index < heard_count)) {
		*bss = heard[index];
	}
	lck_mtx_unlock(&sta_lock);
	return there;
}

void
hakios_sta_state(struct hakios_sta_state *state)
{
	const struct hakios_sta_ops *ops;

	bzero(state, sizeof(*state));
	lck_mtx_lock(&sta_lock);
	if ((ops = sta_ops) != NULL) {
		sta_reads++;
	}
	lck_mtx_unlock(&sta_lock);
	if (ops != NULL) {
		ops->state(state);
		lck_mtx_lock(&sta_lock);
		sta_reads--;
		lck_mtx_unlock(&sta_lock);
		thread_wakeup((event_t)&sta_calls);
	}
}

unsigned
hakios_sta_channels(struct hakios_sta_channel *out, unsigned most)
{
	unsigned count;

	lck_mtx_lock(&sta_lock);
	count = channel_count < most ? channel_count : most;
	memcpy(out, channels, count * sizeof(*out));
	lck_mtx_unlock(&sta_lock);
	return count;
}

bool
hakios_sta_address(uint8_t *address)
{
	const struct hakios_sta_ops *ops = sta_ops;

	if (ops != NULL) {
		memcpy(address, ops->address, 6);
	}
	return ops != NULL;
}

/* ---- the USB console's "wifi scan" ------------------------------------------------------------------------ */

static volatile bool console_scanning;

static void
console_say(const char *format, ...)
{
	char line[200];
	va_list ap;

	va_start(ap, format);
	vsnprintf(line, sizeof(line), format, ap);
	va_end(ap);
	loader_log_line(line);
}

/* what is asked of the station and what it heard, as anybody asks: power if it is off, a scan of every channel */
static void
console_scan_runs(__unused void *parameter, __unused wait_result_t result)
{
	static struct hakios_sta_scan what;
	static struct hakios_sta_bss bss;
	unsigned waited, i;
	int error;

	if (!hakios_sta_present()) {
		console_say("usb: wifi scan: no station offered (the radio's driver did not get to brcmfmac=7)\n");
		goto out;
	}
	if (!hakios_sta_powered()) {
		console_say("usb: wifi scan: the radio is off: it is turned on first\n");
		if ((error = hakios_sta_ask_power(true)) != 0) {
			console_say("usb: wifi scan: turning it on fails: %d\n", error);
			goto out;
		}
		for (waited = 0; hakios_sta_busy() && waited < 200; waited++) {
			delay_for_interval(100, NSEC_PER_MSEC);
		}
	}
	bzero(&what, sizeof(what));		/* (no name, every channel, asking) */
	if ((error = hakios_sta_ask_scan(&what)) != 0) {
		console_say("usb: wifi scan: the station refuses the scan: %d\n", error);
		goto out;
	}
	console_say("usb: wifi scan: asked; the answer in a few seconds\n");
	for (waited = 0; hakios_sta_busy() && waited < 300; waited++) {
		delay_for_interval(100, NSEC_PER_MSEC);
	}
	console_say("usb: wifi scan: %s after %u.%u s; heard:\n", hakios_sta_busy() ? "STILL UNDER WAY" : "over", waited / 10,
	    waited % 10);
	for (i = 0; hakios_sta_heard(i, &bss); i++) {
		char name[33];
		unsigned n;

		for (n = 0; n < bss.ssid_length && n < 32; n++) {
			name[n] = bss.ssid[n] >= 0x20 && bss.ssid[n] < 0x7f ? (char)bss.ssid[n] : '?';
		}
		name[n] = 0;
		console_say("usb: wifi scan: %2u  %02x:%02x:%02x:%02x:%02x:%02x  %4u MHz  %4d dBm  \"%s\"\n", i, bss.bssid[0],
		    bss.bssid[1], bss.bssid[2], bss.bssid[3], bss.bssid[4], bss.bssid[5], bss.frequency, bss.rssi,
		    n != 0 ? name : "(hidden)");
	}
	console_say("usb: wifi scan: %u access points\n", i);
out:
	console_scanning = false;
	thread_terminate(current_thread());
}

void
hakios_sta_console_scan(void)
{
	thread_t thread;

	if (console_scanning) {
		console_say("usb: wifi scan: one is under way\n");
		return;
	}
	console_scanning = true;
	if (kernel_thread_start(console_scan_runs, NULL, &thread) != KERN_SUCCESS) {
		console_scanning = false;
		console_say("usb: wifi scan: no thread for it\n");
		return;
	}
	thread_set_thread_name(thread, "sta-console-scan");
	thread_deallocate(thread);
}
