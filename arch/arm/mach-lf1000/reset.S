// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#include "mach/clkpwr.h"

    .syntax unified
    .thumb

    .global reset_cpu
reset_cpu:
    ldr     r0, =CLKPWR_BASE
    ldr     r1, [r0, #CLKPWR_PWRMODE]
    ldr     r2, =CLKPWR_PWRMODE_GPIOSWRSTENB | CLKPWR_PWRMODE_SWRST
    orrs    r1, r2
    str     r1, [r0, #CLKPWR_PWRMODE]
1:  b       1b
