// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#include <clk.h>
#include <dm.h>
#include <dm/device_compat.h>
#include <linux/delay.h>
#include <linux/io.h>
#include <linux/usb/ch9.h>
#include <linux/usb/gadget.h>

#include "lf1000_udc.h"
#include "mach/udc.h"


#define udc_read(reg) readw(udc->regs + reg)
#define udc_write(reg, value) writew(value, udc->regs + reg)
#define udc_setbits(reg, set) ({ \
	u16 __tmp = udc_read(reg); \
	__tmp |= (set); \
	udc_write(reg, __tmp); \
})
#define udc_clrbits(reg, clr) ({ \
	u16 __tmp = udc_read(reg); \
	__tmp &= ~(clr); \
	udc_write(reg, __tmp); \
})
#define udc_clrsetbits(reg, clr, set) ({ \
	u16 __tmp = udc_read(reg); \
	__tmp &= ~(clr); \
	__tmp |= (set); \
	udc_write(reg, __tmp); \
})

/******************************************************************************/
/* FIFOs */

static size_t lf1000_fifo_read(struct lf1000_ep *ep, void *buf, size_t len)
{
	struct lf1000_udc	*udc = ep->udc;
	unsigned		fifo_empty;
	size_t			count, bytes_read = 0;;
	u32			word;

	udc_write(UDC_IR, ep->number);

	fifo_empty = !(UDC_ESR_PSIF(udc_read(UDC_ESR)));
	if (ep->number != 0 && fifo_empty)
		return 0;

	count = udc_read(UDC_BRCR) * sizeof(u16);
	if (count == 0)
		return 0;

	if ((ep->number == 0 && udc_read(UDC_EP0SR) & UDC_EP0SR_LWO) ||
			(ep->number != 0 && udc_read(UDC_ESR) & UDC_ESR_LWO))
		count--;

	if (len >= count) {
		if (unlikely((uintptr_t) buf & 1)) {
			while (count > 1) {
				word = readw(ep->fifo);
				*(u8 *) buf++ = (u8) (word & 0xff);
				*(u8 *) buf++ = (u8) (word >> 8);
				bytes_read += 2;
				count -= 2;
			}
		} else {
			while (count > 1) {
				*(u16 *) buf = readw(ep->fifo);
				buf += 2;
				bytes_read += 2;
				count -= 2;
			}
		}

		if (count) {
			word = readw(ep->fifo);
			*(u8 *) buf = (u8) (word & 0xff);
			bytes_read++;
		}
	} else if (ep->number == 0) {
		while (count > 1) {
			(void) readw(ep->fifo);
			count -= 2;
		}
		if (count) {
			(void) readw(ep->fifo);
		}
		return 0;
	} else {
		udc_write(UDC_ECR, UDC_ECR_FLUSH);
		return 0;
	}

	return bytes_read;
}

static size_t lf1000_fifo_write(struct lf1000_ep *ep, const void *buf,
		size_t len)
{
	struct lf1000_udc	*udc = ep->udc;
	unsigned		fifo_nonempty;
	size_t			bytes_written = 0;
	u16			word;


	udc_write(UDC_IR, ep->number);

	fifo_nonempty = !!(UDC_ESR_PSIF(udc_read(UDC_ESR)));
	if (ep->number != 0 && fifo_nonempty)
		return 0;

	if (len > ep->endpoint.maxpacket)
		len = ep->endpoint.maxpacket;

	udc_write(UDC_BWCR, len);

	if (unlikely((uintptr_t) buf & 1)) {
		while (len > 1) {
			word = *(u8 *) buf++ & 0xff;
			word |= *(u8 *) buf++ << 8;
			writew(word, ep->fifo);
			bytes_written++;
			len -= 2;
		}
	} else {
		while (len > 1) {
			writew(*(u16 *) buf, ep->fifo);
			buf += 2;
			bytes_written += 2;
			len -= 2;
		}
	}

	if (len) {
		word = *(u8 *) buf++;
		writew(word, ep->fifo);
		bytes_written++;
	}

	return bytes_written;
}

/******************************************************************************/
/* Requests */

static struct usb_request *lf1000_req_alloc(struct usb_ep *endpoint, gfp_t gf)
{
	struct lf1000_ep	*ep = endpoint_to_ep(endpoint);
	struct lf1000_udc	*udc = ep->udc;
	struct usb_request	*req;

	if (ep->number == 0 && udc->ep0_req) {
		return udc->ep0_req;
	}
	req = kzalloc(sizeof(struct usb_request), gf);
	if (!req)
		return NULL;
	if (ep->number == 0) {
		udc->ep0_req = req;
	}
	INIT_LIST_HEAD(&req->list);
	return req;
}

