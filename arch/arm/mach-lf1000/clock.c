// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#include <asm/io.h>
#include <inttypes.h>

#include "lf1000_clock.h"
#include "mach/clkpwr.h"


#define XTAL_CLK 27000000

#define FOUT_0_MIN 16000000
#define FOUT_0_MAX 533250000
#define FVCO_0_MIN 500000000
#define FVCO_0_MAX 1066500000
#define MDIV_0_MIN 56
#define MDIV_0_MAX 1023
#define PDIV_0_MIN 1
#define PDIV_0_MAX 63

#define FOUT_1_MIN 16000000
#define FOUT_1_MAX 300000000
#define FVCO_1_MIN 250000000
#define FVCO_1_MAX 600000000
#define MDIV_1_MIN 13
#define MDIV_1_MAX 255
#define PDIV_1_MIN 1
#define PDIV_1_MAX 63


u32 lf1000_clock_get_pll(int pll)
{
	u32 pll_reg = (pll == 0 ? CLKPWR_PLL0 : CLKPWR_PLL1);
	u32 value = readl(CLKPWR_BASE + pll_reg);

	u32 pdiv = (value >> 18) & 0x3F;
	u32 mdiv = (value >> 8) & 0x3FF;
	u32 sdiv = (value >> 0) & 0xFF;

	u32 fin = XTAL_CLK / 1000;
	u32 fout = fin * mdiv / (pdiv * (1 << sdiv));
	return fout * 1000;
}

u32 lf1000_clock_set_pll(int pll, u32 fout_desired)
{
	u32 pll_reg;
	u32 fin, fout, fout_best;
	u32 fvco, fvco_min, fvco_max;
	u32 sdiv;
	u32 pdiv, pdiv_best, pdiv_min, pdiv_max;
	u32 mdiv, mdiv_best, mdiv_min, mdiv_max;
	u32 diff, diff_best;

	if (pll == 0) {
		if (fout_desired < FOUT_0_MIN || fout_desired > FOUT_0_MAX) {
			return 0;
		}
		pll_reg = CLKPWR_PLL0;
		fvco_min = FVCO_0_MIN / 1000;
		fvco_max = FVCO_0_MAX / 1000;
		pdiv_min = PDIV_0_MIN;
		pdiv_max = PDIV_0_MAX;
		mdiv_min = MDIV_0_MIN;
		mdiv_max = MDIV_0_MAX;
	} else if (pll == 1) {
		if (fout_desired < FOUT_1_MIN || fout_desired > FOUT_1_MAX) {
			return 0;
		}
		pll_reg = CLKPWR_PLL1;
		fvco_min = FVCO_1_MIN / 1000;
		fvco_max = FVCO_1_MAX / 1000;
		pdiv_min = PDIV_1_MIN;
		pdiv_max = PDIV_1_MAX;
		mdiv_min = MDIV_1_MIN;
		mdiv_max = MDIV_1_MAX;
	} else {
		return 0;
	}

	fout_desired /= 1000;
	for (sdiv = 1; sdiv < 3; sdiv++) {
		fvco = fout_desired * (1 << sdiv);
		if (fvco >= fvco_min && fvco <= fvco_max) {
			break;
		}
	}
	if (sdiv > 3) {
		return 0;
	}

	fin = XTAL_CLK / 1000;
	diff_best = UINT32_MAX;
	fout_best = 0;
	for (pdiv = pdiv_max + 1; pdiv-- > pdiv_min;) {
		mdiv = (fout_desired * pdiv * (1 << sdiv) + fin - 1) / fin;
		if (mdiv < mdiv_min || mdiv > mdiv_max)
			continue;
		fout = fin * mdiv / (pdiv * (1 << sdiv));
		diff = abs(fout_desired - fout);
		if (diff < diff_best) {
			diff_best = diff;
			pdiv_best = pdiv;
			mdiv_best = mdiv;
			fout_best = fout;
		}
	}

	u32 new_pll = CLKPWR_PLL(pdiv_best, mdiv_best, sdiv);
	if (new_pll != readl(CLKPWR_BASE + pll_reg)) {
		writel(new_pll, CLKPWR_BASE + pll_reg);
	}

	return fout_best * 1000;
}

void lf1000_clock_apply(void)
{
	u32 pll0 = lf1000_clock_get_pll(0);
	u32 tmp = readl(CLKPWR_BASE + CLKPWR_CLKMODE);

	/* PLL1 Enable */
	tmp &= ~CLKPWR_CLKMODE_PLL1PWDN;

	/* APB Clock */
	tmp &= ~(CLKPWR_CLKMODE_BCLKSEL_MASK | CLKPWR_CLKMODE_BCLKDIV_MASK);
	tmp |= CLKPWR_CLKMODE_BCLKSEL_PLL0;
	tmp |= CLKPWR_CLKMODE_BCLKDIV(pll0 / 130000000 - 1);

	/* CPU Clock */
	tmp &= ~(CLKPWR_CLKMODE_CPUSEL_MASK | CLKPWR_CLKMODE_CPUDIV_MASK);
	tmp |= CLKPWR_CLKMODE_CPUSEL_PLL0;
	tmp |= CLKPWR_CLKMODE_CPUDIV(0);

	/* AHB Clock */
	tmp &= ~CLKPWR_CLKMODE_AHBDIV_MASK;
	tmp |= CLKPWR_CLKMODE_AHBDIV(pll0 / 130000000 - 1);

	writel(tmp, CLKPWR_BASE + CLKPWR_CLKMODE);

	/* Apply */
	tmp = readl(CLKPWR_BASE + CLKPWR_PWRMODE);
	writel(tmp | CLKPWR_PWRMODE_CHGPLL, CLKPWR_BASE + CLKPWR_PWRMODE);
	while(readl(CLKPWR_BASE + CLKPWR_PWRMODE) & CLKPWR_PWRMODE_CHGPLL)
		;
}
