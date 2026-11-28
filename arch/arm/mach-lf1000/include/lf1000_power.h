// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#pragma once

#include <cyclic.h>
#include <stdbool.h>


void lf1000_power_latch(bool value);
bool lf1000_power_poll(void);
void lf1000_power_task(struct cyclic_info *cyclic);