static void lf1000_req_free(struct usb_ep *endpoint, struct usb_request *req)
{
	kfree(req);
}

static void lf1000_udc_request_complete(struct lf1000_ep *ep,
		struct usb_request *req, int status)
{
	struct lf1000_udc	*udc = ep->udc;

	list_del(&req->list);
	if (req->status == -EINPROGRESS)
		req->status = status;

	if (req->complete) {
		req->complete(&ep->endpoint, req);
	}

	if (ep->number == 0 && udc->ep0_state == EP0_STATE_DATA) {
		ep->direction = !ep->direction;
		udc->ep0_state = EP0_STATE_STATUS;
	}
}

static void lf1000_req_remove(struct lf1000_udc *udc, struct lf1000_ep *ep)
{
	struct usb_request	*req;

	while ((req = list_first_entry_or_null(&ep->request_list,
				struct usb_request, list)))
		lf1000_udc_request_complete(ep, req, -ESHUTDOWN);
}

static int lf1000_req_read(struct lf1000_ep *ep, struct usb_request *req)
{
	size_t		pkt_len;
	size_t		chunk = req->length - req->actual;
	void		*buf = req->buf + req->actual;
	unsigned	is_short;

	pkt_len = lf1000_fifo_read(ep, buf, chunk);
	req->actual += pkt_len;
	is_short = pkt_len < ep->endpoint.maxpacket;

	if (pkt_len == 0 && req->actual == 0)
		return 0;

	if (is_short || req->actual == req->length) {
		lf1000_udc_request_complete(ep, req, 0);
		return 1;
	}
	return 0;
}

static int lf1000_req_write(struct lf1000_ep *ep, struct usb_request *req)
{
	size_t	chunk = req->length - req->actual;
	void	*buf = req->buf + req->actual;

	if (chunk > ep->endpoint.maxpacket)
		chunk = ep->endpoint.maxpacket;

	req->actual = lf1000_fifo_write(ep, buf, chunk);

	if (req->actual == req->length) {
		if (chunk == ep->endpoint.maxpacket && req->zero)
			return 0;
		lf1000_udc_request_complete(ep, req, 0);
		return 1;
	}
	return 0;
}

static int lf1000_req_queue(struct usb_ep *endpoint,
		struct usb_request *request, gfp_t gf)
{
	struct lf1000_ep	*ep = endpoint_to_ep(endpoint);
	struct lf1000_udc	*udc = ep->udc;
	unsigned long		flags;
	unsigned		launch = false;

	request->status = -EINPROGRESS;
	request->actual = 0;

	spin_lock_irqsave(&udc->lock, flags);

	if (request->length == 0) {
		spin_unlock(&udc->lock);
		lf1000_udc_request_complete(ep, request, 0);
		spin_lock(&udc->lock);
	} else {
		if (list_empty(&ep->request_list)) {
			launch = true;
		}
		list_add_tail(&request->list, &ep->request_list);
		if (launch) {
			if (ep->direction) {
				lf1000_req_write(ep, request);
			} else if (ep->number != 0) {
				lf1000_req_read(ep, request);
			}
		}
	}

	spin_unlock_irqrestore(&udc->lock, flags);

	udc_setbits(UDC_EIER, BIT(ep->number));

	return 0;
}

static int lf1000_req_dequeue(struct usb_ep *endpoint,
		struct usb_request *request)
{
	struct lf1000_ep	*ep = endpoint_to_ep(endpoint);
	struct lf1000_udc __maybe_unused *udc = ep->udc;
	struct usb_request	*req;
	unsigned long		flags;

	spin_lock_irqsave(&udc->lock, flags);

	list_for_each_entry(req, &ep->request_list, list) {
		if (req == request)
			break;
	}

	if (req != request) {
		return -EINVAL;
	}

	spin_unlock_irqrestore(&udc->lock, flags);

	lf1000_udc_request_complete(ep, req, -ECONNRESET);

	return 0;
}

static void lf1000_req_stop_all(struct lf1000_udc *udc)
{
	u8	epnum;

	for (epnum = 1; epnum < LF1000_ENDPOINTS_NUM; epnum++) {
		struct lf1000_ep *ep;

		ep = udc->eps[epnum];
		if (!ep || !ep->endpoint.enabled)
			continue;
		lf1000_req_remove(udc, ep);
	}
}

/******************************************************************************/
/* Endpoint management */

