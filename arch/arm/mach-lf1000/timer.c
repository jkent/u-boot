// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#include <asm/io.h>
#include <asm/global_data.h>
#include <config.h>
#include <div64.h>
#include <time.h>
#include <linux/delay.h>

#include "mach/timer.h"


DECLARE_GLOBAL_DATA_PTR;

#define TIMER_CLOCK		1152043
#define COUNT_TO_USEC(x)	((x) * 1000000 / TIMER_CLOCK)
#define USEC_TO_COUNT(x)	((x) * TIMER_CLOCK / 1000000)
#define TICKS_PER_HZ		(TIMER_CLOCK / CONFIG_SYS_HZ)
#define TICKS_TO_HZ(x)		((x) / TICKS_PER_HZ)

#define TIMER_LOAD_VAL		0xffffffff
#define TIMER_NUM		4

/* read the 32-bit timer */
static ulong read_timer(void)
{
	writel(TIMER_CONTROL_LDCNT | TIMER_CONTROL_RUN | TIMER_CONTROL_SELTCLK(3),
			CFG_SYS_TIMERBASE + TIMER_CONTROL);
	return readl(CFG_SYS_TIMERBASE + TIMER_COUNT);
}

/* init timer register */
int timer_init(void)
{
	writel(TIMER_CLKENB_TCLKMODE | TIMER_CLKENB_CLKGENENB,
			CFG_SYS_TIMERBASE + TIMER_CLKENB);
	writel(TIMER_CLKGEN_CLKDIV(127) | TIMER_CLKGEN_CLKSRCSEL(1),
			CFG_SYS_TIMERBASE + TIMER_CLKGEN);
	writel(0, CFG_SYS_TIMERBASE + TIMER_COUNT);
	writel(TIMER_LOAD_VAL, CFG_SYS_TIMERBASE + TIMER_MATCH);
	writel(TIMER_CONTROL_RUN | TIMER_CONTROL_SELTCLK(3),
			CFG_SYS_TIMERBASE + TIMER_CONTROL);

	return 0;
}

/* converts the timer reading to U-Boot ticks	       */
/* the timestamp is the number of ticks since reset    */
static ulong get_timer_masked(void)
{
	ulong now = TICKS_TO_HZ(read_timer());

	if (now >= gd->arch.lastinc) {
		gd->arch.tbl += (now - gd->arch.lastinc);
	} else {
		gd->arch.tbl += (TICKS_TO_HZ(TIMER_LOAD_VAL)
				- gd->arch.lastinc) + now;
	}
	gd->arch.lastinc = now;

	return gd->arch.tbl;
}

/* timer without interrupts */
ulong get_timer(ulong base_ticks)
{
	return get_timer_masked() - base_ticks;
}

/* delay x useconds */
void __udelay(unsigned long usec)
{
	long tmo = USEC_TO_COUNT(usec);
	ulong now, last = read_timer();

	while (tmo > 0) {
		now = read_timer();
		if (now > last)
			tmo -= now - last;
		else
			tmo -= TIMER_LOAD_VAL - last + now;
		last = now;
	}
}

/*
 * This function is derived from PowerPC code (read timebase as long long).
 * On ARM it just returns the timer value.
 */
unsigned long long get_ticks(void)
{
	return get_timer(0);
}

/*
 * This function is derived from PowerPC code (timebase clock frequency).
 * On ARM it returns the number of timer ticks per second.
 */
ulong get_tbclk(void)
{
	return CONFIG_SYS_HZ;
}
