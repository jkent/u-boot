// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#pragma once

#define ALIVE_BASE (0xC0019000)

#define ALIVE_REG(x) (x)

#define ALIVE_PWRGATE                   ALIVE_REG(0x00)
    #define ALIVE_PWRGATE_NPOWERGATING  (1 << 0)
#define ALIVE_GPIORST                   ALIVE_REG(0x04)
#define ALIVE_GPIOSET                   ALIVE_REG(0x08)
#define ALIVE_GPIOREAD                  ALIVE_REG(0x0C)
    #define ALIVE_GPIO_VDDPWRTOGGLE     (1 << 8)
    #define ALIVE_GPIO_VDDPWRON         (1 << 7)
    #define ALIVE_GPIO(n)               (1 << n)
#define ALIVE_GPIOSCRATCHRST            ALIVE_REG(0x10)
#define ALIVE_GPIOSCRATCHSET            ALIVE_REG(0x14)
#define ALIVE_GPIOSCRATCREAD            ALIVE_REG(0x18)
