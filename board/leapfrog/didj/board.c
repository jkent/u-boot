// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#include <init.h>


DECLARE_GLOBAL_DATA_PTR;

int board_init (void)
{
	gd->bd->bi_arch_number = 0x4D3; //MACH_TYPE_DIDJ;
	gd->bd->bi_boot_params = 0x00000100;

	return 0;
}

int misc_init_r (void)
{
	return 0;
}
