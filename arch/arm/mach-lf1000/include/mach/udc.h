/*
 * SPDX-FileCopyrightText: Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 * SPDX-License-Identifier: MIT
 */

#pragma once


#define UDC_MAX_ENDPOINT_COUNT 3

#define UDC_BASE 0xC0018000
#define UDC_REG(x) (x)

/* 16-bit registers */

/* Endpoint index register */
#define UDC_IR                          UDC_REG(0x00)

/* Endpoint interrupt register (per-bit) */
#define UDC_EIR                         UDC_REG(0x02)

/* Endpoint interrupt enable register (per-bit) */
#define UDC_EIER                        UDC_REG(0x04)

/* Function address register */
#define UDC_FAR                         UDC_REG(0x06)

/* Frame number register */
#define UDC_FNR                         UDC_REG(0x08)
    #define UDC_FNR_FRMTIMELOCK         (1 << 14)
    #define UDC_FNR_SM                  (1 << 13)
    #define UDC_FNR_FN(x)               (x & 0x7FF)

/* Endpoint direction register (per-bit, 0=OUT) */
#define UDC_EDR                         UDC_REG(0x0A)

/* Test register */
#define UDC_TR                          UDC_REG(0x0C)
    #define UDC_TR_VBUS                 (1 << 15)
    #define UDC_TR_EUERR                (1 << 13)
    #define UDC_TR_PERR                 (1 << 12)
    #define UDC_TR_FDWR                 (1 << 11)
    #define UDC_TR_SPDSEL_MASK          (3 << 6)
    #define UDC_TR_SPDSEL_NORMAL        (0 << 6)
    #define UDC_TR_SPDSEL_HS            (1 << 6)
    #define UDC_TR_SPDSEL_FS            (2 << 6)
    #define UDC_TR_TMD                  (1 << 4)
    #define UDC_TR_TPS                  (1 << 3)
    #define UDC_TR_TKS                  (1 << 2)
    #define UDC_TR_TJS                  (1 << 1)
    #define UDC_TR_TSNS                 (1 << 0)

/* System status register */
#define UDC_SSR                         UDC_REG(0x0E)
    #define UDC_SSR_BAERR               (1 << 15)
    #define UDC_SSR_TMERR               (1 << 14)
    #define UDC_SSR_BSERR               (1 << 13)
    #define UDC_SSR_TCERR               (1 << 12)
    #define UDC_SSR_DCERR               (1 << 11)
    #define UDC_SSR_EOERR               (1 << 10)
    #define UDC_SSR_VBUSOFF             (1 << 9)
    #define UDC_SSR_VBUSON              (1 << 8)
    #define UDC_SSR_TBM                 (1 << 7)
    #define UDC_SSR_DP                  (1 << 6)
    #define UDC_SSR_DM                  (1 << 5)
    #define UDC_SSR_HSP                 (1 << 4)
    #define UDC_SSR_SDE                 (1 << 3)
    #define UDC_SSR_HFRM                (1 << 2)
    #define UDC_SSR_HFSUSP              (1 << 1)
    #define UDC_SSR_HFRES               (1 << 0)

/* System control register */
#define UDC_SCR                         UDC_REG(0x10)
    #define UDC_SCR_DTZIEN              (1 << 14)
    #define UDC_SCR_DIEN                (1 << 12)
    #define UDC_SCR_VBUSOFFEN           (1 << 11)
    #define UDC_SCR_VBUSONEN            (1 << 10)
    #define UDC_SCR_RWDE                (1 << 9)
    #define UDC_SCR_EIE                 (1 << 8)
    #define UDC_SCR_BIS                 (1 << 7)
    #define UDC_SCR_SPDEN               (1 << 6)
    #define UDC_SCR_RRDE                (1 << 5)
    #define UDC_SCR_IPS                 (1 << 4)
    #define UDC_SCR_SPDC                (1 << 3)
    #define UDC_SCR_MFRM                (1 << 2)
    #define UDC_SCR_HSUSPE              (1 << 1)
    #define UDC_SCR_HRESE               (1 << 0)

/* Endpoint 0 status register */
#define UDC_EP0SR                       UDC_REG(0x12)
    #define UDC_EP0SR_LWO               (1 << 6)
    #define UDC_EP0SR_SHT               (1 << 4)
    #define UDC_EP0SR_TST               (1 << 1)  /* IN */
    #define UDC_EP0SR_RSR               (1 << 0)  /* OUT */

/* Endpoint 0 control register */
#define UDC_EP0CR                       UDC_REG(0x14)
    #define UDC_EP0CR_TTE               (1 << 3)
    #define UDC_EP0CR_TTS               (1 << 2)
    #define UDC_EP0CR_ESS               (1 << 1)
    #define UDC_EP0CR_TZLS              (1 << 0)

