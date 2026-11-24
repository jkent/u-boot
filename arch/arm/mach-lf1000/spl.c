// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#include <spl.h>

#include "lf1000_clock.h"
#include "lf1000_power.h"


void board_init_f(ulong dummy)
{
	lf1000_power_latch(true);
	//lf1000_clock_set_pll(0, 528750000);
	//lf1000_clock_apply();
}

u32 spl_boot_device(void)
{
	u32 boot_device = BOOT_DEVICE_NAND;

	return boot_device;
}
