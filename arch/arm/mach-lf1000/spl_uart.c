// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#include <image.h>
#include <serial.h>
#include <spl.h>

DECLARE_GLOBAL_DATA_PTR;


static u32 crc32(u32 crc, void *buf, size_t len)
{
	crc ^= 0xFFFFFFFF;
	while (len--) {
		crc ^= *(u8 *) buf++;

		for (int bit = 0; bit < 8; bit++) {
			if (crc & 1) {
				crc = (crc >> 1) ^ 0xEDB88320;
			} else {
				crc >>= 1;
			}
		}
	}

	crc ^= 0xFFFFFFFF;
	return crc;
}

static void spl_write(const void *buf, size_t len)
{
	u8 sum = 0x55;

	serial_putc(len);
	sum += len;
	for (int i = 0; i < len; i++) {
		u8 byte = *(u8 *) (buf + i);
		serial_putc(byte);
		sum += byte;
	}
	serial_putc(sum);
}

static int spl_read(void *buf, size_t maxlen)
{
	u8 sum = 0x55;
	size_t len = serial_getc();

	if (len == 0) {
		serial_putc(0xAA);
		return 0;
	}

	if (len > maxlen) {
		return -1;
	}
	sum += len;
	for (int i = 0; i < len; i++) {
		u8 byte = serial_getc();
		*(u8 *) (buf + i) = byte;
		sum += byte;
	}
	if (serial_getc() != sum) {
		return -1;
	}
	return len;
}

static int spl_read_u32(u32 *value)
{
	if (spl_read(value, sizeof(*value)) != 4) {
		return -1;
	}
	return 0;
}

static void spl_write_u32(u32 value)
{
	spl_write(&value, sizeof(value));
}

static int spl_exec(u32 address, struct spl_image_info *spl_image)
{
	const struct legacy_img_hdr *hdr = (void *) address;

	spl_image->os = IH_OS_U_BOOT;

	if (image_check_magic(hdr)) {
		void *src = (void *) address;
		void *dst = (void *) be32_to_cpu(hdr->ih_load) -
				 sizeof(struct legacy_img_hdr);

		if (src != dst) {
			memmove(dst, src, be32_to_cpu(hdr->ih_size) +
					sizeof(struct legacy_img_hdr));
			hdr = dst;
		}

		spl_image->load_addr = be32_to_cpu(hdr->ih_load);
		spl_image->entry_point = be32_to_cpu(hdr->ih_ep);
		return 0;
	}

	spl_image->load_addr = address;
	spl_image->entry_point = address;
	return 0;
}

static int spl_uart_load_image(struct spl_image_info *spl_image,
			       struct spl_boot_device *bootdev)
{
	char buf[8];
	size_t len;

	gd->baudrate = 115200;
	serial_init();

	while (true) {
		len = spl_read(buf, sizeof(buf));

		if (len == 4 && !memcmp(buf, "baud", 4)) {
			if (spl_read_u32(&gd->baudrate) < 0) {
				continue;
			}

			serial_setbrg();
			continue;
		}

		if (len == 4 && !memcmp(buf, "exec", 4)) {
			u32 address;

			if (spl_read_u32(&address) < 0) {
				continue;
			}

			return spl_exec(address, spl_image);
		}

		if (len == 5 && !memcmp(buf, "query", 5)) {
			spl_write("spl", 3);
			continue;
		}

		if (len == 4 && !memcmp(buf, "read", 4)) {
			u32 address, length;

			if (spl_read_u32(&address) < 0) {
				continue;
			}
			if (spl_read_u32(&length) < 0) {
				continue;
			}

			for (size_t offset = 0; offset < length; offset++) {
				serial_putc(*(u8 *) (address + offset));
			}
			spl_write_u32(crc32(0, (void *) address, length));
			continue;
		}

		if (len == 5 && !memcmp(buf, "write", 5)) {
			u32 address, length;

			if (spl_read_u32(&address) < 0) {
				continue;
			}
			if (spl_read_u32(&length) < 0) {
				continue;
			}

			for (size_t offset = 0; offset < length; offset++) {
				*(u8 *) (address + offset) = serial_getc();
			}
			spl_write_u32(crc32(0, (void *) address, length));
			continue;
		}
	}
}

SPL_LOAD_IMAGE_METHOD("UART", 0, BOOT_DEVICE_UART, spl_uart_load_image);
