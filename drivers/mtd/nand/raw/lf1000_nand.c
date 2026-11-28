// SPDX-License-Identifier: GPL-2.0+
/*
 * LF1000 NAND flash controller driver
 *
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#include <dm.h>
#include <nand.h>
#include <asm/io.h>
#include <linux/mtd/rawnand.h>

#include "bch.h"
#include "mach/mcus.h"


#define NFC_MAX_CS 2

struct hwecc {
	u32 l;
	u32 h;
};

struct lf1000_nand_chip {
	struct nand_chip chip;
	int cs;
};

static inline struct lf1000_nand_chip *to_lf1000_nand(struct nand_chip *chip)
{
	return container_of(chip, struct lf1000_nand_chip, chip);
}

struct lf1000_nfc {
	struct nand_hw_control controller;
	struct udevice *dev;
	void __iomem *mcus_regs;
	u32 assigned_cs;
};

static inline struct lf1000_nfc *to_lf1000_nfc(struct nand_hw_control *ctrl)
{
	return container_of(ctrl, struct lf1000_nfc, controller);
}

static void lf1000_nfc_select_chip(struct mtd_info *mtd, int nr)
{
	struct nand_chip *chip = mtd_to_nand(mtd);
	struct lf1000_nfc *nfc = to_lf1000_nfc(chip->controller);
	u32 ctl;

	if (nr > 0 && nr >= NFC_MAX_CS)
		return;

	ctl = readl(nfc->mcus_regs + MCUS_NFCONTROL) & ~MCUS_NFCONTROL_NFBANK;
	if (nr == 1)
		ctl |= MCUS_NFCONTROL_NFBANK;

	writel(ctl, nfc->mcus_regs + MCUS_NFCONTROL);
}

static void lf1000_nfc_cmd_ctrl(struct mtd_info *mtd, int dat,
				unsigned int ctrl)
{
	struct nand_chip *nand = mtd_to_nand(mtd);
	struct lf1000_nfc *nfc = to_lf1000_nfc(nand->controller);

	if (ctrl & NAND_CTRL_CHANGE) {
		u32 tmp = readl(nfc->mcus_regs + MCUS_NFCONTROL);
		writel(tmp, nfc->mcus_regs + MCUS_NFCONTROL);
	}

	if (ctrl & NAND_ALE)
		writeb(dat, nand->IO_ADDR_W + NAND_ADDR);
	else if (ctrl & NAND_CLE)
		writeb(dat, nand->IO_ADDR_W + NAND_CMD);
}

static int lf1000_nfc_dev_ready(struct mtd_info *mtd)
{
	struct nand_chip *chip = mtd_to_nand(mtd);
	struct lf1000_nfc *nfc = to_lf1000_nfc(chip->controller);

	if (readl(nfc->mcus_regs + MCUS_NFCONTROL) & MCUS_NFCONTROL_RNB)
		return 1;

	while (!(readl(nfc->mcus_regs + MCUS_NFCONTROL) &
			MCUS_NFCONTROL_IRQPEND))
		;

	return 1;
}

static int lf1000_nfc_read_oob_sb(struct mtd_info *mtd, struct nand_chip *chip,
				  int page)
{
	int ret = nand_read_oob_op(chip, page, 0, chip->oob_poi,
			       mtd->oobsize);
	chip->waitfunc(mtd, chip);
	return ret;
}

static void lf1000_nfc_ecc_hwctl(struct mtd_info *mtd, int mode)
{
	struct nand_chip *chip = mtd_to_nand(mtd);
	struct lf1000_nfc *nfc = to_lf1000_nfc(chip->controller);
	struct hwecc hwecc;
	u32 tmp;

	tmp = readl(nfc->mcus_regs + MCUS_NFCONTROL);
	tmp |= MCUS_NFCONTROL_ECCRST;
	writel(tmp, nfc->mcus_regs + MCUS_NFCONTROL);

	if (mode == NAND_ECC_READ) {
		memset(&hwecc, 0xFF, sizeof(hwecc));
		memcpy(&hwecc, chip->buffers->ecccode, chip->ecc.bytes);
		writel(hwecc.l ^ BCH_NAND_XORL_VAL, nfc->mcus_regs + MCUS_NFORGECCL);
		writel(hwecc.h ^ BCH_NAND_XORH_VAL, nfc->mcus_regs + MCUS_NFORGECCH);
	}
}

static int lf1000_nfc_ecc_calculate(struct mtd_info *mtd, const uint8_t *dat,
				     uint8_t *ecc_code)
{
	struct nand_chip *chip = mtd_to_nand(mtd);
	struct lf1000_nfc *nfc = to_lf1000_nfc(chip->controller);
	struct hwecc hwecc;

	while (!(readl(nfc->mcus_regs + MCUS_NFECCSTATUS) &
			MCUS_NFECCSTATUS_ENCDONE))
		;

	hwecc.l = readl(nfc->mcus_regs + MCUS_NFECCL) ^ BCH_NAND_XORL_VAL;
	hwecc.h = readl(nfc->mcus_regs + MCUS_NFECCH) ^ BCH_NAND_XORH_VAL;
	memcpy(ecc_code, &hwecc, chip->ecc.bytes);

	return 0;
}

static int lf1000_nfc_ecc_correct(struct mtd_info *mtd, uint8_t *dat,
				  uint8_t *read_ecc, uint8_t *calc_ecc)
{
	struct nand_chip *chip = mtd_to_nand(mtd);
	struct lf1000_nfc *nfc = to_lf1000_nfc(chip->controller);
	int eccstatus;

	while (!((eccstatus = readl(nfc->mcus_regs + MCUS_NFECCSTATUS)) &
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
		bch_correct(errors, errloc, dat, read_ecc);
		return errors;
	}

	return 0;
}

static int lf1000_nfc_ooblayout_ecc_sb(struct mtd_info *mtd, int section,
				       struct mtd_oob_region *oobregion)
{
	if (section == 0) {
		oobregion->offset = 8;
		oobregion->length = 7;
	} else
		return -ERANGE;
	return 0;
}

static int lf1000_nfc_ooblayout_free_sb(struct mtd_info *mtd, int section,
					struct mtd_oob_region *oobregion)
{
	if (section == 0) {
		oobregion->offset = 0;
		oobregion->length = 5;
	} else if (section == 1) {
		oobregion->offset = 6;
		oobregion->length = 2;
	} else if (section == 2) {
		oobregion->offset = 15;
		oobregion->length = 1;
	} else
		return -ERANGE;
	return 0;
}

static int lf1000_nfc_read_page_hw_sb(struct mtd_info *mtd,
				      struct nand_chip *chip, uint8_t *buf,
				      int oob_required, int page)
{
	int eccbytes = chip->ecc.bytes;
	int eccsize = chip->ecc.size;
	uint8_t *ecc_code = chip->buffers->ecccode;
	int ret;

	ret = chip->ecc.read_oob(mtd, chip, page);
	if (ret)
		return ret;

	mtd_ooblayout_get_eccbytes(mtd, ecc_code, chip->oob_poi, 0, eccbytes);
	chip->ecc.hwctl(mtd, NAND_ECC_READ);

	ret = nand_read_page_op(chip, page, 0, buf, eccsize);
	if (ret)
		return ret;

	ret = chip->ecc.correct(mtd, buf, ecc_code, NULL);
	if (ret < 0)
		mtd->ecc_stats.failed++;
	else
		mtd->ecc_stats.corrected += ret;
	return ret;
}

static int lf1000_nfc_write_page_hw_sb(struct mtd_info *mtd,
				       struct nand_chip *chip,
				       const uint8_t *buf, int oob_required,
				       int page)
{
	int eccbytes = chip->ecc.bytes;
	int eccsize = chip->ecc.size;
	uint8_t *ecc_calc = chip->buffers->ecccalc;
	int ret;

	chip->ecc.hwctl(mtd, NAND_ECC_WRITE);

	ret = nand_write_data_op(chip, buf, eccsize, false);
	if (ret)
		return ret;

	chip->ecc.calculate(mtd, buf, ecc_calc);

	mtd_ooblayout_set_eccbytes(mtd, ecc_calc, chip->oob_poi, 0, eccbytes);
	ret = nand_write_data_op(chip, chip->oob_poi, mtd->oobsize, false);
	if (ret)
		return ret;

	return 0;
}

static const struct mtd_ooblayout_ops lf1000_nfc_ooblayout_ops_sb = {
	.ecc = lf1000_nfc_ooblayout_ecc_sb,
	.rfree = lf1000_nfc_ooblayout_free_sb,
};

static int lf1000_nfc_read_page_hw_lb(struct mtd_info *mtd,
				      struct nand_chip *chip, uint8_t *buf,
				      int oob_required, int page)
{
	int eccbytes = chip->ecc.bytes;
	int eccsize = chip->ecc.size;
	int eccsteps = chip->ecc.steps;
	uint8_t *ecc_code = chip->buffers->ecccode;
	unsigned int max_bitflips = 0;
	int ret;

	ret = nand_change_read_column_op(chip, mtd->writesize, chip->oob_poi,
					 mtd->oobsize, false);
	if (ret)
		return ret;

	for (int i = 0, offset = 0; eccsteps; eccsteps--, i += eccbytes,
			offset += eccsize) {
		mtd_ooblayout_get_eccbytes(mtd, ecc_code, chip->oob_poi, i,
					   eccbytes);
		chip->ecc.hwctl(mtd, NAND_ECC_READ);

		ret = nand_change_read_column_op(chip, offset, buf + offset,
				eccsize, false);
		if (ret)
			return ret;

		ret = chip->ecc.correct(mtd, buf + offset, ecc_code, NULL);
		if (ret < 0) {
			mtd->ecc_stats.failed++;
			return ret;
		}

		mtd->ecc_stats.corrected += ret;
		max_bitflips = max_t(unsigned int, max_bitflips, ret);
	}

	return max_bitflips;
}

static int lf1000_nfc_write_page_hw_lb(struct mtd_info *mtd,
				       struct nand_chip *chip,
				       const uint8_t *buf, int oob_required,
				       int page)
{
	int eccbytes = chip->ecc.bytes;
	int eccsize = chip->ecc.size;
	int eccsteps = chip->ecc.steps;
	uint8_t *ecc_calc = chip->buffers->ecccalc;
	int ret;

	for (int i = 0, offset = 0; eccsteps; eccsteps--, i += eccbytes,
			offset += eccsize) {
		chip->ecc.hwctl(mtd, NAND_ECC_WRITE);

		ret = nand_write_data_op(chip, buf + offset, eccsize, false);
		if (ret)
			return ret;

		chip->ecc.calculate(mtd, buf + offset, ecc_calc);
		mtd_ooblayout_set_eccbytes(mtd, ecc_calc, chip->oob_poi, i,
					   eccbytes);
	}

	ret = nand_write_data_op(chip, chip->oob_poi, mtd->oobsize, false);
	if (ret)
		return ret;

	return 0;
}

static int lf1000_nfc_read_subpage_hw_lb(struct mtd_info *mtd,
					 struct nand_chip *chip,
					 uint32_t data_offs, uint32_t readlen,
					 uint8_t *bufpoi, int page)
{
	int eccbytes = chip->ecc.bytes;
	int eccsize = chip->ecc.size;
	uint8_t *ecc_code = chip->buffers->ecccode;
	int start_step, end_step;
	unsigned int max_bitflips = 0;
	int ret;

	ret = chip->ecc.read_oob(mtd, chip, page);
	if (ret)
		return ret;

	/* Column address within the page aligned to ECC size */
	start_step = data_offs / eccsize;
	end_step = (data_offs + readlen + eccsize - 1) / eccsize;

	for (int i = start_step * eccbytes, offset = start_step * eccsize;
			i < end_step * eccbytes;
			i += eccbytes, offset += eccsize) {
		mtd_ooblayout_get_eccbytes(mtd, ecc_code, chip->oob_poi, i,
					   eccbytes);
		chip->ecc.hwctl(mtd, NAND_ECC_READ);

		ret = nand_change_read_column_op(chip, offset, bufpoi + offset,
				eccsize, false);
		if (ret)
			return ret;

		ret = chip->ecc.correct(mtd, bufpoi + offset, ecc_code, NULL);
		if (ret < 0) {
			mtd->ecc_stats.failed++;
			return ret;
		}

		mtd->ecc_stats.corrected += ret;
		max_bitflips = max_t(unsigned int, max_bitflips, ret);
	}

	return max_bitflips;
}

