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
static void p1531_scan_invalidate(void){p1531_scan_last_valid=false;p1531_scan_epoch++;}
static unsigned p143_country;
static uint64_t p143_country_until;
void hakios_p143_country_publish(unsigned country);
unsigned hakios_p143_country_current(void);
void hakios_p143_country_publish(unsigned country){
    lck_mtx_lock(&sta_lock);if(p143_country!=country)p1531_scan_invalidate();p143_country=country;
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

static void
sta_runs(__unused void *parameter, __unused wait_result_t result)
{
	static struct hakios_sta_scan scan;
	static struct hakios_sta_join join;

	for (;;) {
		const struct hakios_sta_ops *ops;
		bool power = false, power_on = false, leave = false, do_join = false, do_scan = false, do_quality = false;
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
		} else {
			do_scan = true;
			p1530_scan_started++;
			if(hakios_display_requested_on()==0)p1530_scan_off++;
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
		} else if (do_scan) {
			uint64_t began=mach_absolute_time();
			error = ops->scan(&scan);
			uint64_t ended=mach_absolute_time();
			lck_mtx_lock(&sta_lock);
			p1530_scan_done++;if(error)p1530_scan_error++;
			p1531_scan_last=scan;p1531_scan_last_done=ended;
			p1531_scan_last_valid=!error && scan_epoch==p1531_scan_epoch && sta_ops==ops && sta_on && !asked_power && !asked_join && !asked_leave;
			if(ended>=began)p1530_scan_ticks+=ended-began;
			heard_count = 0;
			lck_mtx_unlock(&sta_lock);
			ops->heard(heard_one, NULL);
			hakios_apple80211_event(HAKIOS_STA_SCAN_DONE, error);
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
		sta_ops = NULL;p143_country=0;p143_country_until=0;p1531_scan_invalidate();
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
	p1531_scan_invalidate();sta_ops = ops;
	sta_on = true;
	lck_mtx_unlock(&sta_lock);
	thread_wakeup((event_t)&sta_ops);
	hakios_apple80211_event(HAKIOS_STA_POWER, 1);
}

void
hakios_sta_lost(int error)
{
	lck_mtx_lock(&sta_lock);
	sta_linked = false;p1531_scan_invalidate();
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
	p1531_scan_invalidate();sta_on = on;if(!on){p143_country=0;p143_country_until=0;}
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

int
hakios_sta_ask_scan(const struct hakios_sta_scan *what)
{
    int pid=proc_selfpid();
    bool wifi=false;
    proc_t p=pid>0?proc_find(pid):NULL;
    if(p){const char *n=proc_best_name(p);wifi=n && !strcmp(n,"wifid");proc_rele(p);}
	lck_mtx_lock(&sta_lock);
    p1530_scan_requests++;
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
    if(asked_scan)p1530_scan_replaced++;
	asked_scan_what = *what;
	asked_scan = true;
	lck_mtx_unlock(&sta_lock);
	thread_wakeup((event_t)&sta_ops);
	return 0;
}

SYSCTL_DECL(_kern_hakios);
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
	p1531_scan_invalidate();asked_join_what = *what;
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
	p1531_scan_invalidate();asked_leave = true;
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
