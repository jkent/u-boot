// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#include <linux/linkage.h>


#ifndef CONFIG_SPL_BUILD

_start:
	ARM_VECTORS

#else

#include "mach/alive.h"
#include "mach/dma.h"
#include "mach/gpio.h"
#include "mach/mcus.h"
#include "mach/uart.h"

	.arm
	.syntax unified

_start:
	/* switch to SVC32 with IRQs and FIQs disabled */
	msr     cpsr, #0xD3

	/* invalidtate ICache */
	mcr	p15, 0, r0, c7, c5, 0		/* ICIALLU */

	/* initialize SCTLR with ICache enabled */
	mov	r0, #0x00051000			/* SCTLR */
	mcr	p15, 0, r0, c1, c0, 0

	mov	r8, #(16<<10)			/* SPL Size */
	ldr	r9, =CONFIG_SPL_TEXT_BASE	/* Relocation */

	/* switch to Thumb mode */
	adr	r0, thumb_start + 1
	blx	r0

	/* invalidtate ICache */
	mcr	p15, 0, r0, c7, c5, 0		/* ICIALLU */

	/* jump into loaded code */
	bl	reset

	.thumb
thumb_start:
	/* setup SVC32 stack */
	mov	sp, r9
	push	{lr}

	/* configure UART, 8n1 19200 baud */
	ldr	r7, =GPIOA_BASE
	movs	r0, #1
	lsls	r0, #16				/* GPIOA8 ALTFN1 */
	str	r0, [r7, #GPIO_ALTFNL]
	ldr	r6, =UART0_BASE
	ldr	r0, =0x272
	str	r0, [r6, #UART_CLKGEN]
	ldr	r0, =UART_UCON_TRANSMODE_INTPOLL | UART_UCON_RECVMODE_INTPOLL
	strh	r0, [r6, #UART_UCON]
	movs	r0, #11
	strh	r0, [r6, #UART_BRD]

	/* DMA0 tells us how much data has been loaded already */
	ldr	r7, =DMA0_BASE
	ldr	r0, [r7, #DMA_DSTADDR]
	mov	r12, r0

	/* prepare boot_stash pointer */
	movs	r2, #127
	lsls	r2, #2

	/* check if we've booted via UART or NAND */
	ldr	r7, =MCUS_BASE
	ldr	r0, [r7, #MCUS_NFCONTROL]
	movs	r1, #MCUS_NFCONTROL_NFBOOTENB
	tst	r0, r1
	beq	uart_boot

nand_boot:
	movs	r0, #4				/* BOOT_DEVICE_NAND */
	strb	r0, [r2]			/* boot_stash->boot_device */
	movs	r0, #1
	mov	r1, r8
	movs	r6, #0xAC
	lsls	r6, #24				/* NAND_BASE */
1:	bl	nand_read_page_raw
	adds	r0, #1
	cmp	r12, r1
	bne	1b
	b	relocate

uart_boot:
	movs	r0, #7				/* BOOT_DEVICE_UART */
	strb	r0, [r2]			/* boot_stash->boot_device */
	cmp	r8, r12
	beq	relocate

	/* send a character to alert were waiting */
	movs	r0, #'U'
	bl	uart_write_byte

	/* set baudrate to 115200 */
	movs	r0, #1
	strh	r0, [r6, #UART_BRD]

uart_loop:
	bl	uart_read_byte
	cmp	r0, #'U'
	bne	thumb_start
	bl	uart_read_byte

2:	/* command to switch to 1500000 baud */
	cmp	r0, #'f'
	bne	2f

	movs	r0, #0x70
	str	r0, [r6, #UART_CLKGEN]

	b	uart_loop

2:	/* command to write memory */
	cmp	r0, #'w'
	bne	thumb_start

	mov	r0, r12
	mov	r1, r8
	subs	r1, r0
	bl	uart_read_bytes

	ldr	r0, =0x272
	str	r0, [r6, #UART_CLKGEN]

relocate:
	movs	r0, #0
	mov	r1, r9
1:	ldmia	r0!, {r2-r5}
	stmia	r1!, {r2-r5}
	cmp	r0, r8
	bne	1b

	pop	{pc}

nand_read_page_raw:
/* Reads a raw page from NAND and updates buf ptr
 * Inputs:
 *	r0 : page
 *	r6 : NAND_BASE
 *	r7 : MCUS_BASE
 *	r12 : addr ptr
 * Outputs:
 *	r12 : addr ptr + page size
 */
	push	{r0-r5, lr}

	ldr	r3, [r7, #MCUS_NFCONTROL]
	str	r3, [r7, #MCUS_NFCONTROL]	/* clear irqpend */

	movs	r1, #0
	strb	r1, [r6, #NAND_CMD]		/* READ0 command */
	strb	r1, [r6, #NAND_ADDR]		/* column 1 */
	movs	r2, #(1 << 4)
	tst	r2, r3
	beq	1f				/* is small block? */

	strb	r1, [r6, #NAND_ADDR]		/* column 2 */

1:	strb	r0, [r6, #NAND_ADDR]		/* row 1 */
	lsrs	r0, #8
	strb	r0, [r6, #NAND_ADDR]		/* row 2 */
	movs	r2, #(1 << 3)
	tst	r2, r3
	beq	1f				/* no extra row cycle? */

	lsrs	r0, #8
	strb	r0, [r6, #NAND_ADDR]		/* row 3 */

1:	movs	r0, #1
	lsls	r1, r0, #9			/* 512 page */
	movs	r2, #(1 << 4)
	tst	r2, r3
	beq	1f				/* is small block? */

	lsls	r1, r0, #11			/* 2048 page */
	movs	r4, #0x30
	strb	r4, [r6, #NAND_CMD]		/* READSTART command */

1:	lsls	r2, r0, #15			/* MCUS_NCCONTORL_IRQPEND */
1:	ldr	r3, [r7, #MCUS_NFCONTROL]
	tst	r2, r3
	beq	1b

	mov	r0, r12
	add	r12, r1
1:	ldr	r2, [r6, #NAND_DATA]
	ldr	r3, [r6, #NAND_DATA]
	ldr	r4, [r6, #NAND_DATA]
	ldr	r5, [r6, #NAND_DATA]
	stmia	r0!, {r2-r5}
	cmp	r0, r12
	bne	1b

	pop	{r0-r5, pc}

uart_read_byte:
/* Blocking read byte from UART0
 * Inputs:
 *	r6 : UART_BASE
 * Outputs:
 *	r0 : rx byte
 */
	push	{r1, lr}

	movs	r0, #UART_TRSTATUS_RXREADY
1:	ldr	r1, [r6, #UART_TRSTATUS]
	tst	r0, r1
	beq	1b
	ldrb	r0, [r6, #UART_RHB]

1:	pop	{r1, pc}

uart_read_bytes:
/* Blocking read N bytes from UART0
 * Inputs:
 *	r0 : buf ptr
 *	r1 : length
 *	r6 : UART_BASE
 * Outputs:
 *	None
 */
	push	{r0-r2, lr}

	movs	r2, r0
1:	bl	uart_read_byte
	strb	r0, [r2]
	adds	r2, #1
	subs	r1, #1
	bne	1b

	pop	{r0-r2, pc}

uart_write_byte:
/* Blocking byte write to UART0
 * Inputs:
 *	r0 : byte
 *	r6 : UART_BASE
 * Outputs:
 *	None
 */
	push	{r1-r2, lr}

	strb	r0, [r6, #UART_THB]
	movs	r1, #UART_TRSTATUS_TXDONE | UART_TRSTATUS_TXEMPTY
1:	ldrh	r2, [r6, #UART_TRSTATUS]
	ands	r2, r1
	cmp	r2, r1
	bne	1b

	pop	{r1-r2, pc}

	.ltorg

	.org	508
	.word	0				/* boot_stash */

	.balign 512
	.syntax divided
	.arm
#endif
