// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#pragma once

#define MCUS_BASE (0xC0015800)

#define MCUS_REG(x) (x)

/* Static Bus Width Register */
#define MCUS_BW                                 MCUS_REG(0x00)
    #define MCUS_BW_MASK(x)                     (1 << (x))
    #define MCUS_BW_8BIT(x)                     (0 << (x))
    #define MCUS_BW_16BIT(x)                    (1 << (x))

/* Static tACS Register */
#define MCUS_TACS                               MCUS_REG(0x04)
    #define MCUS_TACS_MASK(x)                   (3 << ((x) * 2))
    #define MCUS_TACS_CYC(x, c)                 (((c) ? (c) - 1 : 3) << ((x) * 2))

/* Static tCOS Register */
#define MCUS_TCOS                               MCUS_REG(0x08)
    #define MCUS_TCOS_MASK(x)                   (3 << ((x) * 2))
    #define MCUS_TCOS_CYC(x, c)                 (((c) ? (c) - 1 : 3) << ((x) * 2))

/* Static tACC Low Register */
#define MCUS_TACCL                              MCUS_REG(0x0c)
    #define MCUS_TACCL_MASK(x)                  (15 << ((x * 4)))
    #define MCUS_TACCL_CYC(x, c)                (((c) - 1) << ((x * 4)))

/* Static tACC High Register */
#define MCUS_TACCH                              MCUS_REG(0x10)
    #define MCUS_TACCH_MASK(x)                  (15 << (((x) - 8) * 4))
    #define MCUS_TACCH_CYC(x, c)                (((c) - 1) << (((x) - 8) * 4))

/* Static tSACC Low Register */
#define MCUS_TSACCL                             MCUS_REG(0x14)
    #define MCUS_TSACCL_MASK(x)                 (15 << ((x * 4)))
    #define MCUS_TSACCL_CYC(x, c)               (((c) - 1) << ((x * 4)))

/* Static tACC High Register */
#define MCUS_TSACCH                             MCUS_REG(0x18)
    #define MCUS_TSACCH_MASK(x)                 (15 << (((x) - 8) * 4))
    #define MCUS_TSACCH_CYC(x, c)               (((c) - 1) << (((x) - 8) * 4))

/* Static tCOH Register */
#define MCUS_TCOH                               MCUS_REG(0x24)
    #define MCUS_TCOH_MASK(x)                   (3 << ((x) * 2))
    #define MCUS_TCOH_CYC(x, c)                 (((c) ? (c) - 1 : 3) << ((x) * 2))

/* Static tCAH Register */
#define MCUS_TCAH                               MCUS_REG(0x28)
    #define MCUS_TCAH_MASK(x)                   (3 << ((x) * 2))
    #define MCUS_TCAH_CYC(x, c)                 (((c) ? (c) - 1 : 3) << ((x) * 2))

/* Burst Control Low Register */
#define MCUS_BURSTL                             MCUS_REG(0x2c)
    #define MCUS_BURSTL_MASK(x)                 (3 << ((x) * 2))
    #define MCUS_BURSTL_DISABLE(x)              (0 << ((x) * 2))
    #define MCUS_BURSTL_4BYTE(x)                (1 << ((x) * 2))
    #define MCUS_BURSTL_8BYTE(x)                (2 << ((x) * 2))
    #define MCUS_BURSTL_16BYTE(x)               (3 << ((x) * 2))

/* Bust Control High Register */
#define MCUS_BURSTH                             MCUS_REG(0x30)
    #define MCUS_BURSTH_MASK(x)                 (3 << ((x) * 2))
    #define MCUS_BURSTH_DISABLE(x)              (0 << ((x) * 2))
    #define MCUS_BURSTH_4BYTE(x)                (1 << ((x) * 2))
    #define MCUS_BURSTH_8BYTE(x)                (2 << ((x) * 2))
    #define MCUS_BURSTH_16BYTE(x)               (3 << ((x) * 2))

/* Wait Control Register */
#define MCUS_WAIT                               MCUS_REG(0x34)
    #define MCUS_WAIT_MASK(x)                   (3 << ((x) * 2))
    #define MCUS_WAIT_DISABLE                   (0 << ((x) * 2))
    #define MCUS_WAIT_HIGH                      (2 << ((x) * 2))
    #define MCUS_WAIT_LOW                       (3 << ((x) * 2))

/* NAND Flash Control Register */
#define MCUS_NFCONTROL                          MCUS_REG(0x74)
    #define MCUS_NFCONTROL_IRQPEND              (1 << 15)
    #define MCUS_NFCONTROL_ECCRST               (1 << 11)
    #define MCUS_NFCONTROL_RNB                  (1 << 9)
    #define MCUS_NFCONTROL_IRQENB               (1 << 8)
    #define MCUS_NFCONTROL_NFBOOTENB            (1 << 5)
    #define MCUS_NFCONTROL_NFTYPE_MASK          (3 << 3)
    #define MCUS_NFCONTROL_NFTYPE_SB3           (0 << 3)
    #define MCUS_NFCONTROL_NFTYPE_SB4           (1 << 3)
    #define MCUS_NFCONTROL_NFTYPE_LB4           (2 << 3)
    #define MCUS_NFCONTROL_NFTYPE_LB5           (3 << 3)
    #define MCUS_NFCONTROL_NFBANK               (1 << 0)

/* NAND Flash ECC Encoder Low Register */
#define MCUS_NFECCL                             MCUS_REG(0x78)

/* NAND Flash ECC Encoder High Register */
#define MCUS_NFECCH                             MCUS_REG(0x7c)

/* NAND Flash ECC Decoder Low Register */
#define MCUS_NFORGECCL                          MCUS_REG(0x80)

/* NAND Flash ECC Decoder High Register */
#define MCUS_NFORGECCH                          MCUS_REG(0x84)

/* NAND Flash Data Count Register */
#define MCUS_NFCNT                              MCUS_REG(0x88)
    #define MCUS_NFCNT_WRITE(x)                 ((x) >> 16)
    #define MCUS_NFCNT_READ(x)                  ((x) >> 0)

/* NAND Flash ECC Status Register */
#define MCUS_NFECCSTATUS                        MCUS_REG(0x8c)
    #define MCUS_NFECCSTATUS_DECERR             (1 << 2)
    #define MCUS_NFECCSTATUS_DECDONE            (1 << 1)
    #define MCUS_NFECCSTATUS_ENCDONE            (1 << 0)

/* NAND Flash ECC Syndrome 1/3 Register */
#define MCUS_NFSYNDROME31                       MCUS_REG(0x90)
    #define MCUS_NFSYNDROME31_SYNDROME3(x)      (((x) >> 13) & GENMASK(12, 0))
    #define MCUS_NFSYNDROME31_SYNDROME1(x)      (x & GENMASK(12, 0))

/* NAND Flash ECC Syndrome 5/7  Register */
#define MCUS_NFSYNDROME75                       MCUS_REG(0x94)
    #define MCUS_NFSYNDROME75_SYNDROME7(x)      (((x) >> 13) & GENMASK(12, 0))
    #define MCUS_NFSYNDROME75_SYNDROME5(x)      (x & GENMASK(12, 0))


#define NAND_BASE CFG_SYS_NAND_BASE

#define NAND_REG(x) (x)

/* NAND Flash Data Register (Allows for up to 32-bit DMA) */
#define NAND_DATA                               NAND_REG(0x00)

/* NAND Flash Command Register */
#define NAND_CMD                                NAND_REG(0x10)

/* NAND Flash Address Register */
#define NAND_ADDR                               NAND_REG(0x18)
