/*
 * Exynos SPI: the SPI master of a USI block, polled, chip select by hand. sys/hakios.exynos_spi.h says how a driver
 * describes its bus.
 *
 * UEFI sets up none of this, so before the first transfer: force the block's clock gates on and enable its Q-channel
 * (in its CMU), set the IP clock's divider (SCLK is a quarter of the IP clock), make the USI block an SPI (mode word 2),
 * set the pins' function, clear USI_CON (its reset value holds the block in reset), then 8-bit words, no DMA, no
 * interrupts, chip select inactive, FIFOs flushed.
 *
 * A transfer goes one FIFO at a time: channels off and reset (which empties both FIFOs), bytes into the transmit FIFO,
 * both channels on. The clock runs while there is something to send and every byte sent brings one back, so the receive
 * FIFO is read once it holds them all. nSS is the controller's own pin, driven by SLAVE_SEL bit 0 (MANUAL_CS_MODE: 0
 * selects), so it stays low across FIFO loads and transfers until deselected.
 *
 * Sources: spi-s3c64xx.c and soc/samsung/usi_v2.c of Samsung's GPL kernel (read for these facts, not copied).
 */
#include <kern/clock.h>
#include <libkern/libkern.h>
#include <mach/mach_time.h>
#include <mach/mach_types.h>
#include <sys/hakios.exynos_spi.h>
#include <sys/hakios.xnu.h>


#define CH_CFG                  0x00
#define  CH_TXCH_ON             (1u << 0)
#define  CH_RXCH_ON             (1u << 1)
#define  CH_CPHA                (1u << 2)
#define  CH_CPOL                (1u << 3)
#define  CH_SLAVE               (1u << 4)
#define  CH_SW_RST              (1u << 5)
#define MODE_CFG                0x08
#define  MODE_TRAILCNT          (0x3ffu << 19)
#define SLAVE_SEL               0x0C
#define  SLAVE_SIG_INACT        (1u << 0)
#define  SLAVE_AUTO             (1u << 1)
#define INT_EN                  0x10
#define STATUS                  0x14
#define  ST_TX_DONE             (1u << 25)
#define TX_DATA                 0x18
#define RX_DATA                 0x1C
#define PACKET_CNT              0x20
#define PENDING_CLR             0x24
#define  PND_ALL                0x1e    /* the RX and TX over- and underrun bits */
#define SWAP_CFG                0x28
#define FB_CLK                  0x2C
#define USI_CON                 0xC4
#define USI_OPTION              0xC8

#define CMU_GATE_MANUAL         (1u << 20)
#define CMU_GATE_ON             (1u << 21)
#define CMU_DIV_BUSY            (1u << 16)
#define USI_MODE_SPI            0x2

static inline uint32_t
rd(vm_offset_t base, uint32_t off)
{
	return *(volatile uint32_t *)(base + off);
}

static inline void
wr(vm_offset_t base, uint32_t off, uint32_t v)
{
	*(volatile uint32_t *)(base + off) = v;
}

static uint64_t
deadline_us(uint64_t us)
{
	uint64_t interval;

	nanoseconds_to_absolutetime(us * NSEC_PER_USEC, &interval);
	return mach_absolute_time() + interval;
}

static vm_offset_t
map_word(uint64_t pa)
{
	vm_offset_t page = ml_io_map(pa & ~0xfffULL, 0x1000);

	return page ? page + (pa & 0xfff) : 0;
}

static uint32_t
level_mask(struct hakios_exynos_spi *bus)
{
	return (bus->fifo_bytes << 1) - 1;
}

static uint32_t
tx_level(struct hakios_exynos_spi *bus, uint32_t status)
{
	return (status >> 6) & level_mask(bus);
}

static uint32_t
rx_level(struct hakios_exynos_spi *bus, uint32_t status)
{
	return (status >> 15) & level_mask(bus);
}