static void lf1000_ep_stall(struct lf1000_ep *ep, int value)
{
	struct lf1000_udc	*udc = ep->udc;

	if (ep->number == 0) {
		if (value) {
			udc_setbits(UDC_EP0CR, UDC_EP0CR_ESS);
			udc_setbits(UDC_EIER, BIT(0));
		} else {
			udc_clrbits(UDC_EP0CR, UDC_EP0CR_ESS);
			udc_write(UDC_EP0SR, UDC_EP0SR_SHT);
		}
	} else {
		udc_write(UDC_IR, ep->number);
		if (value)
			udc_setbits(UDC_ECR, UDC_ECR_ESS);
		else {
			udc_clrsetbits(UDC_ECR, UDC_ECR_INPKTHLD |
					UDC_ECR_OUTPKTHLD | UDC_ECR_ESS,
					UDC_ECR_FLUSH);
			udc_write(UDC_ESR, UDC_ESR_FSC | UDC_ESR_FFS);
			udc_write(UDC_EIR, BIT(ep->number));
		}
		ep->stall = value;
	}
}

static void lf1000_ep_clear_all_stall(struct lf1000_udc *udc)
{
	u8	epnum;

	for (epnum = 1; epnum < LF1000_ENDPOINTS_NUM; epnum++) {
		struct lf1000_ep *ep;

		ep = udc->eps[epnum];
		if (!ep || !ep->stall)
			continue;

		lf1000_ep_stall(ep, false);
	}
}

static int lf1000_ep_set_halt(struct usb_ep *endpoint, int value)
{
	struct lf1000_ep	*ep = endpoint_to_ep(endpoint);
	struct lf1000_udc	*udc = ep->udc;
	unsigned		fifo_empty;
	unsigned long		flags;
	int			ret = 0;

	spin_lock_irqsave(&udc->lock, flags);

	udc_write(UDC_IR, ep->number);
	fifo_empty = !(UDC_ESR_PSIF(udc_read(UDC_ESR)));
	size_t count = udc_read(UDC_BRCR) * sizeof(u16);

	if (ep->direction && (!list_empty(&ep->request_list) || count)) {
		ret = -EAGAIN;
	} else {
		lf1000_ep_stall(ep, value);
	}

	spin_unlock_irqrestore(&udc->lock, flags);

	return ret;
}

static void lf1000_ep_flush(struct lf1000_ep *ep)
{
	struct lf1000_udc	*udc = ep->udc;

	udc_write(UDC_IR, ep->number);
	udc_setbits(UDC_ECR, UDC_ECR_FLUSH);
}

static int lf1000_ep_enable(struct usb_ep *endpoint,
		const struct usb_endpoint_descriptor *desc)
{
	struct lf1000_ep	*ep = endpoint_to_ep(endpoint);
	struct lf1000_udc	*udc = ep->udc;
	unsigned long		flags;
	u8			number, in;

	if (ep->number == 0) {
		dev_err(udc->dev, "attempted to enable ep0\n");
		return -EINVAL;
	}

	if (ep->endpoint.enabled) {
		dev_warn(udc->dev, "attempted to re-enable %s\n",
				endpoint->name);
		return -EBUSY;
	}

	number = desc->bEndpointAddress & USB_ENDPOINT_NUMBER_MASK;
	if (number == 0 || number >= LF1000_ENDPOINTS_NUM) {
		return -EINVAL;
	}
	in = !!(desc->bEndpointAddress & USB_ENDPOINT_DIR_MASK);

	spin_lock_irqsave(&udc->lock, flags);

	ep->endpoint.desc = desc;
	ep->endpoint.enabled = true;
	ep->number = number;
	ep->direction = in;

	lf1000_ep_stall(ep, false);

	/* disable endpoint interrupt */
	udc_clrbits(UDC_EIER, BIT(number));
	udc_write(UDC_EIR, BIT(number));

	/* reset endpoint */
	udc_write(UDC_IR, number);
	udc_clrbits(UDC_EDR, BIT(number));
	udc_clrbits(UDC_DCR, UDC_DCR_DEN);
	udc_write(UDC_ECR, UDC_ECR_TNPMF(3) | UDC_ECR_FLUSH | UDC_ECR_CDP);
	udc_write(UDC_ECR, 0);

	/* set direction */
	udc_clrsetbits(UDC_EDR, in ? 0 : BIT(number), in ? BIT(number) : 0);

	switch (usb_endpoint_type(desc)) {
	case USB_ENDPOINT_XFER_ISOC:
		udc_setbits(UDC_ECR, UDC_ECR_TNPMF(3) | UDC_ECR_IME);
		break;
	case USB_ENDPOINT_XFER_INT:
		udc_setbits(UDC_ECR, UDC_ECR_IEMS);
		fallthrough;
	case USB_ENDPOINT_XFER_BULK:
	default:
		udc_clrbits(UDC_ECR, UDC_ECR_IME);
		break;
	}

	/* set/allocate maxpacket size */
	udc_write(UDC_MPR, endpoint->maxpacket);

	/* clear stall */
	udc_clrbits(UDC_ECR, UDC_ECR_ESS);

	/* clear status flags */
	udc_write(UDC_ESR, UDC_ESR_FUDR | UDC_ESR_FOVF | UDC_ESR_OSD |
			UDC_ESR_DTCZ | UDC_ESR_SPT | UDC_ESR_FFS |
			UDC_ESR_FSC | UDC_ESR_TPS);

	/* clear and enable endpoint interrupt */
	udc_write(UDC_EIR, BIT(number));

	spin_unlock_irqrestore(&udc->lock, flags);

	return 0;
}

