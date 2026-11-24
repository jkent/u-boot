// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#pragma once

#define ECID_BASE (0xC001F800)

#define ECID_REG(x) (x)

#define ECID_ID(x)			ECID_REG(0x00 + (x) * 4)
#define ECID_CHIPNAME(x)		ECID_REG(0x10 + (x) * 4)
#define ECID_GUID(x)			ECID_REG(0x44 + (x) * 4)
#define ECID_EC				ECID_REG(0x54)
    #define ECID_EC_FENB		(1 << 6)
    #define ECID_EC_SET			(1 << 5)
    #define ECID_EC_SEN			(1 << 4)
    #define ECID_BONDINGID(x)		((x) & 3)
