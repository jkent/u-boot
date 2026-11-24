// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#include <config.h>

#include "mach/dma.h"
#include "mach/mcus.h"

    .syntax unified
    .arm

#ifdef CONFIG_SPL_BUILD
read_nand_raw:
/* Read a page from small bock nand
Inputs:
    r0 : dest ptr
    r1 : page number
Outputs:
    r0 : dest + bytes read
*/
    push    {r1-r5, lr}

    ldr     r4, =NAND_BASE
    ldr     r5, =MCUS_BASE
    ldr     r3, [r5, #MCUS_NFCONTROL]
    str     r3, [r5, #MCUS_NFCONTROL]   // clear irqpend

    mov     r2, #0
    strb    r2, [r4, #NAND_CMD]     // READ0 cmd
    strb    r2, [r4, #NAND_ADDR]    // COL1 addr
    tst     r3, #(1 << 4)
    beq     1f                      // is small block?

    strb    r2, [r4, #NAND_ADDR]    // COL2 addr

1:  strb    r1, [r4, #NAND_ADDR]    // ROW1 addr
    lsr     r1, #8
    strb    r1, [r4, #NAND_ADDR]    // ROW2 addr
    tst     r3, #(1 << 3)
    beq     1f                      // no extra row cycle?

    lsr     r1, #8
    strb    r1, [r4, #NAND_ADDR]    // ROW3 addr

1:  mov     r1, #512
    tst     r3, #(1 << 4)
    beq     1f                      // is small block?

    mov     r1, #2048
    movs    r2, #0x30
    strb    r2, [r4, #NAND_CMD]     // READSTART cmd

1:  ldr     r3, [r5, #MCUS_NFCONTROL]
    tst     r3, #MCUS_NFCONTROL_IRQPEND
    beq     1b

    // read data
    add     r1, r0
1:  ldr     r2, [r4, #NAND_DATA]
    str     r2, [r0], #4
    cmp     r0, r1
    bne     1b

    pop     {r1-r5, pc}
#endif

    .global lowlevel_init
lowlevel_init:
#ifdef CONFIG_SPL_BUILD
    mov     sp, #(1 << 20) /* early stack at 1 MiB */
    push    {r4, lr}

    ldr     r0, =DMA0_BASE
    ldr     r0, [r0, #DMA_DSTADDR]
    mov     r1, #1
    mov     r2, #16384
1:  bl      read_nand_raw
    add     r1, #1
    cmp     r2, r0
    bne     1b
    pop     {r4, pc}
#else
    mov     pc, lr
#endif
