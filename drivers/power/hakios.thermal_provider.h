/*
 * The SoC's temperature, whichever phone: the driver that reads a phone's sensors registers here
 * (hakios_thermal_register()), and drivers/power/hakios.thermal_provider.c publishes what it reads under the one set of
 * names, kern.hakios.thermal_max_mc, thermal_hottest, thermal_sensors and thermal_reads, and hands the hottest to other
 * drivers (hakios_thermal_max_mc()). The POCO's Qualcomm TSENS (hakios.thermal.c, thermal=1) and the Galaxy S9's
 * Exynos TMU (hakios.exynos_tmu.c, tmu=2) both register; the first to register keeps the names.
 */
#ifndef _HAKIOS_THERMAL_PROVIDER_H_
#define _HAKIOS_THERMAL_PROVIDER_H_

#define HAKIOS_THERMAL_NOT_READ_MC      (-273000)

/* What a driver publishes: its own variables, read each time a name is asked for. */
struct hakios_thermal_provider {
	const char *    name;           /* the driver: "thermal", "exynos_tmu" */
	const int *     max_mc;         /* the hottest valid sensor, millidegrees; HAKIOS_THERMAL_NOT_READ_MC: none read */
	const char *    hottest;        /* that sensor's name */
	const char *    sensors;        /* every sensor and its temperature */
	const int *     reads;          /* how many times the sensors were read */
};

/* Once, at the driver's start: 0, EBUSY when another driver registered first, EINVAL for a provider missing a field. */
int hakios_thermal_register(const struct hakios_thermal_provider *provider);

/* The provider registered, or NULL. */
const char *hakios_thermal_provider_name(void);

/* For other drivers (a GPU or modem that wants to back off): the hottest temperature, in millidegrees; -273000: not read. */
int hakios_thermal_max_mc(void);

/* Rev14 shared state, initialized by the Exynos paired TMU only. */
void hakios_p12714_enable(void);
unsigned hakios_p12714_enabled(void);
unsigned hakios_p12714_frame_budget(void);
unsigned hakios_p1546_enabled(void);
unsigned hakios_p1547_enabled(void);
unsigned hakios_p1548_requested(void);
unsigned hakios_p1549_requested(void);
unsigned hakios_p1550_requested(void);
unsigned hakios_p1551_requested(void);
unsigned hakios_p1552_requested(void);
unsigned hakios_p1553_requested(void);
unsigned hakios_p1554_requested(void);
unsigned hakios_p1555_requested(void);
unsigned hakios_p1556_requested(void);
unsigned hakios_p1557_requested(void);
unsigned hakios_p1558_requested(void);
unsigned hakios_p1559_requested(void);
unsigned hakios_p1560_requested(void);
unsigned hakios_p1561_requested(void);
unsigned hakios_p1562_requested(void);
unsigned hakios_p1563_requested(void);
unsigned hakios_p1564_requested(void);
unsigned hakios_p1565_requested(void);
unsigned hakios_p1566_requested(void);
unsigned hakios_p1567_requested(void);
unsigned hakios_p1568_requested(void);
/* OSFMK bridge: fixed scalar ABI, no BSD types. */
void hakios_p1562_poster_fault(unsigned long long pc, unsigned long long far, unsigned long long lr, unsigned long long sp, unsigned long long fp, unsigned esr, long long code);
unsigned hakios_p1552_enabled(void);
unsigned hakios_p1552_gl_stride(void);
unsigned hakios_p1550_enabled(void);
unsigned hakios_p1546_ready(void);
void hakios_p1546_mark_ready(void);
unsigned hakios_p1546_notify_budget(void);
void hakios_p12714_ceiling(unsigned requested,unsigned attainable,unsigned measured);
unsigned hakios_p12714_sample(int big,int lit,int gpu,int hottest);
void hakios_p12714_battery_sample(int hundredths,unsigned valid);
void hakios_p12714_denied_set(void);
void hakios_p12714_measure(unsigned mhz);
unsigned hakios_p12714_stop_claim(void);
void hakios_p12714_vsync_witness(unsigned limited,unsigned delivered);
/* Rev15.2: coherent compact TMU publication, stale readers fail closed. */
unsigned hakios_p152_state(void);
unsigned hakios_p152_cpu_cap(unsigned big);
unsigned hakios_p152_gpu_cap(void);
unsigned hakios_p152_ready(void);
#endif /* _HAKIOS_THERMAL_PROVIDER_H_ */
