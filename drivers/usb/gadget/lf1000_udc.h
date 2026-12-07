// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#pragma once

#define LF1000_ENDPOINTS_NUM 3

enum ep0_state {
	EP0_STATE_IDLE,
	EP0_STATE_DATA,
	EP0_STATE_STATUS,
	EP0_STATE_STALL,
};

struct lf1000_ep {
	struct usb_ep			endpoint;
	struct list_head		request_list;
	struct lf1000_udc		*udc;
	void __iomem			*fifo;

	u8				number;
	u8				type;
	char				name[20];
	unsigned			direction:1;
	unsigned			stall:1;
};

struct lf1000_udc {
	struct usb_gadget		gadget;
	struct usb_gadget_driver	*gadget_driver;
	void __iomem			*regs;
	struct clk			*ref_clk;
	spinlock_t			lock;

#if defined(__UBOOT__) && CONFIG_IS_ENABLED(DM_USB)
	struct udevice			*dev;
#else
	struct device			*dev;
#endif

	struct lf1000_ep		*eps[LF1000_ENDPOINTS_NUM];

	enum ep0_state			ep0_state;
	struct usb_ctrlrequest		setup;
	struct usb_request		*ep0_req;
	u16				devstatus;
};

static inline struct lf1000_ep *endpoint_to_ep(struct usb_ep *endpoint)
{
	return container_of(endpoint, struct lf1000_ep, endpoint);
}

static inline struct lf1000_udc *gadget_to_udc(struct usb_gadget *gadget)
{
	return container_of(gadget, struct lf1000_udc, gadget);
}
