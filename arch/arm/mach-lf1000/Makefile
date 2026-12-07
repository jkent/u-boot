# SPDX-License-Identifier: GPL-2.0+
#
# Copyright (C) 2026 Jeff Kent <jeff@jkent.net>

obj-y	+= bch.o
obj-y	+= checkboard.o
obj-y	+= clock.o
obj-y	+= dram.o
obj-y	+= ecid.o
obj-y	+= power.o
obj-y	+= reset.o
obj-y	+= timer.o

ifneq ($(CONFIG_XPL_BUILD),y)
obj-$(CONFIG_CMD_POWEROFF) += cmd_poweroff.o
endif

obj-$(CONFIG_SPL_BUILD) += spl.o spl_uart.o
