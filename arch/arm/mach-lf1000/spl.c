// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#include <asm/io.h>
#include <spl.h>

#include "lf1000_clock.h"
#include "mach/udc.h"
#include "mach/alive.h"


DECLARE_GLOBAL_DATA_PTR;

static struct {
	u8 boot_device;
} *boot_stash = (void *) CONFIG_SPL_TEXT_BASE + 508;

void board_init_f(ulong dummy)
{
	writel(ALIVE_PWRGATE_NPOWERGATING, ALIVE_BASE + ALIVE_PWRGATE);
	writel(0, ALIVE_BASE + ALIVE_GPIORST);
	writel(ALIVE_GPIO_VDDPWRON, ALIVE_BASE + ALIVE_GPIOSET);
	writel(0, ALIVE_BASE + ALIVE_GPIOSET);
	writel(0, ALIVE_BASE + ALIVE_PWRGATE);

	/* Disable UDC PHY to stop enumeration */
	writew(UDC_PCR_PCE, UDC_BASE + UDC_PCR);

	lf1000_clock_set_pll(0, 528750000);
	lf1000_clock_apply();
}

u32 spl_boot_device(void)
{
	return boot_stash->boot_device;
}

int spl_start_uboot(void)
{
	return 1;
}