static int lf1000_nfc_write_subpage_hw_lb(struct mtd_info *mtd,
					  struct nand_chip *chip,
					  uint32_t data_offs, uint32_t data_len,
					  const uint8_t *buf, int oob_required,
					  int page)
{
	int eccbytes = chip->ecc.bytes;
	int eccsize = chip->ecc.size;
	uint8_t *ecc_calc = chip->buffers->ecccalc;
	int start_step, end_step;
	int ret;

	/* Column address within the page aligned to ECC size */
	start_step = data_offs / eccsize;
	end_step = (data_offs + data_len + eccsize - 1) / eccsize;

	for (int i = start_step * eccbytes, offset = start_step * eccsize;
			i < end_step * eccbytes;
			i += eccbytes, offset += eccsize) {
		chip->ecc.hwctl(mtd, NAND_ECC_WRITE);

		ret = nand_write_data_op(chip, buf + offset, eccsize, false);
		if (ret)
			return ret;

		chip->ecc.calculate(mtd, buf + offset, ecc_calc);
		mtd_ooblayout_set_eccbytes(mtd, ecc_calc, chip->oob_poi, i,
				eccbytes);
	}

	ret = nand_change_write_column_op(chip, mtd->writesize, chip->oob_poi,
					  mtd->oobsize, false);
	if (ret)
		return ret;

	return 0;
}