bool
hakios_exynos_spi_map(struct hakios_exynos_spi *bus, int (*say)(const char *, ...))
{
	if (bus->fifo_bytes == 0 || bus->fifo_bytes > 256) {
		say("%s: no FIFO size\n", bus->name);
		return false;
	}
	bus->regs = ml_io_map(bus->regs_pa, 0x1000);
	bus->usi = map_word(bus->usi_mode_pa);
	bus->cmu = bus->cmu_pa ? ml_io_map(bus->cmu_pa, bus->cmu_size) : 0;
	bus->pins = bus->pins_pa ? map_word(bus->pins_pa) : 0;
	if (!bus->regs || !bus->usi || (bus->cmu_pa && !bus->cmu) || (bus->pins_pa && !bus->pins)) {
		say("%s: a block of the bus could not be mapped\n", bus->name);
		return false;
	}
	if (bus->cmu) {
		uint32_t div = bus->div ? rd(bus->cmu, bus->div) : 0;

		say("%s: USI mode %x (2 is SPI), CMU mux %x, divider %x (%u MHz / %u = %u MHz, SCLK a quarter of it), gates %x %x "
		    "%x %x, Q-channel %x\n", bus->name, *(volatile uint32_t *)bus->usi, bus->mux ? rd(bus->cmu, bus->mux) : 0, div,
		    bus->ipclk_mhz, (div & 0xf) + 1, bus->ipclk_mhz / ((div & 0xf) + 1),
		    bus->ngates > 0 ? rd(bus->cmu, bus->gates[0]) : 0, bus->ngates > 1 ? rd(bus->cmu, bus->gates[1]) : 0,
		    bus->ngates > 2 ? rd(bus->cmu, bus->gates[2]) : 0, bus->ngates > 3 ? rd(bus->cmu, bus->gates[3]) : 0,
		    bus->qch ? rd(bus->cmu, bus->qch) : 0);
	}
	if (bus->pins) {
		say("%s: the pins' CON %x PUD %x DAT %x\n", bus->name, *(volatile uint32_t *)bus->pins,
		    *(volatile uint32_t *)(bus->pins + 8), *(volatile uint32_t *)(bus->pins + 4));
	}
	return true;
}

void
hakios_exynos_spi_power(struct hakios_exynos_spi *bus)
{
	for (uint32_t i = 0; bus->cmu && i < bus->ngates; i++) {
		wr(bus->cmu, bus->gates[i], rd(bus->cmu, bus->gates[i]) | CMU_GATE_MANUAL | CMU_GATE_ON);
	}
	if (bus->cmu && bus->qch) {
		wr(bus->cmu, bus->qch, rd(bus->cmu, bus->qch) | 3);
	}
	if (bus->cmu && bus->div && bus->div_ratio <= 0xf) {
		uint64_t deadline = deadline_us(1000);

		wr(bus->cmu, bus->div, (rd(bus->cmu, bus->div) & ~0xfu) | bus->div_ratio);
		while ((rd(bus->cmu, bus->div) & CMU_DIV_BUSY) && mach_absolute_time() < deadline) {
		}
	}
	*(volatile uint32_t *)bus->usi = USI_MODE_SPI;
	if (bus->pins) {
		uint32_t con = *(volatile uint32_t *)bus->pins;

		if ((con & bus->pins_mask) != bus->pins_want) {
			*(volatile uint32_t *)bus->pins = (con & ~bus->pins_mask) | bus->pins_want;
		}
		*(volatile uint32_t *)(bus->pins + 8) = (*(volatile uint32_t *)(bus->pins + 8) & ~bus->pud_mask) | bus->pud_want;
	}
}

/* Samsung's flush_fifo(): the channels off, the controller reset while both FIFOs empty, then out of reset */
static void
flush(struct hakios_exynos_spi *bus)
{
	vm_offset_t r = bus->regs;
	uint32_t ch = rd(r, CH_CFG) & ~(CH_TXCH_ON | CH_RXCH_ON);
	uint64_t deadline = deadline_us(1000);

	wr(r, PACKET_CNT, 0);
	wr(r, CH_CFG, ch);
	wr(r, CH_CFG, ch | CH_SW_RST);
	while (tx_level(bus, rd(r, STATUS)) && mach_absolute_time() < deadline) {
	}
	while (rx_level(bus, rd(r, STATUS)) && mach_absolute_time() < deadline) {
		(void)rd(r, RX_DATA);
	}
	wr(r, CH_CFG, ch);
	wr(r, PENDING_CLR, PND_ALL);
	wr(r, PENDING_CLR, 0);
}

