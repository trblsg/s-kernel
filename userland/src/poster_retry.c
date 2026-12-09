/*
 * The wallpaper's second chance: once the start-up rush is over, PosterBoard is restarted if none of its posters
 * survived it.
 *
 * The wallpaper on Darwin userland 16 is drawn by a poster, an extension process (CollectionsPoster for the stock
 * wallpaper, GradientPosterExtension, EmojiPosterExtension, ...) that PosterBoard starts and SpringBoard hosts.
 * launchd gives such an extension five seconds from its spawn to check in, and kills it otherwise:
 *
 *   (pid/106/com.apple.WallpaperKit.CollectionsPoster [113]) <Notice>: service state: SIGKILLed
 *   ... exited with exit reason (namespace: 7 code: 0x3) - XPC_EXIT_REASON_EXTENSION_CHECK_IN_TIMEOUT
 *
 * PosterBoard starts each poster once and does not try again. On the POCO (eight cores, the big one at 2.4 GHz)
 * the posters check in well inside the five seconds. The Galaxy S9 runs on two Cortex-A55s (cpus=2 bootcpu=2:
 * core 1 and the M3s cannot be started yet, devices/starlte/README.md), and PosterBoard is started in the middle
 * of SpringBoard's rush, about a hundred processes in half a minute with the window server drawing at the same
 * time. In five of the six boots of 1 November (runs/usb-1101.log) every poster PosterBoard started was killed at
 * exactly 5.0 s, so the lock screen and the home screen had no wallpaper. A minute later the same extensions
 * check in in well under a second: SpringBoard's fifth CollectionsPoster of the last boot checked in after 4.3 s,
 * and the widget extensions chronod tried again after the rush checked in in 0.1 to 4.6 s.
 *
 * So this waits for the rush to pass (PosterBoard up for a while, and the load average down), counts the poster
 * processes (posters() below says why it takes two), and when PosterBoard's are not there, stops PosterBoard. launchd starts it again on the next request for it --
 * SpringBoard's, since it hosts the wallpaper -- and the posters it starts then have the processors to
 * themselves. It does that at most three times, and does nothing at all where the posters are already up, which
 * is every boot of a phone with the cores to spare.
 *
 * Boot-arg poster_retry=0 turns recovery off; 1 (the default) recovers wallpaper only.
 * poster_retry=2 restarts chronod only if PosterBoard's posters failed to survive boot;
 * poster_retry=3 forces one chronod restart even if the wallpaper is fine, for widget debugging.
 * The unconditional restart is opt-in: it can re-launch CPU-heavy widget extensions.
 *
 *   usage: poster_retry [SECONDS]      give up after SECONDS (default 900)
 */
#include <errno.h>
#include <stdbool.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/sysctl.h>
#include <unistd.h>
#include "p1274_user.h"

/* libproc's, which the iPhoneOS SDK does not declare (as in cputop.c) */
#define PROC_ALL_PIDS   1
int proc_listpids(unsigned type, unsigned typeinfo, void *buffer, int buffersize);
int proc_name(int pid, void *buffer, unsigned buffersize);

#define MAX_PROCS       2048
#define LOOK            5       /* seconds between looks */
#define SETTLE          60      /* PosterBoard up for this long before anything is judged */
#define QUIET           1.5     /* the load average below which the rush is over (two cores) */
#define QUIET_WAIT      180     /* ... but no longer than this is waited for it */
#define RECOVER         90      /* after a restart, how long the posters are given to come up */
#define TRIES           3

static int pids[MAX_PROCS];
static int p141_read(const char *name){
    int v=-1;size_t n=sizeof(v);
    return sysctlbyname(name,&v,&n,NULL,0)==0 && n==sizeof(v)?v:-1;
}
static double load(void);
static bool p141_restart_safe(void){
    int mc=p141_read("kern.hakios.thermal_max_mc");
    return p141_read("kern.hakios.p12714_fps")==60 && mc>=1000 && mc<69000 &&
        p141_read("kern.hakios.hi_display_requested")==1 && load()<QUIET;
}

/* The process called exactly NAME, or 0. */
static int
find(const char *name)
{
	int bytes = proc_listpids(PROC_ALL_PIDS, 0, pids, sizeof(pids));
	char here[256];

	for (int i = 0; bytes > 0 && i < bytes / (int)sizeof(int); i++) {
		if (pids[i] > 0 && proc_name(pids[i], here, sizeof(here)) > 0 && strcmp(here, name) == 0) {
			return pids[i];
		}
	}
	return 0;
}

/*
 * How many poster processes there are, their names and numbers into LIST. proc_name gives the executable's name:
 * "CollectionsPoster", "GradientPosterExtension", "PhotosPosterProvider", "EmojiPosterExtension" ...
 * PosterBoard starts all of its posters together (eight of them, and all eight were still up seventeen minutes
 * later in the one boot of 1 November where they came up), while SpringBoard starts only the one of the current
 * wallpaper for its own use: in the last boot of that day SpringBoard's fifth CollectionsPoster survived and every
 * one of PosterBoard's was dead. So one poster says nothing; two or more are PosterBoard's.
 */