static int lf1000_nfc_ooblayout_ecc_lb(struct mtd_info *mtd, int section,
				       struct mtd_oob_region *oobregion)
{
	if (section == 0) {
		oobregion->offset = 2;
		oobregion->length = 28;
	} else
		return -ERANGE;
	return 0;
}

static int lf1000_nfc_ooblayout_free_lb(struct mtd_info *mtd, int section,
					struct mtd_oob_region *oobregion)
{
	if (section == 0) {
		oobregion->offset = 30;
		oobregion->length = 34;
	} else
		return -ERANGE;
	return 0;
}

static const struct mtd_ooblayout_ops lf1000_nfc_ooblayout_ops_lb = {
	.ecc = lf1000_nfc_ooblayout_ecc_lb,
	.rfree = lf1000_nfc_ooblayout_free_lb,
};

static int lf1000_nfc_ecc_init(struct nand_chip *chip)
{
	struct mtd_info *mtd = nand_to_mtd(chip);

	chip->ecc.mode = NAND_ECC_HW_OOB_FIRST;
	chip->ecc.bytes = BCH_CODE_SIZE;
	chip->ecc.size = 512;
	chip->ecc.strength = 4;
	chip->ecc.steps = (int) mtd->writesize / chip->ecc.size;
	chip->ecc.hwctl = lf1000_nfc_ecc_hwctl;
	chip->ecc.calculate = lf1000_nfc_ecc_calculate;
	chip->ecc.correct = lf1000_nfc_ecc_correct;

	if (mtd->writesize == 512) {
		chip->options |= NAND_NO_SUBPAGE_WRITE;
		chip->ecc.read_page = lf1000_nfc_read_page_hw_sb;
		chip->ecc.write_page = lf1000_nfc_write_page_hw_sb;
		chip->ecc.read_oob = lf1000_nfc_read_oob_sb;
		mtd_set_ooblayout(mtd, &lf1000_nfc_ooblayout_ops_sb);
	} else if (mtd->writesize == 2048) {
		//chip->options |= NAND_NO_SUBPAGE_WRITE;
		chip->ecc.read_page = lf1000_nfc_read_page_hw_lb;
		chip->ecc.write_page = lf1000_nfc_write_page_hw_lb;
		chip->ecc.read_subpage = lf1000_nfc_read_subpage_hw_lb;
		chip->ecc.write_subpage = lf1000_nfc_write_subpage_hw_lb;
		mtd_set_ooblayout(mtd, &lf1000_nfc_ooblayout_ops_lb);
	} else
		return -EINVAL;

	return 0;
}