void
hakios_exynos_spi_reset(struct hakios_exynos_spi *bus)
{
	vm_offset_t r = bus->regs;
	uint32_t ch = 0;

	wr(r, USI_CON, 0);              /* USI_RESET, active high and 1 out of reset: cleared before any transfer */
	wr(r, SLAVE_SEL, SLAVE_SIG_INACT);
	wr(r, INT_EN, 0);
	wr(r, MODE_CFG, 0);
	wr(r, PACKET_CNT, 0);
	wr(r, PENDING_CLR, PND_ALL);
	wr(r, PENDING_CLR, 0);
	wr(r, SWAP_CFG, 0);             /* 8-bit words: no swapping, whatever the device tree's swap-mode */
	if (bus->mode & 2) {
		ch |= CH_CPOL;
	}
	if (bus->mode & 1) {
		ch |= CH_CPHA;
	}
	wr(r, CH_CFG, ch);              /* master (SLAVE clear), the channels off */
	wr(r, MODE_CFG, MODE_TRAILCNT); /* byte-wide channel and bus, no DMA, the longest trailing count */
	wr(r, FB_CLK, bus->fb_delay & 3);
	flush(bus);
}

void
hakios_exynos_spi_select(struct hakios_exynos_spi *bus, bool on)
{
	wr(bus->regs, SLAVE_SEL, on ? 0 : SLAVE_SIG_INACT);
}

/* P1598: FIFO level is a count, not a boolean. The sole reader may
 * consume up to the observed count; each packet is <= half the FIFO.
 * An implausible count falls back to the original single-byte read. */
static inline uint32_t p1598_spi_batch(uint32_t level,uint32_t remaining,uint32_t capacity){
    if(level>capacity)level=1;
    return level<remaining?level:remaining;
}
static uint64_t p1598_spi_calls,p1598_spi_bytes,p1598_spi_polls,p1598_spi_saved,p1598_spi_ticks,p1598_spi_errors;
void hakios_p1598_spi_report(uint64_t at,int (*say)(const char *,...));
void hakios_p1598_spi_report(uint64_t at,int (*say)(const char *,...)){
    say("p1598-spi: at=%llu calls=%llu bytes=%llu polls=%llu saved=%llu ticks=%llu errors=%llu scope=cumulative_all_spi_wall_not_cpu\n",
        (unsigned long long)at,(unsigned long long)__atomic_load_n(&p1598_spi_calls,__ATOMIC_RELAXED),
        (unsigned long long)__atomic_load_n(&p1598_spi_bytes,__ATOMIC_RELAXED),(unsigned long long)__atomic_load_n(&p1598_spi_polls,__ATOMIC_RELAXED),
        (unsigned long long)__atomic_load_n(&p1598_spi_saved,__ATOMIC_RELAXED),(unsigned long long)__atomic_load_n(&p1598_spi_ticks,__ATOMIC_RELAXED),
        (unsigned long long)__atomic_load_n(&p1598_spi_errors,__ATOMIC_RELAXED));
}
/* Fixed controller PA, not a pointer to a live bus. First 125s only. */
struct p1599_spi_row {uint64_t key,calls,bytes,polls,saved,ticks,errors;};
static struct p1599_spi_row p1599_spi[8];
static uint64_t p1599_spi_drop;
void hakios_p1599_spi_report(uint64_t at,int (*say)(const char *,...));
void hakios_p1599_spi_report(uint64_t at,int (*say)(const char *,...)){
    for(unsigned i=0;i<8;i++){
        struct p1599_spi_row *b=&p1599_spi[i];uint64_t key=__atomic_load_n(&b->key,__ATOMIC_ACQUIRE);
        if(!key)continue;
        say("p1599-spi-bus: at=%llu pa=%llx calls=%llu bytes=%llu polls=%llu saved=%llu ticks=%llu errors=%llu scope=cumulative_wall_not_cpu\n",
            (unsigned long long)at,(unsigned long long)key,(unsigned long long)__atomic_load_n(&b->calls,__ATOMIC_RELAXED),
            (unsigned long long)__atomic_load_n(&b->bytes,__ATOMIC_RELAXED),(unsigned long long)__atomic_load_n(&b->polls,__ATOMIC_RELAXED),
            (unsigned long long)__atomic_load_n(&b->saved,__ATOMIC_RELAXED),(unsigned long long)__atomic_load_n(&b->ticks,__ATOMIC_RELAXED),
            (unsigned long long)__atomic_load_n(&b->errors,__ATOMIC_RELAXED));
    }
    say("p1599-spi-coverage: at=%llu dropped=%llu scope=bounded_controller_keys\n",(unsigned long long)at,(unsigned long long)__atomic_load_n(&p1599_spi_drop,__ATOMIC_RELAXED));
}
static void p1598_spi_note(uint64_t key,uint64_t start,uint32_t len,uint64_t polls,uint64_t saved,bool failed){
    if(start>=125ull*26000000ull)return;
    __atomic_fetch_add(&p1598_spi_calls,1,__ATOMIC_RELAXED);
    __atomic_fetch_add(&p1598_spi_bytes,len,__ATOMIC_RELAXED);
    __atomic_fetch_add(&p1598_spi_polls,polls,__ATOMIC_RELAXED);
    __atomic_fetch_add(&p1598_spi_saved,saved,__ATOMIC_RELAXED);
    __atomic_fetch_add(&p1598_spi_ticks,mach_absolute_time()-start,__ATOMIC_RELAXED);
    __atomic_fetch_add(&p1598_spi_errors,(unsigned)failed,__ATOMIC_RELAXED);
    if(key)for(unsigned i=0;i<8;i++){
        struct p1599_spi_row *b=&p1599_spi[i];uint64_t old=__atomic_load_n(&b->key,__ATOMIC_ACQUIRE);
        if(!old){uint64_t zero=0;if(__atomic_compare_exchange_n(&b->key,&zero,key,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))old=key;else old=zero;}
        if(old!=key)continue;
        __atomic_fetch_add(&b->calls,1,__ATOMIC_RELAXED);__atomic_fetch_add(&b->bytes,len,__ATOMIC_RELAXED);
        __atomic_fetch_add(&b->polls,polls,__ATOMIC_RELAXED);__atomic_fetch_add(&b->saved,saved,__ATOMIC_RELAXED);
        __atomic_fetch_add(&b->ticks,mach_absolute_time()-start,__ATOMIC_RELAXED);__atomic_fetch_add(&b->errors,(unsigned)failed,__ATOMIC_RELAXED);return;
    }
    __atomic_fetch_add(&p1599_spi_drop,1,__ATOMIC_RELAXED);
}

