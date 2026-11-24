// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#pragma once

#define GPIOA_BASE (0xC000A000)
#define GPIOB_BASE (0xC000A040)
#define GPIOC_BASE (0xC000A080)
#define GPIO_BASE(x) (0xC000A000 + (x) * 0x40)

#define GPIO_REG(x) (x)

#define GPIO_OUT                        GPIO_REG(0x00)
#define GPIO_OUTENB                     GPIO_REG(0x04)
#define GPIO_DETMODEL                   GPIO_REG(0x08)
#define GPIO_DETMODEH                   GPIO_REG(0x0C)
#define GPIO_INTENB                     GPIO_REG(0x10)
#define GPIO_DET                        GPIO_REG(0x14)
#define GPIO_DET_MASK                   (3)
#define GPIO_DET_LOW_LEVEL              (0)
#define GPIO_DET_HIGH_LEVEL             (1)
#define GPIO_DET_FALLING_EDGE           (2)
#define GPIO_DET_RISING_EDGE            (3)
#define GPIO_PAD                        GPIO_REG(0x18)
#define GPIO_PUENB                      GPIO_REG(0x1C)
#define GPIO_ALTFNL                     GPIO_REG(0x20)
#define GPIO_ALTFNH                     GPIO_REG(0x24)
#define GPIO_ALTFN_MASK                 (3)
#define GPIO_ALTFN_GPIO                 (0)
#define GPIO_ALTFN_ALTFN1               (1)
#define GPIO_ALTFN_ALTFN2               (2)