static int
posters(char *list, size_t size)
{
	int bytes = proc_listpids(PROC_ALL_PIDS, 0, pids, sizeof(pids)), count = 0;
	size_t used = 0;
	char here[256];

	list[0] = '\0';
	for (int i = 0; bytes > 0 && i < bytes / (int)sizeof(int); i++) {
		if (pids[i] <= 0 || proc_name(pids[i], here, sizeof(here)) <= 0 ||
		    strstr(here, "Poster") == NULL || strcmp(here, "PosterBoard") == 0) {
			continue;
		}
		count++;
		if (used < size) {
			used += (size_t)snprintf(list + used, size - used, " %s[%d]", here, pids[i]);
		}
	}
	return count;
}

static double
load(void)
{
	double avg[3] = { 0, 0, 0 };

	return getloadavg(avg, 3) > 0 ? avg[0] : 0;
}

/* SIGTERM, then SIGKILL if it is still there three seconds later */
static void
stop(int pid, const char *name)
{
	kill(pid, SIGTERM);
	for (int i = 0; i < 15; i++) {
		usleep(200000);
		if (kill(pid, 0) != 0 && errno == ESRCH) {
			return;
		}
	}
	printf("poster_retry: %s[%d] did not leave on SIGTERM; SIGKILL\n", name, pid);
	kill(pid, SIGKILL);
}

int
main(int argc, char **argv)
{
	char args[1024] = "", list[512];
	size_t size = sizeof(args) - 1;
	int limit = argc > 1 ? atoi(argv[1]) : 900, mode = 1, board, count, tries = 0, chronod_done = 0;
	int not_before = -1, quiet_by = -1;      /* when PosterBoard is first judged; when the load stops mattering */
	const char *at;
    int p141_cool=0,p141_deferred=0;
    bool p141=p141_read("kern.hakios.p127141_revision")==141;

	setvbuf(stdout, NULL, _IOLBF, 0);
	if (sysctlbyname("kern.bootargs", args, &size, NULL, 0) == 0 && (at = strstr(args, "poster_retry=")) != NULL) {
		mode = atoi(at + strlen("poster_retry="));
	}
    /* Thermal First: leave existing services alone. Suppress only our
     * optional recovery helper, never Apple's normal lifecycle. */
    if(p141_read("kern.hakios.p1546_profile")==1){
        printf("p1546-poster: optional recovery suppressed; normal services unchanged\n");
        return 0;
    }
	(void)p1274_emit(5,mode,0,0,0,0,1,0); /* start, if lease already active */
	if (mode == 0) {
		printf("poster_retry: off (poster_retry=0)\n");
		return 0;
	}
	for (int waited = 0; waited < limit; sleep(LOOK), waited += LOOK) {
        if(p141_read("kern.hakios.p1546_profile")==1){printf("p1546-poster: optional recovery suppressed\n");return 0;}
		if ((board = find("PosterBoard")) == 0) {
			continue;
		}
		if (not_before < 0) {
			not_before = waited + SETTLE;
			quiet_by = not_before + QUIET_WAIT;
		}
		if (waited < not_before || (load() >= QUIET && waited < quiet_by)) {
			continue;
		}
        /* Our optional recovery can create a fresh CPU burst. Do not run it
         * merely because the old quiet_by deadline expired while hot/OFF. */
        if(p141){
            if(!p141_restart_safe()){
                p141_cool=0;
                if(!p141_deferred){printf("p127141-poster: recovery deferred (heat/display/load)\n");p141_deferred=1;}
                continue;
            }
            if((p141_cool+=LOOK)<15)continue;
            if(p141_deferred){printf("p127141-poster: cool foreground recovery allowed\n");p141_deferred=0;}
        }
		count = posters(list, sizeof(list));
		(void)p1274_emit(5,mode,board,count,tries,waited,count>=2?2:3,0);
		/* Do not disturb healthy widgets just because a poster check was scheduled. */
		if ((mode == 3 || (mode == 2 && count < 2)) && !chronod_done) {
			int chronod = find("chronod");

			chronod_done = 1;
			if (chronod != 0) {
				printf("poster_retry: chronod[%d] restarted for widget timelines (poster_retry=%d, posters=%d)\n",
				    chronod, mode, count);
				(void)p1274_emit(5,mode,chronod,count,tries,waited,4,0);
				stop(chronod, "chronod");
			}
		} else if (mode == 2 && count >= 2) {
			printf("poster_retry: chronod left running (%d posters up, poster_retry=2)\n", count);
		}
		if (count >= 2) {
			printf("poster_retry: PosterBoard[%d]'s posters are up after %d s (load %.2f):%s%s\n", board, waited,
			    load(), list, tries ? "" : "; nothing to do");
			return 0;
		}
		if (tries == TRIES) {
			printf("poster_retry: still no posters of PosterBoard's after %d restarts (%d:%s); giving up\n", TRIES,
			    count, count ? list : " none");
			return 1;
		}
		tries++;
		printf("poster_retry: PosterBoard[%d] has none of its posters %d s into the run (load %.2f; %d:%s): they were killed "
		    "at launchd's 5 s check-in deadline; restarting it (%d of %d)\n", board, waited, load(), count,
		    count ? list : " none", tries, TRIES);
		(void)p1274_emit(5,mode,board,count,tries,waited,5,0);
		stop(board, "PosterBoard");
        p141_cool=0;
		not_before = waited + RECOVER;
		quiet_by = not_before + QUIET_WAIT / 3;
	}
	(void)p1274_emit(5,mode,0,0,tries,limit,6,0);
	printf("poster_retry: no PosterBoard within %d s; nothing done\n", limit);
	return 0;
}