static int lf1000_ep_disable(struct usb_ep *endpoint)
{
	struct lf1000_ep	*ep = endpoint_to_ep(endpoint);
	struct lf1000_udc	*udc = ep->udc;
	unsigned long		flags;

	if (ep->number == 0) {
		dev_err(udc->dev, "attempted to disable ep0\n");
		return -EINVAL;
	}

	if (!ep->endpoint.enabled) {
		dev_warn(udc->dev, "attempted to re-disable %s\n",
				endpoint->name);
		return -EBUSY;
	}

	spin_lock_irqsave(&udc->lock, flags);

	lf1000_req_remove(udc, ep);
	ep->endpoint.enabled = false;

	udc_clrbits(UDC_EIER, BIT(ep->number));
	udc_clrbits(UDC_EDR, BIT(ep->number));
	udc_write(UDC_IR, BIT(ep->number));
	udc_write(UDC_MPR, 0);
	udc_write(UDC_ECR, UDC_ECR_TNPMF(3) | UDC_ECR_FLUSH | UDC_ECR_CDP);
	udc_write(UDC_ECR, 0);

	spin_unlock_irqrestore(&udc->lock, flags);

	return 0;
}

static void lf1000_ep_reset_all(struct lf1000_udc *udc)
{
	/* reset EP0 */
	lf1000_req_remove(udc, udc->eps[0]);
	udc_write(UDC_IR, 0);
	udc_write(UDC_MPR, 0);
	udc_write(UDC_EP0SR, UDC_EP0SR_SHT | UDC_EP0SR_TST);

	/* reset other EPs */
	udc_write(UDC_EDR, 0);
	for (int ep_idx = 1; ep_idx < LF1000_ENDPOINTS_NUM; ep_idx++) {
		lf1000_req_remove(udc, udc->eps[ep_idx]);
		udc_write(UDC_IR, ep_idx);
		udc_write(UDC_MPR, 0);
		udc_clrbits(UDC_DCR, UDC_DCR_DEN);
		udc_write(UDC_ECR, UDC_ECR_TNPMF(3) | UDC_ECR_FLUSH |
				UDC_ECR_CDP);
	}
}

static const struct usb_ep_ops lf1000_udc_gadget_ep_ops = {
	.enable			= lf1000_ep_enable,
	.disable		= lf1000_ep_disable,
	.alloc_request		= lf1000_req_alloc,
	.free_request		= lf1000_req_free,
	.queue			= lf1000_req_queue,
	.dequeue		= lf1000_req_dequeue,
	.set_halt		= lf1000_ep_set_halt,
};

/******************************************************************************/
/* Endpoint list init/cleanup */

static struct usb_endpoint_descriptor lf1000_ep0_desc = {
	.bLength		= USB_DT_ENDPOINT_SIZE,
	.bDescriptorType	= USB_DT_ENDPOINT,
	.bmAttributes		= USB_ENDPOINT_XFER_CONTROL,
};

static int lf1000_endpoints_init(struct lf1000_udc *udc)
{
	struct lf1000_ep	*ep;
	u8			epnum;

	INIT_LIST_HEAD(&udc->gadget.ep_list);

	for (epnum = 0; epnum < LF1000_ENDPOINTS_NUM; epnum++) {
		ep = kzalloc(sizeof(*ep), GFP_KERNEL);
		if (!ep)
			return -ENOMEM;

		INIT_LIST_HEAD(&ep->request_list);
		ep->udc = udc;
		ep->fifo = udc->regs + UDC_BR(epnum);
		ep->number = epnum;
		ep->direction = ep->number & 1;
		udc->eps[epnum] = ep;

		INIT_LIST_HEAD(&ep->endpoint.ep_list);
		ep->endpoint.name = ep->name;
		ep->endpoint.ops = &lf1000_udc_gadget_ep_ops;

		if (epnum == 0) {
			strcpy(ep->name, "ep0");
			ep->endpoint.desc = &lf1000_ep0_desc;
			ep->endpoint.enabled = true;
			usb_ep_set_maxpacket_limit(&ep->endpoint, 64);
			udc->gadget.ep0 = &ep->endpoint;
		} else {
			snprintf(ep->name, sizeof(ep->name), "ep%d%s", epnum,
					ep->direction ? "in" : "out");
			usb_ep_set_maxpacket_limit(&ep->endpoint, 512);
			list_add_tail(&ep->endpoint.ep_list,
					&udc->gadget.ep_list);
		}
	}

	return 0;
}

