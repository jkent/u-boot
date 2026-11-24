// SPDX-License-Identifier: GPL-2.0+
/*
 * LF1000 serial driver
 *
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#include <clk.h>
#include <debug_uart.h>
#include <dm.h>
#include <fdtdec.h>
#include <serial.h>
#include <asm/io.h>
#include <dm/device_compat.h>
#include <linux/err.h>

#include "lf1000_clock.h"
#include "mach/gpio.h"
#include "mach/uart.h"


DECLARE_GLOBAL_DATA_PTR;

#define UART_FIFO_LEN 16

static int lf1000_serial_setbrg_internal(void __iomem *base, int baudrate)
{
	u16 test_brd = 0;
	int distance = INT_MAX;
	int best_baudrate = 0;
	int pll = 1;
	int clkdiv = 63;
	int brd = 65535;

	for (int test_pll = 2; test_pll-- > 0;) {
		const int test_pllclk = lf1000_clock_get_pll(test_pll);
		for (int test_clkdiv = 64; test_clkdiv-- > 0;) {
			const int test_clk = test_pllclk / (test_clkdiv + 1);
			if (test_clk > 50000000) {
				break;
			}
			test_brd = test_clk / (baudrate * 16) - 1;
			if (test_brd == 0) {
				continue;
			}
			const int test_baud = test_clk / ((test_brd + 1) * 16);
			int test_distance = baudrate - test_baud;
			if (abs(test_distance) < abs(distance)) {
				distance = test_distance;
				best_baudrate = test_baud;
				pll = test_pll;
				clkdiv = test_clkdiv;
				brd = test_brd;
			}
		}
	}

	/* If baudrate error is 2% or more, we don't apply it */
	if (abs(baudrate / best_baudrate) * 1000 / baudrate >= 20) {
		return -1;
	}
	writel(UART_CLKENB_CLKGENENB | UART_CLKENB_PCLKMODE,
			base + UART_CLKENB);
	writel(UART_CLKGEN_CLKDIV(clkdiv) | UART_CLKGEN_CLKSRCSEL(pll),
			base + UART_CLKGEN);
	writew(brd, base + UART_BRD);
	return best_baudrate;
}

static void lf1000_serial_init_pio(void __iomem *base)
{
	writew(UART_LCON_WORD_LEN_8, base + UART_LCON);
	writew(UART_UCON_TRANSMODE_INTPOLL | UART_UCON_RECVMODE_INTPOLL,
			base + UART_UCON);
	writew(UART_FCON_TX_FIFO_RESET | UART_FCON_RX_FIFO_RESET,
			base + UART_FCON);
}

#if !CONFIG_IS_ENABLED(DM_SERIAL)
static void lf1000_serial_setbrg(void)
{
	lf1000_serial_setbrg_internal((void __iomem *)CFG_UART_BASE,
				      gd->baudrate);
}

static int lf1000_serial_init(void)
{
	void __iomem *base = (void __iomem *)CFG_UART_BASE;

	lf1000_serial_init_pio(base);
	serial_setbrg();

	return 0;
}

static void lf1000_serial_putc(const char c)
{
	void __iomem *base = (void __iomem *)CFG_UART_BASE;

	if (c == '\n')
		serial_putc('\r');
	while (!(readw(base + UART_TRSTATUS) & UART_TRSTATUS_TXEMPTY))
		;
	writew(c, base + UART_THB);
}

static int lf1000_serial_getc(void)
{
	void __iomem *base = (void __iomem *)CFG_UART_BASE;

	while (!(readw(base + UART_TRSTATUS) & UART_TRSTATUS_RXREADY))
		schedule();
	return readw(base + UART_RHB);
}

static int lf1000_serial_tstc(void)
{
	void __iomem *base = (void __iomem *)CFG_UART_BASE;

	return !!(readw(base + UART_TRSTATUS) & UART_TRSTATUS_RXREADY);
}

static struct serial_device lf1000_serial_drv = {
	.name	= "lf1000_serial",
	.start	= lf1000_serial_init,
	.stop	= NULL,
	.setbrg = lf1000_serial_setbrg,
	.putc	= lf1000_serial_putc,
	.puts	= default_serial_puts,
	.getc	= lf1000_serial_getc,
	.tstc	= lf1000_serial_tstc,
};

void lf1000_serial_initialize(void)
{
	serial_register(&lf1000_serial_drv);
}

__weak
struct serial_device *default_serial_console(void)
{
	return &lf1000_serial_drv;
}
#else
struct lf1000_serial_plat {
	void __iomem *base;
	unsigned int clock;
};

static u32 lf1000_uart_rx_fifo_count(void __iomem *base)
{
	u16 fstatus = readw(base + UART_FSTATUS);

	if (fstatus & UART_FSTATUS_RX_FIFO_FULL)
		return UART_FIFO_LEN;
	return UART_FSTATUS_RX_FIFO_COUNT(fstatus);
}

static u32 lf1000_uart_tx_fifo_count(void __iomem *base)
{
	u16 fstatus = readw(base + UART_FSTATUS);

	if (fstatus & UART_FSTATUS_TX_FIFO_FULL)
		return UART_FIFO_LEN;
	return UART_FSTATUS_TX_FIFO_COUNT(fstatus);
}

static int lf1000_uart_reset_fifo(void __iomem *base)
{
	writew(UART_FCON_TX_FIFO_RESET | UART_FCON_RX_FIFO_RESET |
			UART_FCON_FIFO_EN, base + UART_FCON);
	while (readw(base + UART_FCON) &
			(UART_FCON_TX_FIFO_RESET | UART_FCON_RX_FIFO_RESET))
		;
	return 0;
}

