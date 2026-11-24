// SPDX-License-Identifier: GPL-2.0+
/*
 * LF1000 NAND flash controller driver for SPL
 *
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#include <asm/io.h>
#include <linux/mtd/rawnand.h>

#include "bch.h"
#include "mach/mcus.h"


struct hwecc {
	u32 l;
	u32 h;
};

void nand_init(void)
{
	bch_init();
}

void nand_deselect(void)
{
	/* nothing to do */
}

#if CONFIG_SYS_NAND_BLOCK_SIZE == 0x4000

#define BYTES_PER_PAGE 512
#define PAGES_PER_BLOCK 32
#define BYTES_PER_BLOCK (BYTES_PER_PAGE * PAGES_PER_BLOCK)

static int read_single_page(uint8_t *dest, int page)
{
	u8 bbm[2], ecc[BCH_CODE_SIZE];
	struct hwecc hwecc;
	u32 tmp;

	// clear irqpend
	tmp = readl(MCUS_BASE + MCUS_NFCONTROL);
	writel(tmp, MCUS_BASE + MCUS_NFCONTROL);

	// read OOB
	writeb(NAND_CMD_READOOB, NAND_BASE + NAND_CMD);
	writeb(0, NAND_BASE + NAND_ADDR);
	writeb(page, NAND_BASE + NAND_ADDR);
	writeb(page >> 8, NAND_BASE + NAND_ADDR);
	writeb(page >> 16, NAND_BASE + NAND_ADDR);
	while (!(readl(MCUS_BASE + MCUS_NFCONTROL) & MCUS_NFCONTROL_IRQPEND))
		;

	for (int i = 0; i < sizeof(bbm) + sizeof(ecc); i++) {
		if (i < 4)
			ecc[i] = readb(NAND_BASE + NAND_DATA);
		else if (i < 6)
			bbm[i - 4] = readb(NAND_BASE + NAND_DATA);
		else
			ecc[i - 2] = readb(NAND_BASE + NAND_DATA);
	}
	if (bbm[0] != 0xFF || bbm[1] != 0xFF)
		return -EIO;
	memset(&hwecc, 0xFF, sizeof(hwecc));
	memcpy(&hwecc, ecc, BCH_CODE_SIZE);
	writel(hwecc.l ^ BCH_NAND_XORL_VAL, MCUS_BASE + MCUS_NFORGECCL);
	writel(hwecc.h ^ BCH_NAND_XORH_VAL, MCUS_BASE + MCUS_NFORGECCH);

	// clear irqpend
	tmp = readl(MCUS_BASE + MCUS_NFCONTROL);
	writel(tmp, MCUS_BASE + MCUS_NFCONTROL);

	// load page
	writeb(NAND_CMD_READ0, NAND_BASE + NAND_CMD);
	writeb(0, NAND_BASE + NAND_ADDR);
	writeb(page, NAND_BASE + NAND_ADDR);
	writeb(page >> 8, NAND_BASE + NAND_ADDR);
	writeb(page >> 16, NAND_BASE + NAND_ADDR);
	while (!(readl(MCUS_BASE + MCUS_NFCONTROL) & MCUS_NFCONTROL_IRQPEND))
		;

	// read page
	for (int i = 0; i < 512; i++)
		dest[i] = readb(NAND_BASE + NAND_DATA);

	int eccstatus;
	while (!((eccstatus = readl(MCUS_BASE + MCUS_NFECCSTATUS)) &
			MCUS_NFECCSTATUS_DECDONE))
		;
	if (eccstatus & MCUS_NFECCSTATUS_DECERR) {
		int errors, syn[8], errloc[4];
		u32 syndrome31 = readl(MCUS_BASE + MCUS_NFSYNDROME31);
		u32 syndrome75 = readl(MCUS_BASE + MCUS_NFSYNDROME75);
		syn[0] = MCUS_NFSYNDROME31_SYNDROME1(syndrome31);
		syn[2] = MCUS_NFSYNDROME31_SYNDROME3(syndrome31);
		syn[4] = MCUS_NFSYNDROME75_SYNDROME5(syndrome75);
		syn[6] = MCUS_NFSYNDROME75_SYNDROME7(syndrome75);

		errors = bch_decode_syn(syn, errloc);
		if (errors < 0)
			return errors;
		bch_correct(errors, errloc, dest, NULL);
		return errors;
	}
	return 0;
}

#elif CONFIG_SYS_NAND_BLOCK_SIZE == 0x20000

#define BYTES_PER_PAGE 2048
#define PAGES_PER_BLOCK 64
#define BYTES_PER_BLOCK (BYTES_PER_PAGE * PAGES_PER_BLOCK)

