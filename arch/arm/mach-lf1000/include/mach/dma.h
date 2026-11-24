// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#pragma once

#define DMA0_BASE (0xC0000000)
#define DMA1_BASE (0xC0000080)
#define DMA2_BASE (0xC0000100)
#define DMA3_BASE (0xC0000180)
#define DMA4_BASE (0xC0000200)
#define DMA5_BASE (0xC0000280)
#define DMA6_BASE (0xC0000300)
#define DMA7_BASE (0xC0000380)
#define DMA_BASE(x) (0xC0000000 + (x) * 0x80)

#define DMA_REG(x) (x)

#define DMA_SRCADDR                     DMA_REG(0x00)
#define DMA_DSTADDR                     DMA_REG(0x04)
#define DMA_LENGTH                      DMA_REG(0x08) // 16-bit
#define DMA_REQID                       DMA_REG(0x0A) // 16-bit
#define DMA_MODE                        DMA_REG(0x0C)
    #define DMA_MODE_STOP               (1 << 20)
    #define DMA_MODE_RUN                (1 << 19)
    #define DMA_MODE_INTENB             (1 << 18)
    #define DMA_MODE_INTPEND            (1 << 17)
    #define DMA_MODE_BUSY               (1 << 16)
    #define DMA_MODE_DSTNOREQ           (1 << 13)
    #define DMA_MODE_DSTNOINC           (1 << 12)
    #define DMA_MODE_DSTIOMODE          (1 << 10)

    #define DMA_MODE_DSTIOSIZE8         (0 << 8)
    #define DMA_MODE_DSTIOSIZE16        (1 << 8)
    #define DMA_MODE_DSTIOSIZE32        (2 << 8)
    #define DMA_MODE_DSTIOSIZE64        (3 << 8)

    #define DMA_MODE_SRCNOREQ           (1 << 5)
    #define DMA_MODE_SRCNOINC           (1 << 4)
    #define DMA_MODE_SRCIOMODE          (1 << 2)

    #define DMA_MODE_SRCIOSIZE8         (0 << 0)
    #define DMA_MODE_SRCIOSIZE16        (1 << 0)
    #define DMA_MODE_SRCIOSIZE32        (2 << 0)
    #define DMA_MODE_SRCIOSIZE64        (3 << 0)
#define DMA_SRCADDR_WB                  DMA_REG(0x10)
#define DMA_DSTADDR_WB                  DMA_REG(0x14)
#define DMA_LENGTH_WB                   DMA_REG(0x18)
#define DMA_REQID_WB                    DMA_REG(0x1A)
#define DMA_MODE_WB                     DMA_REG(0x1C)
#define DMA_CMDWAIT                     DMA_REG(0x20)
#define DMA_CMDSTOP                     DMA_REG(0x24)
#define DMA_CMDBUSY                     DMA_REG(0x28)
#define DMA_CMDSPACE                    DMA_REG(0x2C)

#define DMA_REQID_UART0_TX 0
#define DMA_REQID_UART0_RX 1
#define DMA_REQID_UART1_TX 2
#define DMA_REQID_UART1_RX 3
#define DMA_REQID_UART2_TX 4
#define DMA_REQID_UART2_RX 5
#define DMA_REQID_UART3_TX 6
#define DMA_REQID_UART4_RX 7
#define DMA_REQID_USBD_EP1 12
#define DMA_REQID_USBD_EP2 13
#define DMA_REQID_SDMMC0 16
#define DMA_REQID_SPI0_TX 18
#define DMA_REQID_SPI0_RX 19
#define DMA_REQID_SPI1_TX 20
#define DMA_REQID_SPI1_RX 21
#define DMA_REQID_SPI2_TX 22
#define DMA_REQID_SPI2_RX 23
#define DMA_REQID_PCM_OUT 24
#define DMA_REQID_PCM_IN  26
#define DMA_REQID_SDMMC1 30