static int lf1000_uart_init(void __iomem *base, int baudrate)
{
	writew(UART_LCON_WORD_LEN_8, base + UART_LCON);
	writew(UART_UCON_TRANSMODE_INTPOLL | UART_UCON_RECVMODE_INTPOLL,
			base + UART_FCON);
	writew(UART_FCON_FIFO_EN, base + UART_FCON);
	lf1000_serial_setbrg_internal(base, baudrate);
	return lf1000_uart_reset_fifo(base);
}

static int lf1000_serial_setbrg(struct udevice *dev, int baudrate)
{
	struct lf1000_serial_plat *plat = dev_get_plat(dev);
	int ret;

	ret =  lf1000_serial_setbrg_internal(plat->base, baudrate);
	if (ret < 0) {
		return ret;
	}
	return 0;
}

static int lf1000_serial_getc(struct udevice *dev)
{
	struct lf1000_serial_plat *plat = dev_get_plat(dev);

	if (lf1000_uart_rx_fifo_count(plat->base) == 0)
		return -EAGAIN;

	return readw(plat->base + UART_RHB);
}

static int lf1000_serial_pending(struct udevice *dev, bool input)
{
	struct lf1000_serial_plat *plat = dev_get_plat(dev);

	if (input)
		return (int) lf1000_uart_rx_fifo_count(plat->base);
	return (int) lf1000_uart_tx_fifo_count(plat->base);
}

static int lf1000_serial_putc(struct udevice *dev, const char ch)
{
	struct lf1000_serial_plat *plat = dev_get_plat(dev);

	if (lf1000_uart_tx_fifo_count(plat->base) >= UART_FIFO_LEN)
		return -EAGAIN;

	writew((unsigned char) ch, plat->base + UART_THB);
	return 0;
}

static const struct udevice_id lf1000_serial_ids[] = {
	{ .compatible = "mes,lf1000-serial" },
	{ }
};

static int lf1000_serial_probe(struct udevice *dev)
{
	struct lf1000_serial_plat *plat = dev_get_plat(dev);

	return lf1000_uart_init(plat->base, gd->baudrate);
}

__maybe_unused
static int lf1000_serial_of_to_plat(struct udevice *dev)
{
	struct lf1000_serial_plat *plat = dev_get_plat(dev);
	fdt_addr_t addr;
	struct clk clk;
	int ret;

	addr = dev_read_addr(dev);
	if (addr == FDT_ADDR_T_NONE)
		return -EINVAL;

	plat->base = (void __iomem *)(uintptr_t)addr;
	ret = clk_get_by_index(dev, 0, &clk);
	if (!ret) {
		ret = clk_get_rate(&clk);
		if (!IS_ERR_VALUE(ret))
			plat->clock = ret;
	} else if (ret != -ENOENT && ret != -ENODEV && ret != -ENOSYS) {
		dev_err(dev, "failed to get clock: %d\n", ret);
		return ret;
	}

	if (!plat->clock)
		plat->clock = dev_read_u32_default(dev, "clock-frequency", 0);

	if (!plat->clock) {
		dev_err(dev, "missing clock\n");
		return -EINVAL;
	}

	return 0;
}

const struct dm_serial_ops lf1000_serial_ops = {
	.putc = lf1000_serial_putc,
	.pending = lf1000_serial_pending,
	.getc = lf1000_serial_getc,
	.setbrg = lf1000_serial_setbrg,
};

U_BOOT_DRIVER(serial_lf1000) = {
	.name		= "serial_lf1000",
	.id		= UCLASS_SERIAL,
	.of_match	= lf1000_serial_ids,
	.of_to_plat	= of_match_ptr(lf1000_serial_of_to_plat),
	.plat_auto	= sizeof(struct lf1000_serial_plat),
	.probe		= lf1000_serial_probe,
	.ops		= &lf1000_serial_ops,
#if !CONFIG_IS_ENABLED(OF_CONTROL)
	.flags		= DM_FLAG_PRE_RELOC,
#endif
};
#endif

#ifdef CONFIG_DEBUG_UART_LF1000
void board_debug_uart_init(void)
{
	/* Configure GPIOA8 as UART0 TX */
	u32 tmp = readl(GPIOA_BASE + GPIO_ALTFNL) & ~(GPIO_ALTFN_MASK << 16);
	writel(tmp | (GPIO_ALTFN_ALTFN1 << 16), GPIOA_BASE + GPIO_ALTFNL);
}

static inline void _debug_uart_init(void)
{
#ifndef CONFIG_DEBUG_UART_SKIP_INIT
	void __iomem *base = (void __iomem *)CONFIG_VAL(DEBUG_UART_BASE);

	lf1000_serial_init_pio(base);
	u16 brd = CONFIG_DEBUG_UART_CLOCK / 16 / CONFIG_BAUDRATE - 1;
	writew(brd, base + UART_BRD);
	writel(UART_CLKGEN_CLKDIV(39) | UART_CLKGEN_CLKSRCSEL(1),
			base + UART_CLKGEN);
	writel(UART_CLKENB_CLKGENENB | UART_CLKENB_PCLKMODE,
			base + UART_CLKENB);
#endif
}

static inline void _debug_uart_putc(int ch)
{
	void __iomem *base = (void __iomem *)CONFIG_VAL(DEBUG_UART_BASE);

	while (!(readw(base + UART_TRSTATUS) & UART_TRSTATUS_TXDONE))
		;
	writew(ch, base + UART_THB);
}

DEBUG_UART_FUNCS
#endif