/* Endpoint status register */
#define UDC_ESR                         UDC_REG(0x16)
    #define UDC_ESR_FUDR                (1 << 15)
    #define UDC_ESR_FOVF                (1 << 14)
    #define UDC_ESR_FPID                (1 << 11)
    #define UDC_ESR_OSD                 (1 << 10)
    #define UDC_ESR_DTCZ                (1 << 9)
    #define UDC_ESR_SPT                 (1 << 8)
    #define UDC_ESR_DOM                 (1 << 7)
    #define UDC_ESR_FFS                 (1 << 6)
    #define UDC_ESR_FSC                 (1 << 5)
    #define UDC_ESR_LWO                 (1 << 4)
    #define UDC_ESR_PSIF(x)             ((x >> 2) & 3)
    #define UDC_ESR_TPS                 (1 << 1) // IN success
    #define UDC_ESR_RPS                 (1 << 0) // OUT success

/* Endpoint control register */
#define UDC_ECR                         UDC_REG(0x18)
    #define UDC_ECR_SRE                 (1 << 15)
    #define UDC_ECR_INPKTHLD            (1 << 12)
    #define UDC_ECR_OUTPKTHLD           (1 << 11)
    #define UDC_ECR_TNPMF(x)            (x << 9)
    #define UDC_ECR_IME                 (1 << 8)
    #define UDC_ECR_DUEN                (1 << 7)
    #define UDC_ECR_FLUSH               (1 << 6)
    #define UDC_ECR_TTE                 (1 << 5)
    #define UDC_ECR_TTS_PID0            (0 << 3)
    #define UDC_ECR_TTS_PID1            (1 << 3)
    #define UDC_ECR_TTS_ISO_PID0        (2 << 3)
    #define UDC_ECR_TTS_ISO_PID1        (3 << 3)
    #define UDC_ECR_CDP                 (1 << 2)
    #define UDC_ECR_ESS                 (1 << 1)
    #define UDC_ECR_IEMS                (1 << 0)

/* Byte read count register */
#define UDC_BRCR                        UDC_REG(0x1A)

/* Byte write count register */
#define UDC_BWCR                        UDC_REG(0x1C)

/* Max packet register */
#define UDC_MPR                         UDC_REG(0x1E)

/* DMA control register */
#define UDC_DCR                         UDC_REG(0x20)
    #define UDC_DCR_ARDRD               (1 << 5)
    #define UDC_DCR_FMDE                (1 << 4)
    #define UDC_DCR_DMDE                (1 << 3)
    #define UDC_DCR_TDR                 (1 << 2)
    #define UDC_DCR_RDR                 (1 << 1)
    #define UDC_DCR_DEN                 (1 << 0)

/* DMA transfer counter register */
#define UDC_DTCR                        UDC_REG(0x22)

/* DMA fifo counter register */
#define UDC_DFCR                        UDC_REG(0x24)

/* DMA total transfer counter register (32-bit) */
#define UDC_DTTCR                       UDC_REG(0x26)

/* Endpoint status register 2 (undocumented) */
#define UDC_ESR2                        UDC_REG(0x2A)

/* Endpoint reset register (per-bit) */
#define UDC_ERR                         UDC_REG(0x2C)

/* Buffer registers */
#define UDC_BR(x)                       UDC_REG(0x30 + (x * 2))

/* PHY link interface control register */
#define UDC_PLICR                       UDC_REG(0x50)
    #define UDC_PLICR_PLC(x)            ((x & 0xf) << 8)
    #define UDC_PLICR_LPC(x)            (x & 0xf)

/* PHY control register */
#define UDC_PCR                         UDC_REG(0x52)
    #define UDC_PCR_URSTC               (1 << 7)
    #define UDC_PCR_SIDC                (1 << 6)
    #define UDC_PCR_OPMD_MASK           (3 << 4)
    #define UDC_PCR_OPMD_NORMAL         (0 << 4)
    #define UDC_PCR_OPMD_DISCONNECT     (1 << 4)
    #define UDC_PCR_OPMD_DISABLE        (2 << 4)
    #define UDC_PCR_TERMSEL             (1 << 3)
    #define UDC_PCR_XCRC                (1 << 2)
    #define UDC_PCR_SUSPC               (1 << 1)
    #define UDC_PCR_PCE                 (1 << 0)

/* User test register */
#define UDC_USERTEST                    UDC_REG(0x84C)
    #define UDC_USERTEST_VBUSENB        (1 << 15)

/* 32-bit registers */

/* Clock enable register */
#define UDC_CLKENB                      UDC_REG(0x8C0)
    #define UDC_CLKENB_PCLKMODE         (1 << 3)
    #define UDC_CLKENB_CLKGENENB        (1 << 2)
    #define UDC_CLKENB_DISABLE          (0 << 0)
    #define UDC_CLKENB_DYNAMIC          (2 << 0)
    #define UDC_CLKENB_ALWAYS           (3 << 0)

/* Clock generate register */
#define UDC_CLKGEN                      UDC_REG(0x8C4)
    #define UDC_CLKGEN_CLKDIV(x)        ((x & 0x3f) << 4)
    #define UDC_CLKGEN_CLKSRCSEL_EXT    (3 << 1)