static int lf1000_nfc_chip_init(struct lf1000_nfc *nfc, ofnode np, int devnum)
{
	struct lf1000_nand_chip *nand;
	struct mtd_info *mtd;
	struct nand_chip *chip;
	int ret;
	u32 tmp;

	nand = kzalloc(sizeof(*nand), GFP_KERNEL);
	if (!nand) {
		pr_err("could not allocate chip\n");
		return -ENOMEM;
	}

	ret = ofnode_read_u32(np, "reg", &tmp);
	if (ret) {
		pr_err("could not retrieve reg property: %d\n", ret);
		goto err_free;

	}

	if (tmp >= NFC_MAX_CS) {
		pr_err("invalid reg value %u (max %u)\n", tmp,
			NFC_MAX_CS - 1);
		ret = -EINVAL;
		goto err_free;
	}

	if (test_and_set_bit((int) tmp, &nfc->assigned_cs)) {
		pr_err("chip select %u already assigned\n", tmp);
		ret = -EINVAL;
		goto err_free;
	}

	nand->cs = (int) tmp;
	chip = &nand->chip;
	chip->controller = &nfc->controller;
	chip->flash_node = np;
	chip->IO_ADDR_R = (void __iomem *) CFG_SYS_NAND_BASE;
	chip->IO_ADDR_W = (void __iomem *) CFG_SYS_NAND_BASE;
	chip->dev_ready = lf1000_nfc_dev_ready;
	chip->select_chip = lf1000_nfc_select_chip;
	chip->cmd_ctrl = lf1000_nfc_cmd_ctrl;

	mtd = nand_to_mtd(chip);

	ret = nand_scan_ident(mtd, 1, NULL);
	if (ret)
		goto err_free;

	if (chip->options & NAND_BUSWIDTH_16) {
		pr_err("16-bit buswidth not supported\n");
		ret = -EINVAL;
		goto err_free;
	}

	ret = lf1000_nfc_ecc_init(chip);
	if (ret) {
		pr_err("ECC init failed\n");
		goto err_free;
	}

	ret = nand_scan_tail(mtd);
	if (ret)
		goto err_free;

	ret = nand_register(devnum, mtd);
	if (ret)
		goto err_free;

	return 0;

err_free:
	free(nand);
	return ret;
}

