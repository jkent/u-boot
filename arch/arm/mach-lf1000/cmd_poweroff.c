// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#include <command.h>

#include "lf1000_power.h"


int do_poweroff(struct cmd_tbl *cmdtp, int flag, int argc, char *const argv[])
{
	lf1000_power_latch(false);
	while (true)
		;

	return 0;
}
