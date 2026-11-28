// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#include <command.h>
#include <cyclic.h>
#include <init.h>

#include "lf1000_power.h"


DECLARE_GLOBAL_DATA_PTR;

int board_init(void)
{
	gd->bd->bi_arch_number = 0x4D3; //MACH_TYPE_DIDJ;
	gd->bd->bi_boot_params = 0x00000100;

	return 0;
}

int misc_init_r (void)
{
	static struct cyclic_info cyclic;
	cyclic_register(&cyclic, lf1000_power_task, 10 * 1000, "power");

	return 0;
}

int do_poweroff(struct cmd_tbl *cmdtp, int flag, int argc, char *const argv[])
{
	lf1000_power_latch(false);
	while (true)
		;

	return 0;
}

U_BOOT_CMD(poweroff, 1, 0, do_poweroff, "Power off the device", NULL);
