// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#pragma once

#define UART0_BASE (0xC0016000)
#define UART1_BASE (0xC0016080)
#define UART2_BASE (0xC0016800)
#define UART3_BASE (0xC0016880)
#define UART_BASE(x) \
        ((x < 2) ? 0xC0016000 + (x) * 0x80 : 0xC0016800 + ((x) - 2) * 0x80)

#define UART_REG(x) (x)

#define UART_LCON                           UART_REG(0x00)
    #define UART_LCON_SYNC_PENDCLR          (1 << 7)
    #define UART_LCON_PARITY_NONE           (0 << 3)
    #define UART_LCON_STOPBIT_1             (0 << 2)
    #define UART_LCON_STOPBIT_2             (1 << 2)
    #define UART_LCON_WORD_LEN_5            (0 << 0)
    #define UART_LCON_WORD_LEN_6            (1 << 0)
    #define UART_LCON_WORD_LEN_7            (2 << 0)
    #define UART_LCON_WORD_LEN_8            (3 << 0)

#define UART_UCON                           UART_REG(0x02)
    #define UART_UCON_TX_INT                (1 << 9)
    #define UART_UCON_RX_INT                (1 << 8)
    #define UART_UCON_RX_TIMEOUT            (1 << 7)
    #define UART_UCON_TRANSMODE_MASK        (3 << 2)
    #define UART_UCON_TRANSMODE_DISABLE     (0 << 2)
    #define UART_UCON_TRANSMODE_INTPOLL     (1 << 2)
    #define UART_UCON_TRANSMODE_DMA         (2 << 2)
    #define UART_UCON_RECVMODE_MASK         (3 << 0)
    #define UART_UCON_RECVMODE_DISABLE      (0 << 0)
    #define UART_UCON_RECVMODE_INTPOLL      (1 << 0)
    #define UART_UCON_RECVMODE_DMA          (2 << 0)

#define UART_FCON                           UART_REG(0x04)
    #define UART_FCON_TX_FIFO_TRIGGER_0     (0 << 6)
    #define UART_FCON_TX_FIFO_TRIGGER_4     (1 << 6)
    #define UART_FCON_TX_FIFO_TRIGGER_8     (2 << 6)
    #define UART_FCON_TX_FIFO_TRIGGER_12    (3 << 6)
    #define UART_FCON_RX_FIFO_TRIGGER_1     (0 << 4)
    #define UART_FCON_RX_FIFO_TRIGGER_4     (1 << 4)
    #define UART_FCON_RX_FIFO_TRIGGER_8     (2 << 4)
    #define UART_FCON_RX_FIFO_TRIGGER_12    (3 << 4)
    #define UART_FCON_TX_FIFO_RESET         (1 << 2)
    #define UART_FCON_RX_FIFO_RESET         (1 << 1)
    #define UART_FCON_FIFO_EN               (1 << 0)

#define UART_MCON                           UART_REG(0x06)
    #define UART_MCON_HALF_CH_ENB           (1 << 7)
    #define UART_MCON_SCRXENB               (1 << 6)
    #define UART_MCON_SCTXENB               (1 << 5)
    #define UART_MCON_AFC                   (1 << 4)
    #define UART_MCON_DTR_ACTIVE            (1 << 1)
    #define UART_MCON_RTS_ACTIVE            (1 << 0)

#define UART_TRSTATUS                       UART_REG(0x08)
    #define UART_TRSTATUS_TXDONE            (1 << 2)
    #define UART_TRSTATUS_TXEMPTY           (1 << 1)
    #define UART_TRSTATUS_RXREADY           (1 << 0)

#define UART_ESTATUS                        UART_REG(0x0a)
    #define UART_ESTATUS_BREAK_DETECT       (1 << 3)
    #define UART_ESTATUS_FRAME_ERROR        (1 << 2)
    #define UART_ESTATUS_PARITY_ERROR       (1 << 1)
    #define UART_ESTATUS_OVERRUN_ERROR      (1 << 0)

#define UART_FSTATUS                        UART_REG(0x0c)
    #define UART_FSTATUS_RX_FIFO_ERROR      BIT(10)
    #define UART_FSTATUS_TX_FIFO_FULL       (1 << 9)
    #define UART_FSTATUS_RX_FIFO_FULL       (1 << 8)
    #define UART_FSTATUS_TX_FIFO_COUNT(n)   (((n) >> 4) & 0xF)
    #define UART_FSTATUS_RX_FIFO_COUNT(n)   ((n) & 0x0F)

#define UART_MSTATUS                        UART_REG(0x0e)
    #define UART_MSTATUS_DELTA_DCD          (1 << 7)
    #define UART_MSTATUS_DELTA_RI           (1 << 6)
    #define UART_MSTATUS_DELTA_DSR          (1 << 5)
    #define UART_MSTATUS_DELTA_CTS          (1 << 4)
    #define UART_MSTATUS_DCD                (1 << 3)
    #define UART_MSTATUS_RI                 (1 << 2)
    #define UART_MSTATUS_DSR                (1 << 1)
    #define UART_MSTATUS_CTS                (1 << 0)

#define UART_THB                            UART_REG(0x10)

#define UART_RHB                            UART_REG(0x12)

#define UART_BRD                            UART_REG(0x14)

#define UART_TIMEOUT                        UART_REG(0x16)

#define UART_INTSTATUS                      UART_REG(0x18)
    #define UART_INTSTATUS_MENB             (1 << 7)
    #define UART_INTSTATUS_ERRENB           (1 << 6)
    #define UART_INTSTATUS_IRQRXENB         (1 << 5)
    #define UART_INTSTATUS_IRQTXENB         (1 << 4)
    #define UART_INTSTATUS_MPEND            (1 << 3)
    #define UART_INTSTATUS_ERRPEND          (1 << 2)
    #define UART_INTSTATUS_RXPEND           (1 << 1)
    #define UART_INTSTATUS_TXPEND           (1 << 0)

#define UART_CLKENB                         UART_REG(0x40)
    #define UART_CLKENB_PCLKMODE            (1 << 3)
    #define UART_CLKENB_CLKGENENB           (1 << 2)

#define UART_CLKGEN                         UART_REG(0x44)
    #define UART_CLKGEN_CLKDIV_MASK         (0x3F << 4)
    #define UART_CLKGEN_CLKDIV(n)           (((n) & 0x3F) << 4)
    #define UART_CLKGEN_CLKSRCSEL_MASK      (7 << 1)
    #define UART_CLKGEN_CLKSRCSEL(n)        (((n) & 7) << 1)
