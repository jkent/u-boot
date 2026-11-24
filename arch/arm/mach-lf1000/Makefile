# SPDX-License-Identifier: GPL-2.0+
#
# Copyright (C) 2026 Jeff Kent <jeff@jkent.net>

obj-y	:= lowlevel_init.o
obj-y	+= bch.o
obj-y	+= clock.o
obj-y	+= ecid.o
obj-y	+= power.o
obj-y	+= reset.o
obj-y	+= timer.o

ifeq ($(CONFIG_SPL_BUILD),y)
obj-y += spl.o
endif
