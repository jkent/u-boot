// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#pragma once

#define TIMER0_BASE (0xC0001800)
#define TIMER1_BASE (0xC0001880)
#define TIMER2_BASE (0xC0001900)
#define TIMER3_BASE (0xC0001980)
#define TIMER4_BASE (0xC0001A00)
#define TIMER_BASE(x) (0xC0001800 + (x) * 0x80)

#define TIMER_REG(x) (x)

#define TIMER_COUNT                     TIMER_REG(0x00)
#define TIMER_MATCH                     TIMER_REG(0x04)
#define TIMER_CONTROL                   TIMER_REG(0x08)
#define TIMER_CONTROL_LDCNT             (1 << 6)
#define TIMER_CONTROL_INTPEND           (1 << 5)
#define TIMER_CONTROL_INTENB            (1 << 4)
#define TIMER_CONTROL_RUN               (1 << 3)
#define TIMER_CONTROL_WENB              (1 << 2)
#define TIMER_CONTROL_SELTCLK(n)        ((n) << 0)
#define TIMER_CLKENB                    TIMER_REG(0x40)
#define TIMER_CLKENB_TCLKMODE           (1 << 3)
#define TIMER_CLKENB_CLKGENENB          (1 << 2)
#define TIMER_CLKGEN                    TIMER_REG(0x44)
#define TIMER_CLKGEN_CLKDIV(n)          ((n) << 4)
#define TIMER_CLKGEN_CLKSRCSEL(n)       ((n) << 1)
