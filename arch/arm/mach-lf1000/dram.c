// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#include <init.h>


DECLARE_GLOBAL_DATA_PTR;

int dram_init (void)
{
	gd->dram[0].start = CFG_SYS_SDRAM_BASE;
	gd->ram_size = get_ram_size((long *) CFG_SYS_SDRAM_BASE,
				    PHYS_SDRAM_1_SIZE);
	gd->dram[0].size = gd->ram_size;

	return 0;
}
