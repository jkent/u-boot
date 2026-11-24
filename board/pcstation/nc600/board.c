// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#include <env.h>
#include <init.h>
#include <asm/io.h>
#include <asm/mach-types.h>

#include "lf1000_ecid.h"
#include "mach/ecid.h"
#include "mach/mcus.h"


DECLARE_GLOBAL_DATA_PTR;

int board_init (void)
{
	gd->bd->bi_arch_number = 0x4D3; //MACH_TYPE_DIDJ;
	gd->bd->bi_boot_params = 0x00000100;

	return 0;
}

int misc_init_r (void)
{
	lf1000_ecid_init();

#ifdef CONFIG_DRIVER_DM9000
	// set static 1 bus width to 16-bit
	u32 tmp = readl(MCUS_BASE + MCUS_BW);
	tmp &= ~MCUS_BW_MASK(1);
	tmp |= MCUS_BW_16BIT(1);
	writel(tmp, MCUS_BASE + MCUS_BW);

	uchar enetaddr[6];
	if (!eth_env_get_enetaddr("ethaddr", enetaddr)) {
		u32 ecid0 = readl(ECID_BASE + ECID_ID(0));
		u32 ecid1 = readl(ECID_BASE + ECID_ID(1));
		printf("ethaddr not set, using ecid\n");
		enetaddr[0] = 0x02; /* locally administered */
		enetaddr[1] = ecid1 & 0xff;
		enetaddr[2] = (ecid0 & 0xff000000) >> 24;
		enetaddr[3] = (ecid0 & 0x00ff0000) >> 16;
		enetaddr[4] = (ecid0 & 0x0000ff00) >> 8;
		enetaddr[5] = (ecid0 & 0x000000ff);
		eth_env_set_enetaddr("ethaddr", enetaddr);
	}
#endif

	return 0;
}

int dram_init (void)
{
	gd->dram[0].start = CFG_SYS_SDRAM_BASE;
	gd->ram_size = get_ram_size((long *) CFG_SYS_SDRAM_BASE,
				    PHYS_SDRAM_1_SIZE);
	gd->dram[0].size = gd->ram_size;

	return 0;
}