static int lf1000_nfc_probe(struct udevice *dev)
{
	struct lf1000_nfc *nfc = dev_get_priv(dev);
	ofnode nand_np;
	int ret;
	int i = 0;

	bch_init();
	nfc->dev = dev;

	nfc->mcus_regs = dev_read_addr_ptr(dev);
	if (!nfc->mcus_regs)
		return -EINVAL;

	dev_for_each_subnode(nand_np, dev) {
		ret = lf1000_nfc_chip_init(nfc, nand_np, i++);
		if (ret) {
			pr_err("chip init failed\n");
			return ret;
		}
	}

	return 0;
}

static const struct udevice_id lf1000_nfc_ids[] = {
	{ .compatible = "mes,lf1000-nand-controller" },
	{ }
};

U_BOOT_DRIVER(lf1000_nfc) = {
	.name		= "lf1000_nfc",
	.id		= UCLASS_MTD,
	.of_match	= lf1000_nfc_ids,
	.probe		= lf1000_nfc_probe,
	.priv_auto	= sizeof(struct lf1000_nfc),
};

void board_nand_init(void)
{
	struct udevice *dev;
	int ret;

	ret = uclass_get_device_by_driver(UCLASS_MTD,
					  DM_DRIVER_GET(lf1000_nfc), &dev);
	if (ret && ret != -ENODEV)
		pr_err("Failed to initialize LF1000 NFC: %d\n", ret);
}
