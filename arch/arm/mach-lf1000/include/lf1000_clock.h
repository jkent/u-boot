// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#pragma once

#include <inttypes.h>


void lf1000_clock_init(void);
u32 lf1000_clock_get_pll(int pll);
u32 lf1000_clock_set_pll(int pll, u32 fout_desired);
void lf1000_clock_apply(void);