static void lf1000_endpoints_free(struct lf1000_udc *udc)
{
	struct lf1000_ep	*ep;
	u8			epnum;

	for (epnum = 0; epnum < LF1000_ENDPOINTS_NUM; epnum++) {
		ep = udc->eps[epnum];
		if (!ep)
			continue;

		if (epnum != 0)
			list_del(&ep->endpoint.ep_list);

		kfree(ep);
	}
}

/******************************************************************************/
/* Core init/cleanup */

static void lf1000_udc_enable_irq(struct lf1000_udc * udc)
{
	udc_setbits(UDC_SCR, UDC_SCR_HRESE | UDC_SCR_HSUSPE | UDC_SCR_RRDE |
			UDC_SCR_SPDEN | UDC_SCR_VBUSONEN | UDC_SCR_VBUSOFFEN);
	udc_write(UDC_EIR, BIT(0));
	udc_setbits(UDC_EIER, BIT(0));
}

static void lf1000_udc_disable_irq(struct lf1000_udc *udc)
{
	/* disable all interrupts */
	udc_write(UDC_SCR, UDC_SCR_RRDE);
	udc_write(UDC_EIER, 0);

	/* clear all interrupt status */
	udc_write(UDC_SSR, 0xFFFF);
	udc_write(UDC_EIR, 0xFFFF);
	udc_setbits(UDC_TR, 0);
}

static int lf1000_udc_get_frame(struct usb_gadget *gadget)
{
	struct lf1000_udc	*udc = gadget_to_udc(gadget);

	return UDC_FNR_FN(udc_read(UDC_FNR));
}

static int lf1000_udc_wakeup(struct usb_gadget *gadget)
{
	struct lf1000_udc	*udc = gadget_to_udc(gadget);
	unsigned long		flags = 0;
	int			ret = -EINVAL;

	spin_lock_irqsave(&udc->lock, flags);
	if (udc->devstatus & (1 << USB_DEVICE_REMOTE_WAKEUP)) {
		udc_setbits(UDC_SCR, UDC_SCR_MFRM);
		ret = 0;
	}
	spin_unlock_irqrestore(&udc->lock, flags);

	return ret;
}

static int lf1000_udc_set_selfpowered(struct usb_gadget *gadget,
		int is_selfpowered)
{
	struct lf1000_udc	*udc = gadget_to_udc(gadget);
	unsigned long		flags;

	spin_lock_irqsave(&udc->lock, flags);
	if (is_selfpowered)
		udc->devstatus |= 1 << USB_DEVICE_SELF_POWERED;
	else
		udc->devstatus &= ~(1 << USB_DEVICE_SELF_POWERED);
	spin_unlock_irqrestore(&udc->lock, flags);

	return 0;
}

static int lf1000_udc_pullup(struct usb_gadget *gadget, int is_on)
{
	struct lf1000_udc	*udc = gadget_to_udc(gadget);

	if (is_on)
		udc_setbits(UDC_USERTEST, UDC_USERTEST_VBUSENB);
	else
		udc_clrbits(UDC_USERTEST, UDC_USERTEST_VBUSENB);
	udelay(2000);

	return 0;
}

static int lf1000_udc_start(struct usb_gadget *gadget,
		struct usb_gadget_driver *driver)
{
	struct lf1000_udc	*udc = gadget_to_udc(gadget);
	unsigned long		flags;
	int ret = 0;

	spin_lock_irqsave(&udc->lock, flags);

	if (udc->gadget_driver) {
		dev_err(udc->dev, "%s is already bound to %s\n",
				udc->gadget.name,
				udc->gadget_driver->function);
		ret = -EBUSY;
		goto err;
	}

	udc->gadget_driver = driver;

	udc->ep0_state = EP0_STATE_IDLE;

	lf1000_udc_enable_irq(udc);

	udc_clrbits(UDC_PCR, UDC_PCR_PCE);

err:
	spin_unlock_irqrestore(&udc->lock, flags);

	return ret;
}