static int read_single_page(uint8_t *dest, int page)
{
	u8 *buf, bbm[2], ecc[BCH_CODE_SIZE * BYTES_PER_PAGE / 512];
	struct hwecc hwecc;
	int max_bitflips = 0;
	u32 tmp;

	// clear irqpend
	tmp = readl(MCUS_BASE + MCUS_NFCONTROL);
	writel(tmp, MCUS_BASE + MCUS_NFCONTROL);

	// read oob data
	writeb(NAND_CMD_READ0, NAND_BASE + NAND_CMD);
	writeb(BYTES_PER_PAGE, NAND_BASE + NAND_ADDR);
	writeb(BYTES_PER_PAGE >> 8, NAND_BASE + NAND_ADDR);
	writeb(page, NAND_BASE + NAND_ADDR);
	writeb(page >> 8, NAND_BASE + NAND_ADDR);
	writeb(page >> 16, NAND_BASE + NAND_ADDR);
	writeb(NAND_CMD_READSTART, NAND_BASE + NAND_CMD);
	while (!(readl(MCUS_BASE + MCUS_NFCONTROL) & MCUS_NFCONTROL_IRQPEND))
		;

	for (int i = 0; i < sizeof(bbm) + sizeof(ecc); i++) {
		if (i < 2)
			bbm[i] = readb(NAND_BASE + NAND_DATA);
		else
			ecc[i - 2] = readb(NAND_BASE + NAND_DATA);
	}
	if (bbm[0] != 0xFF || bbm[1] != 0xFF)
		return -EIO;

	for (int i = 0; i < BYTES_PER_PAGE / 512; i++) {
		buf = dest + i * 512;

		// load ecc into hwecc decoder
		memset(&hwecc, 0xFF, sizeof(hwecc));
		memcpy(&hwecc, &ecc[i * BCH_CODE_SIZE], BCH_CODE_SIZE);
		writel(hwecc.l ^ BCH_NAND_XORL_VAL, MCUS_BASE + MCUS_NFORGECCL);
		writel(hwecc.h ^ BCH_NAND_XORH_VAL, MCUS_BASE + MCUS_NFORGECCH);

		// seek to subpage data
		writeb(NAND_CMD_RNDOUT, NAND_BASE + NAND_CMD);
		writeb(i * 512, NAND_BASE + NAND_ADDR);
		writeb((i * 512) >> 8, NAND_BASE + NAND_ADDR);
		writeb(NAND_CMD_RNDOUTSTART, NAND_BASE + NAND_CMD);

		// read subpage
		for (int j = 0; j < 512; j++)
			buf[j] = readb(NAND_BASE + NAND_DATA);

		int eccstatus;
		while (!((eccstatus = readl(MCUS_BASE + MCUS_NFECCSTATUS)) &
				MCUS_NFECCSTATUS_DECDONE))
			;
		if (eccstatus & MCUS_NFECCSTATUS_DECERR) {
			int errors, syn[8], errloc[4];
			u32 syndrome31 = readl(MCUS_BASE + MCUS_NFSYNDROME31);
			u32 syndrome75 = readl(MCUS_BASE + MCUS_NFSYNDROME75);
			syn[0] = MCUS_NFSYNDROME31_SYNDROME1(syndrome31);
			syn[2] = MCUS_NFSYNDROME31_SYNDROME3(syndrome31);
			syn[4] = MCUS_NFSYNDROME75_SYNDROME5(syndrome75);
			syn[6] = MCUS_NFSYNDROME75_SYNDROME7(syndrome75);

			errors = bch_decode_syn(syn, errloc);
			if (errors < 0)
				return errors;
			bch_correct(errors, errloc, buf, NULL);
			max_bitflips += errors;
		}
	}
	return max_bitflips;
}

#endif

unsigned int nand_page_size(void)
{
	return BYTES_PER_PAGE;
}

int nand_spl_load_image(uint32_t offs, unsigned int size, void *dst)
{
	int bytes_left = (int) size;
	int pages_left = DIV_ROUND_UP(size, BYTES_PER_PAGE);
	int blocks_left = DIV_ROUND_UP(size, BYTES_PER_BLOCK);
	int block = 0;
	int page = (int) offs / BYTES_PER_PAGE;
	/* perform reads block by block */
	while (blocks_left) {
		/* compute first page number to read */
		void *block_page_dst = dst;
		/* read at most one block, possibly less */
		int block_bytes_left = bytes_left;
		if (block_bytes_left > BYTES_PER_BLOCK)
			block_bytes_left = BYTES_PER_BLOCK;
		/* keep track of good, failed, and "bad" pages */
		int block_pages_good = 0;
		int block_pages_bad = 0;
		int block_pages_err = 0;
		/* we shall read a full block of pages, maybe less */
		int block_pages_left = pages_left;
		if (block_pages_left > PAGES_PER_BLOCK)
			block_pages_left = PAGES_PER_BLOCK;
		int block_pages = block_pages_left;
		int block_page = page;
		/* while pages are left and the block is not known as bad */
		while ((block_pages > 0) && (block_pages_bad == 0)) {
			int res = read_single_page(block_page_dst, block_page);
			/* count readable pages */
			if (res >= 0)
				block_pages_good++;
			else if (res == -EIO) {
				block_pages_bad++;
				break;
			} else
				block_pages_err++;
			/* we're done with this page */
			block_page++;
			block_page_dst += BYTES_PER_PAGE;
			if (block_pages)
				block_pages--;
		}
		/* a fully unreadable block is considered bad */
		if (block_pages_good == 0)
			block_pages_bad++;
		/* errors are fatal only in good blocks */
		if ((block_pages_err > 0) && (block_pages_bad == 0))
			return -1;
		/* we keep reads only of good blocks */
		if (block_pages_bad == 0) {
			dst += block_bytes_left;
			bytes_left -= block_bytes_left;
			pages_left -= block_pages_left;
			blocks_left--;
		}
		/* good or bad, we're done with this block */
		block++;
		page += PAGES_PER_BLOCK;
	}

	/* report success */
	return 0;
}
