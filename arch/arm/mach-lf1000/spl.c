// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#include <mapmem.h>
#include <spl.h>

#include "lf1000_clock.h"


struct spl_stash {
	void *entry_address;
};

struct spl_stash spl_stash __section(".data");

void board_init_f(ulong dummy)
{
	lf1000_clock_set_pll(0, 528750000);
	lf1000_clock_apply();
}

u32 spl_boot_device(void)
{
	u32 boot_device;

	if (spl_stash.entry_address == NULL) {
		boot_device = BOOT_DEVICE_NAND;
	} else {
		boot_device = BOOT_DEVICE_UART;
	}

	return boot_device;
}

static int spl_uart_load_image(struct spl_image_info *spl_image,
			       struct spl_boot_device *bootdev)
{
	spl_image->os = IH_OS_U_BOOT;
	spl_image->load_addr = (ulong) spl_stash.entry_address;
	spl_image->entry_point = (ulong) spl_stash.entry_address;
	return 0;
}

SPL_LOAD_IMAGE_METHOD("UART", 0, BOOT_DEVICE_UART, spl_uart_load_image);
