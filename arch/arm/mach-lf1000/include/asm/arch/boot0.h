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
	b	start
	.word	0
start:
	mov	r0, #0x00051000
	mcr	p15, 0, r0, c1, c0, 0

	/* switch to Thumb mode */
	ldr	lr, =thumb_start + 1
	bx	lr

	.thumb
thumb_start:
	/* setup SVC32 stack */
	movs	r0, #1
	lsls	r0, #20
	mov	sp, r0

	push	{lr}

	/* latch power */
	ldr	r7, =ALIVE_BASE
	movs	r0, #ALIVE_PWRGATE_NPOWERGATING
	str	r0, [r7, #ALIVE_PWRGATE]
	movs	r1, #0
	str	r1, [r7, #ALIVE_GPIORST]
	movs	r0, #ALIVE_GPIO_VDDPWRON
	str	r0, [r7, #ALIVE_GPIOSET]
	str	r1, [r7, #ALIVE_PWRGATE]

	/* (re)configure UART */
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
	mov	r8, r0

	/* check if we've booted via UART or NAND */
	ldr	r7, =MCUS_BASE
	ldr	r0, [r7, #MCUS_NFCONTROL]
	movs	r1, #MCUS_NFCONTROL_NFBOOTENB
	tst	r0, r1
	beq	uart_boot

nand_boot:
	movs	r0, #1
	lsls	r1, r0, #14			/* 16 KiB */
	movs	r6, #0xAC
	lsls	r6, #24				/* NAND_BASE */
1:	bl	nand_read_page_raw
	adds	r0, #1
	cmp	r8, r1
	bne	1b
	blx	reset

uart_boot:
	movs	r1, #UART_ESTATUS_BREAK_DETECT
1:	ldrh	r0, [r6, #UART_ESTATUS]
	tst	r0, r1
	bne	1b
	ldrh	r0, [r6, #UART_RHB]

	/* send a character to alert our presence */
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

2:	/* command to set the addr pointer */
	cmp	r0, #'a'
	bne	2f
	bl	uart_read_u32le
	mov	r8, r0
	movs	r1, #0
	str	r0, [r1, #4]
	b	uart_loop

2:	/* command to exit loop and continue */
	cmp	r0, #'e'
	bne	2f
	blx	reset

2:	/* command to switch to 1.5 megabaud */
	cmp	r0, #'f'
	bne	2f
	movs	r0, #0x70
	str	r0, [r6, #UART_CLKGEN]
	movs	r0, #1
	strh	r0, [r6, #UART_BRD]
	b	uart_loop

2:	/* command to write memory */
	cmp	r0, #'w'
	bne	uart_loop
	bl	uart_read_u16le
	adds	r1, r0, #1
	mov	r0, r8
	add	r8, r1
	bl	uart_read_bytes
	movs	r2, #0
	bl	crc32
	bl	uart_write_u32le
	b	uart_loop

nand_read_page_raw:
/* Reads a raw page from NAND and updates buf ptr
 * Inputs:
 *	r0 : page
 *	r6 : NAND_BASE
 *	r7 : MCUS_BASE
 *	r8 : addr ptr
 * Outputs:
 *	r8 : addr ptr + page size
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

	mov	r0, r8
	add	r8, r1
1:	ldr	r2, [r6, #NAND_DATA]
	ldr	r3, [r6, #NAND_DATA]
	ldr	r4, [r6, #NAND_DATA]
	ldr	r5, [r6, #NAND_DATA]
	stmia	r0!, {r2-r5}
	cmp	r0, r8
	bne	1b

	pop	{r0-r5, pc}

uart_read_byte:
/* Blocking read byte from UART0
 * Special case: on error, boot0 restarts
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

	ldrh	r1, [r6, #UART_ESTATUS]
	ldrb	r0, [r6, #UART_RHB]
	cmp	r1, #0
	beq	1f

	bl	thumb_start

1:	pop	{r1, pc}

uart_read_bytes:
/* Blocking read N bytes from UART0
 * Inputs:
 *	r0 : buf ptr
 *	r1 : length
 *	r5 : UART_BASE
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

uart_read_u16le:
/* Blocking read u16le from UART0
 * Inputs:
 *	r6 : UART_BASE
 * Outputs:
 *	r0 : value
 */
	push	{r1, lr}

	bl	uart_read_byte
	movs	r1, r0
	bl	uart_read_byte
	lsls	r0, #8
	orrs	r0, r1

	pop	{r1, pc}

uart_read_u32le:
/* Blocking read u32le from UART0
 * Inputs:
 *	r6 : UART_BASE
 * Outputs:
 *	r0 : value
 */
	push	{r1-r2, lr}

	bl	uart_read_byte
	movs	r2, r0
	bl	uart_read_byte
	lsls	r1, r0, #8
	orrs	r2, r1
	bl	uart_read_byte
	lsls	r1, r0, #16
	orrs	r2, r1
	bl	uart_read_byte
	lsls	r1, r0, #24
	orrs	r2, r1
	movs	r0, r2

	pop	{r1-r2, pc}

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

uart_write_u32le:
/* Blocking write u32le to UART0
 * Inputs:
 *	r0 : value
 *	r6 : UART_BASE
 * Outputs:
 *	None
 */
	push	{r0, lr}

	bl	uart_write_byte
	lsrs	r0, #8
	bl	uart_write_byte
	lsrs	r0, #8
	bl	uart_write_byte
	lsrs	r0, #8
	bl	uart_write_byte

	pop	{r0, pc}

crc32:
/* CRC32 over N bytes
 * Inputs:
 *	r0 : buf ptr
 *	r1 : length
 *	r2 : initial CRC32
 * Outputs:
 *	r0 : final CRC32
 */
	push	{r1-r6, lr}
	mvns	r2, r2
	ldr	r4, =0xEDB88320

1:	cmp	r1, #0
	beq	4f
	ldrb	r5, [r0]
	adds	r0, #1
	eors	r2, r5
	movs	r6, #8

2:	lsrs	r2, #1
	bcc	3f
	eors	r2, r4

3:	subs	r6, #1
	bne	2b
	subs	r1, #1
	b	1b

4:	mvns	r0, r2
	pop	{r1-r6, pc}

	.ltorg

	.balign 512
	.syntax divided
	.arm

ENTRY(save_boot_params)
	ldr	r0, =spl_stash
	mov	r1, #0
	ldr	r2, [r1, #4]
	str	r2, [r0, #0]
	b	save_boot_params_ret
ENDPROC(save_boot_params)

#endif
