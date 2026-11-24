// SPDX-License-Identifier: GPL-2.0+
/*
 * ECID routines for LF1000
 *
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#include "mach/ecid.h"

    .thumb
    .syntax unified

    .global lf1000_ecid_init
    .type   lf1000_ecid_init,%function
lf1000_ecid_init:
    ldr     r0, =ECID_BASE
    ldr     r1, [r0, ECID_EC]
    ldr     r1, =ECID_EC_SET | ECID_EC_FENB
    str     r1, [r0, ECID_EC]
    movs    r2, #5
1:  subs    r2, #1
    bne     1b
    ldr     r2, =ECID_EC_SET
    bics    r1, r2
    str     r1, [r0, ECID_EC]
    ldr     r2, =ECID_EC_SEN
    orrs    r1, r2
    str     r1, [r0, ECID_EC]
    movs    r2, #5
1:  subs    r2, #1
    bne     1b
    ldr     r2, =ECID_EC_SEN
    bics    r1, r2
    str     r1, [r0, ECID_EC]
    mov     pc, lr

    .global lf1000_ecid_chipname
    .type   lf1000_ecid_chipname, %function
lf1000_ecid_chipname:
    ldr     r0, =ECID_BASE + ECID_CHIPNAME(0)
    mov     pc, lr