static int lf1000_udc_stop(struct usb_gadget *gadget)
{
	struct lf1000_udc	*udc = gadget_to_udc(gadget);
	unsigned long		flags;

	spin_lock_irqsave(&udc->lock, flags);
	lf1000_udc_disable_irq(udc);
	lf1000_ep_reset_all(udc);
	udc_write(UDC_FAR, 0);
	udc_setbits(UDC_PCR, UDC_PCR_PCE);
	spin_unlock_irqrestore(&udc->lock, flags);

	return 0;
}

static struct usb_ep *lf1000_find_ep(struct usb_gadget *gadget,
				     const char *name)
{
	struct usb_ep	*ep;

	list_for_each_entry(ep, &gadget->ep_list, ep_list) {
		if (!strcmp(ep->name, name))
			return ep;
	}

	return NULL;
}

static struct usb_ep *lf1000_udc_match_ep(struct usb_gadget *gadget,
		struct usb_endpoint_descriptor *desc,
		struct usb_ss_ep_comp_descriptor *comp_desc)
{
	if (usb_endpoint_is_bulk_in(desc))
		return lf1000_find_ep(gadget, "ep1in");
	if (usb_endpoint_is_bulk_out(desc))
		return lf1000_find_ep(gadget, "ep2out");
	if (usb_endpoint_is_int_in(desc))
		return lf1000_find_ep(gadget, "ep3in");

	return NULL;
}

static const struct usb_gadget_ops lf1000_udc_gadget_ops = {
	.get_frame		= lf1000_udc_get_frame,
	.wakeup			= lf1000_udc_wakeup,
	.set_selfpowered	= lf1000_udc_set_selfpowered,
	.pullup			= lf1000_udc_pullup,
	.udc_start		= lf1000_udc_start,
	.udc_stop		= lf1000_udc_stop,
	.match_ep		= lf1000_udc_match_ep,
};

/******************************************************************************/
/* UDC Initialization */

static int lf1000_udc_init(struct lf1000_udc *udc)
{
	int	ret;

	udc->gadget.ops		= &lf1000_udc_gadget_ops;
	udc->gadget.max_speed	= USB_SPEED_HIGH;
	udc->gadget.speed	= USB_SPEED_UNKNOWN;
	udc->gadget.name	= "lf1000-udc";

	udc_setbits(UDC_PCR, UDC_PCR_PCE);

	ret = lf1000_endpoints_init(udc);
	if (ret)
		return ret;

	ret = usb_add_gadget_udc((struct device *) udc->dev, &udc->gadget);
	if (ret) {
		dev_err(udc->dev, "failed to regisger udc\n");
		goto err;
	}

	return 0;

err:
	lf1000_endpoints_free(udc);

	return ret;
}

static void lf1000_udc_exit(struct lf1000_udc *udc)
{
	usb_del_gadget_udc(&udc->gadget);

	lf1000_endpoints_free(udc);
}

static void lf1000_udc_reset(struct lf1000_udc *udc)
{
	if (!udc->gadget_driver)
		return;

	if (udc->gadget.speed != USB_SPEED_UNKNOWN) {
		spin_unlock(&udc->lock);
		usb_gadget_udc_reset(&udc->gadget, udc->gadget_driver);
		spin_lock(&udc->lock);
	}
}

/******************************************************************************/
/* Interrupt handling */

#define SETUP(type, request) (((type) << 8) | (request))

static void lf1000_udc_setup(struct lf1000_udc *udc)
{
	u8	number, in;
	int	status;

	size_t count = lf1000_fifo_read(udc->eps[0], &udc->setup,
		sizeof(udc->setup));
	if (count != sizeof(udc->setup)) {
		udc->ep0_state = EP0_STATE_IDLE;
		return;
	}
	udc_write(UDC_EP0SR, UDC_EP0SR_RSR);
	udc_clrbits(UDC_EIER, BIT(0));

	udc->eps[0]->direction = !!(udc->setup.bRequestType & USB_DIR_IN);
	udc->ep0_state = EP0_STATE_DATA;
	if (udc->setup.wLength == 0) {
		udc->ep0_state = EP0_STATE_STATUS;
		udc->eps[0]->direction = !udc->eps[0]->direction;
	}

	switch (SETUP(udc->setup.bRequestType, udc->setup.bRequest)) {
	case SETUP(USB_RECIP_ENDPOINT, USB_REQ_CLEAR_FEATURE):
		number = udc->setup.wIndex & USB_ENDPOINT_NUMBER_MASK;
		in = !!(udc->setup.wIndex & USB_ENDPOINT_DIR_MASK);

		if (udc->setup.wValue != 0 || udc->setup.wLength != 0)
			break;
		if (number >= LF1000_ENDPOINTS_NUM)
			break;
		if (!udc->eps[number]->endpoint.enabled)
			break;
		lf1000_ep_stall(udc->eps[number], false);
		return;

	case SETUP(USB_RECIP_DEVICE, USB_REQ_SET_ADDRESS):
		return;

	case SETUP(USB_DIR_IN | USB_RECIP_DEVICE, USB_REQ_GET_STATUS):
		udc->ep0_req->length = sizeof(udc->devstatus);
		udc->ep0_req->buf = (void *) &udc->devstatus;
		usb_ep_queue(udc->gadget.ep0, udc->ep0_req, 0);
		return;

	default:
		break;
	}

	if (udc->gadget_driver)
		status = udc->gadget_driver->setup(&udc->gadget, &udc->setup);
	else
		status = -ENODEV;

	if (status)
		udc->ep0_state = EP0_STATE_STALL;
}

