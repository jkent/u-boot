// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#include <asm/io.h>
#include <cyclic.h>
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

static bool lf1000_power_poll(void)
{
	return !!(readl(ALIVE_BASE + ALIVE_GPIOREAD) & ALIVE_GPIO_VDDPWRTOGGLE);
}

void lf1000_power_task(struct cyclic_info *cyclic)
{
	(void) cyclic;

	static bool power_button_released;
	static u8 power_button_debounce;

	if (!power_button_released) {
		if (!lf1000_power_poll()) {
			if (++power_button_debounce >= 4) {
				power_button_released = true;
				power_button_debounce = 0;
			}
		} else {
			power_button_debounce = 0;
		}
	} else {
		if (lf1000_power_poll()) {
			if (++power_button_debounce >= 4) {
				lf1000_power_latch(false);
			}
		} else {
			power_button_debounce = 0;
		}
	}
}

