// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#include <asm/io.h>
#include <stdbool.h>

#include "mach/alive.h"


void lf1000_power_latch(bool value)
{
	writel(ALIVE_PWRGATE_NPOWERGATING, ALIVE_BASE + ALIVE_PWRGATE);
	if (value) {
		writel(0, ALIVE_BASE + ALIVE_GPIORST);
		writel(ALIVE_GPIO_VDDPWRON, ALIVE_BASE + ALIVE_GPIOSET);
	} else {
		writel(0, ALIVE_BASE + ALIVE_GPIOSET);
		writel(ALIVE_GPIO_VDDPWRON, ALIVE_BASE + ALIVE_GPIORST);
	}
	writel(0, ALIVE_BASE + ALIVE_PWRGATE);
}