static int lf1000_udc_ep0_irq(struct lf1000_ep *ep, u16 esr)
{
	struct lf1000_udc	*udc = ep->udc;
	struct usb_request	*req;

	req = list_first_entry_or_null(&ep->request_list, struct usb_request,
			list);

	switch (udc->ep0_state) {
	case EP0_STATE_IDLE:
		/* just completed a status IN */
		if (esr & UDC_EP0SR_TST) {
			udc_write(UDC_EP0SR, UDC_EP0SR_TST);
		} else if (esr & UDC_EP0SR_RSR) {
			lf1000_udc_setup(udc);
			break;
		}
		return 0;

	case EP0_STATE_DATA:
		if (ep->direction) {
			if (esr & UDC_EP0SR_TST) {
				udc_write(UDC_EP0SR, UDC_EP0SR_TST);
			}
			if (req && lf1000_req_write(ep, req)) {
				break;
			}
			return 0;
		} else {
			if (req) {
				lf1000_req_read(ep, req);
			}
			udc_write(UDC_EP0SR, UDC_EP0SR_RSR);
		}
		break;

	case EP0_STATE_STATUS:
		if (esr & UDC_EP0SR_TST) {
			udc_write(UDC_EP0SR, UDC_EP0SR_TST);
		}
		udc->ep0_state = EP0_STATE_IDLE;
		return 0;

	case EP0_STATE_STALL:
		lf1000_ep_stall(ep, true);
		udc->ep0_state = EP0_STATE_IDLE;
		return 0;
	}

	return 1;
}

static void lf1000_udc_ep_irq(struct lf1000_ep *ep, u16 esr)
{
	struct lf1000_udc	*udc = ep->udc;
	struct usb_request	*req;

	req = list_first_entry_or_null(&ep->request_list,
			struct usb_request, list);

	/* isoc FIFO underflow */
	if (unlikely(esr & UDC_ESR_FUDR)) {
		udc_write(UDC_ESR, UDC_ESR_FUDR);
	}

	/* isoc FIFO overflow */
	if (unlikely(esr & UDC_ESR_FOVF)) {
		udc_write(UDC_ESR, UDC_ESR_FOVF);
	}

	/* FIFO flushed */
	if (unlikely(esr & UDC_ESR_FFS)) {
		udc_write(UDC_ESR, UDC_ESR_FFS);
	}

	/* data IN */
	if (esr & UDC_ESR_TPS) {
		udc_write(UDC_ESR, UDC_ESR_TPS);
		if (req && lf1000_req_write(ep, req)) {
			req = list_first_entry_or_null(
					&ep->request_list,
					struct usb_request,
					list);
			if (req) {
				lf1000_req_write(ep, req);
			}
		}
	}

	/* data OUT */
	if (esr & UDC_ESR_RPS) {
		if (req) {
			lf1000_req_read(ep, req);
		}
		if (ep->stall)
			lf1000_ep_flush(ep);
		udc_write(UDC_ESR, UDC_ESR_RPS);
	}
}