extern unsigned hakios_p1568_requested(void);
static uint64_t p1601_spi_empty,p1601_spi_final_saved;
static uint64_t p1603_spi_gaps,p1603_spi_gap_ticks;
static uint64_t p1603_spi_gap_end(uint64_t now,uint64_t deadline,unsigned streak,unsigned count){
    /* One microsecond on the exact 26MHz S9 counter, at most 8 times
     * per half-FIFO. No scheduler sleep, CS change or deadline extension. */
    if(streak<4 || count>=8 || deadline<=now || deadline-now<1300ull)return now;
    return now+26ull;
}
void hakios_p1603_spi_report(uint64_t at,int (*say)(const char *,...));
void hakios_p1603_spi_report(uint64_t at,int (*say)(const char *,...)){
    say("p1603-spi: at=%llu gaps=%llu gap_ticks=%llu scope=bounded_counter_spin_not_cpu_sleep\n",
        (unsigned long long)at,(unsigned long long)__atomic_load_n(&p1603_spi_gaps,__ATOMIC_RELAXED),
        (unsigned long long)__atomic_load_n(&p1603_spi_gap_ticks,__ATOMIC_RELAXED));
}
void hakios_p1601_spi_report(uint64_t at,int (*say)(const char *,...));
void hakios_p1601_spi_report(uint64_t at,int (*say)(const char *,...)){
    say("p1601-spi: at=%llu empty=%llu final_saved=%llu scope=hub_fifo_reads_not_cpu\n",
        (unsigned long long)at,(unsigned long long)__atomic_load_n(&p1601_spi_empty,__ATOMIC_RELAXED),
        (unsigned long long)__atomic_load_n(&p1601_spi_final_saved,__ATOMIC_RELAXED));
}
uint32_t
hakios_exynos_spi_transfer(struct hakios_exynos_spi *bus, const uint8_t *tx, uint8_t *rx, uint32_t len)
{
	vm_offset_t r = bus->regs;
	uint32_t done = 0;
    uint64_t start=mach_absolute_time(),polls=0,saved=0,empty=0,final_saved=0;
    bool hub=bus->regs_pa==0x13ac0000ull && hakios_p1568_requested();
    uint64_t gaps=0,gap_ticks=0;

	bus->transfers++;
	while (done < len) {
		uint32_t n = len - done, status = 0, got = 0;
        unsigned empty_streak=0,gap_count=0;
		uint64_t deadline;

		if (n > bus->fifo_bytes / 2) {
			n = bus->fifo_bytes / 2;        /* half the FIFO: the receive side never fills */
		}
		flush(bus);
		for (uint32_t i = 0; i < n; i++) {
			wr(r, TX_DATA, tx ? tx[done + i] : 0);
		}
		wr(r, CH_CFG, rd(r, CH_CFG) | CH_TXCH_ON | CH_RXCH_ON);
		/* 10 ms at most for a FIFO's worth: at 100 kHz, 32 bytes take 2.6 ms */
		for (deadline = deadline_us(10000);;) {
			status = rd(r, STATUS);
            polls++;
            if(hub){if(!rx_level(bus,status)){empty++;if(empty_streak<4)++empty_streak;}else empty_streak=0;}
			while (got < n && rx_level(bus, status)) {
                uint32_t batch=p1598_spi_batch(rx_level(bus,status),n-got,bus->fifo_bytes);
                for(uint32_t i=0;i<batch;i++){
                    uint8_t b=(uint8_t)rd(r,RX_DATA);
                    if(rx)rx[done+got]=b;
                    got++;
                }
                saved+=batch-1u;
                if(hub && got==n){saved++;final_saved++;break;}
				status = rd(r, STATUS);
                polls++;
			}
			if (got == n) {
				break;
			}
            uint64_t now=mach_absolute_time();
			if (now > deadline) {
				break;
			}
            if(hub){
                uint64_t until=p1603_spi_gap_end(now,deadline,empty_streak,gap_count);
                if(until>now){
                    uint64_t end;
                    do{end=mach_absolute_time();}while(end<until);
                    ++gap_count;++gaps;gap_ticks+=end-now;
                }
            }
		}
		wr(r, CH_CFG, rd(r, CH_CFG) & ~(CH_TXCH_ON | CH_RXCH_ON));
		if (got != n) {
			bus->errors++;
			bus->last_status = status ? status : 1;
			if (bus->errors <= 3) {
				printf("%s: spi transfer of %u bytes stopped at %u of a %u-byte load: CH_CFG %08x MODE_CFG %08x "
				    "SLAVE_SEL %08x STATUS %08x PACKET_CNT %08x USI_CON %08x\n", bus->name, len, done + got, n,
				    rd(r, CH_CFG), rd(r, MODE_CFG), rd(r, SLAVE_SEL), status, rd(r, PACKET_CNT), rd(r, USI_CON));
			}
			flush(bus);
            if(hub){__atomic_fetch_add(&p1601_spi_empty,empty,__ATOMIC_RELAXED);__atomic_fetch_add(&p1601_spi_final_saved,final_saved,__ATOMIC_RELAXED);__atomic_fetch_add(&p1603_spi_gaps,gaps,__ATOMIC_RELAXED);__atomic_fetch_add(&p1603_spi_gap_ticks,gap_ticks,__ATOMIC_RELAXED);}
            p1598_spi_note(bus->regs_pa,start,len,polls,saved,true);
			return bus->last_status;
		}
		done += n;
	}
    if(hub){__atomic_fetch_add(&p1601_spi_empty,empty,__ATOMIC_RELAXED);__atomic_fetch_add(&p1601_spi_final_saved,final_saved,__ATOMIC_RELAXED);__atomic_fetch_add(&p1603_spi_gaps,gaps,__ATOMIC_RELAXED);__atomic_fetch_add(&p1603_spi_gap_ticks,gap_ticks,__ATOMIC_RELAXED);}
    p1598_spi_note(bus->regs_pa,start,len,polls,saved,false);
	return 0;
}

void
hakios_exynos_spi_report(struct hakios_exynos_spi *bus, int (*say)(const char *, ...))
{
	vm_offset_t r = bus->regs;

	if (!r) {
		return;
	}
	say("%s: CH_CFG %08x MODE_CFG %08x SLAVE_SEL %08x INT_EN %08x STATUS %08x PACKET_CNT %08x SWAP_CFG %08x FB_CLK %08x "
	    "USI_CON %08x USI_OPTION %08x; %llu transfers, %llu errors\n", bus->name, rd(r, CH_CFG), rd(r, MODE_CFG),
	    rd(r, SLAVE_SEL), rd(r, INT_EN), rd(r, STATUS), rd(r, PACKET_CNT), rd(r, SWAP_CFG), rd(r, FB_CLK), rd(r, USI_CON),
	    rd(r, USI_OPTION), bus->transfers, bus->errors);
}