static void lf1000_udc_handle_interrupt(struct lf1000_udc *udc)
{
	u16		saved_ir, eir, ssr, esr;
	u8		epnum;
	unsigned long	flags;

	spin_lock_irqsave(&udc->lock, flags);
	saved_ir = udc_read(UDC_IR);

	ssr = udc_read(UDC_SSR);
	udc_write(UDC_SSR, ssr);
	udc_clrbits(UDC_TR, 0);
	eir = udc_read(UDC_EIR);
	udc_write(UDC_EIR, eir);

	/* speed detection end */
	if (ssr & UDC_SSR_SDE) {
		if (ssr & UDC_SSR_HSP) {
			udc->gadget.speed = USB_SPEED_HIGH;
		} else {
			udc->gadget.speed = USB_SPEED_FULL;
		}
	}

	/* host forced suspend */
	if (ssr & UDC_SSR_HFSUSP) {
		if (udc->gadget.speed != USB_SPEED_UNKNOWN &&
				udc->gadget_driver != NULL &&
				udc->gadget_driver->suspend) {
			udc->gadget_driver->suspend(&udc->gadget);
		}
	}

	/* host forced resume */
	if (ssr & UDC_SSR_HFRM) {
		if (udc->gadget.speed != USB_SPEED_UNKNOWN &&
				udc->gadget_driver != NULL &&
				udc->gadget_driver->resume) {
			udc->gadget_driver->resume(&udc->gadget);
		}
	}

	/* host forced reset */
	if (ssr & UDC_SSR_HFRES) {
		lf1000_udc_reset(udc);
		lf1000_req_stop_all(udc);
		lf1000_ep_clear_all_stall(udc);
		udc_write(UDC_FAR, 0);
	}

	/* handle endpoint 0 */
	if (eir & BIT(0)) {
		struct lf1000_ep *ep = endpoint_to_ep(udc->gadget.ep0);
		esr = udc_read(UDC_EP0SR);

		if (unlikely(esr & UDC_EP0SR_SHT)) {
			lf1000_ep_stall(udc->eps[0], false);
			udc->ep0_state = EP0_STATE_IDLE;
		}

		while (lf1000_udc_ep0_irq(ep, esr))
			;
	}

	/* handle other endpoints */
	for (epnum = 1; epnum < LF1000_ENDPOINTS_NUM; epnum++) {
		if (eir & BIT(epnum)) {
			struct lf1000_ep *ep = udc->eps[epnum];
			udc_write(UDC_IR, epnum);
			esr = udc_read(UDC_ESR);
			lf1000_udc_ep_irq(ep, esr);
		}
	}

	udc_write(UDC_IR, saved_ir);
	spin_unlock_irqrestore(&udc->lock, flags);
}

/******************************************************************************/
/* U-Boot driver */

#if CONFIG_IS_ENABLED(DM_USB_GADGET)
static int lf1000_udc_probe(struct udevice *dev)
{
	int			rc;
	struct lf1000_udc	*udc = dev_get_priv(dev);
	struct clk __maybe_unused clk;

	udc->dev = dev;
	udc->regs = dev_remap_addr(dev);

#if 1
	/* enable clock -- TODO: remove and use ref clock */
	writel(UDC_CLKGEN_CLKDIV(0) | UDC_CLKGEN_CLKSRCSEL_EXT,
		udc->regs + UDC_CLKGEN);
	writel(UDC_CLKENB_PCLKMODE | UDC_CLKENB_CLKGENENB | UDC_CLKENB_ALWAYS,
			udc->regs + UDC_CLKENB);
#endif

#if CONFIG_IS_ENABLED(OF_CONTROL)
	rc = clk_get_by_name(dev, "ref", &clk);
	if (!rc) {
		rc = clk_enable(&clk);
		if (!rc && rc != -ENOSYS) {
			dev_err(dev, "failed to enable ref clock: %d\n", rc);
			return rc;
		}
		udc->ref_clk = &clk;
	}
#endif

	rc = lf1000_udc_init(udc);
	if (rc)
		goto err_clk;

	return 0;

err_clk:
	if (udc->ref_clk)
		clk_disable(udc->ref_clk);

	return rc;
}

static int lf1000_udc_remove(struct udevice *dev)
{
	struct lf1000_udc	*udc = dev_get_priv(dev);

	lf1000_udc_exit(udc);

	/* disable clock -- TODO: remove and use ref clock */
	writel(0, udc->regs + UDC_CLKENB);

	if (udc->ref_clk)
		clk_disable(udc->ref_clk);

	unmap_physmem(udc->regs, MAP_NOCACHE);

	return 0;
}

static int lf1000_udc_handle_interrupts(struct udevice *dev)
{
	struct lf1000_udc	*udc = dev_get_priv(dev);

	lf1000_udc_handle_interrupt(udc);

	return 0;
}

static const struct usb_gadget_generic_ops lf1000_driver_ops = {
	.handle_interrupts	= lf1000_udc_handle_interrupts,
};

static const struct udevice_id lf1000_udc_ids[] = {
	{ .compatible = "mes,lf1000-udc" },
	{ }
};

U_BOOT_DRIVER(lf1000_udc) = {
	.name		= "lf1000-udc",
	.id		= UCLASS_USB_GADGET_GENERIC,
	.of_match	= lf1000_udc_ids,
	.ops		= &lf1000_driver_ops,
	.probe		= lf1000_udc_probe,
	.remove		= lf1000_udc_remove,
	.priv_auto	= sizeof(struct lf1000_udc),
};
#endif
