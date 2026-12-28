// SPDX-License-Identifier: GPL-2.0-only
/*
 * LZMA kernel loader for Qualcomm IPQ40xx based boards
 *
 * Copyright (C) 2026 Marco von Rosenberg <marcovr@selfnet.de>
 *
 * Based on the lzma-loader for ath79:
 *	Copyright (C) 2011 Gabor Juhos <juhosg@openwrt.org>
 *
 * Boots the default configuration of an OpenWrt FIT image which is either
 * read from SPI-NOR flash or embedded into the loader. This is meant for
 * bootloaders which cannot boot the image themselves, e.g. due to size
 * limitations or missing FIT or LZMA support.
 */

#include <stddef.h>
#include <stdint.h>

#include "board.h"
#include "cache.h"
#include "config.h"
#include "fit.h"
#include "lib.h"
#include "printf.h"
#include "spi-nor.h"
#include "LzmaDecode.h"

#define FDT_HEADER_SIZE		40
#define LZMA_HEADER_SIZE	(LZMA_PROPERTIES_SIZE + 8)
#define LZMA_IN_CHUNK		0x4000

struct lzma_in {
	ILzmaInCallback cb;	/* must be first */
	const uint8_t *pos;
	uint32_t left;
};

extern unsigned char _code_start[];
extern unsigned char _heap_start[];
#ifdef CONFIG_FIT_EMBEDDED
extern unsigned char _fit_start[];
extern unsigned char _fit_end[];
#endif

static unsigned long heap = (unsigned long)_heap_start;
static uint8_t *fit;
static uint32_t fit_avail;

static void halt(void)
{
	/* Let any watchdog reset the board */
	printf("\nSystem halted!\n");
	for (;;)
		;
}

static void *alloc(uint32_t size, uint32_t align)
{
	unsigned long p = (heap + align - 1) & ~(unsigned long)(align - 1);

	if (p + size < p || p + size > RAM_LIMIT) {
		printf("Out of memory!\n");
		halt();
	}

	heap = p + size;

	return (void *)p;
}

/* Make sure the first @len bytes of the FIT image are available */
static void fit_ensure(uint32_t len)
{
	if (len <= fit_avail)
		return;

#ifdef CONFIG_FLASH_OFFS
	/* The FIT buffer is the last allocation, so it can simply grow */
	alloc(len - fit_avail, 1);
	if (spi_nor_read(CONFIG_FLASH_OFFS + fit_avail, fit + fit_avail,
			 len - fit_avail)) {
		printf("flash read error!\n");
		halt();
	}
	fit_avail = len;
#else
	printf("FIT image truncated!\n");
	halt();
#endif
}

static void fit_load(void)
{
	uint32_t size;

#ifdef CONFIG_FLASH_OFFS
	printf("Reading FIT image from flash at 0x%08x... ", CONFIG_FLASH_OFFS);

	if (spi_nor_init()) {
		printf("SPI controller init failed!\n");
		halt();
	}

	fit = alloc(0, 64);
#else
	printf("Using embedded FIT image... ");

	fit = _fit_start;
	fit_avail = _fit_end - _fit_start;
#endif

	fit_ensure(FDT_HEADER_SIZE);
	size = fit_size(fit);
	if (!size) {
		printf("not found!\n");
		halt();
	}

	fit_ensure(size);
	if (fit_init(fit)) {
		printf("invalid!\n");
		halt();
	}

	printf("done\n");
}

static void fit_find(const char *type, struct fit_image *img)
{
	if (fit_get_image(type, img)) {
		printf("No %s image found in default configuration!\n", type);
		halt();
	}

	if (img->offset + img->size < img->offset) {
		printf("Invalid %s image!\n", type);
		halt();
	}

	fit_ensure(img->offset + img->size);
}

static int lzma_read(void *object, const unsigned char **buf, SizeT *size)
{
	struct lzma_in *in = object;
	SizeT len = in->left < LZMA_IN_CHUNK ? in->left : LZMA_IN_CHUNK;

	watchdog_kick();

	*buf = in->pos;
	*size = len;
	in->pos += len;
	in->left -= len;

	return LZMA_RESULT_OK;
}

static uint32_t kernel_size(const struct fit_image *img, int lzma)
{
	const uint8_t *hdr = fit + img->offset;
	uint32_t size = 0;
	int i;

	if (!lzma)
		return img->size;

	if (img->size < LZMA_HEADER_SIZE)
		return 0;

	/* Reject unknown or 64 bit uncompressed sizes */
	for (i = 4; i < 8; i++)
		if (hdr[LZMA_PROPERTIES_SIZE + i])
			return 0;

	for (i = 3; i >= 0; i--)
		size = (size << 8) | hdr[LZMA_PROPERTIES_SIZE + i];

	return size;
}

static void kernel_load(const struct fit_image *img)
{
	const uint8_t *data = fit + img->offset;
	CLzmaDecoderState state;
	struct lzma_in in;
	SizeT out_done;
	uint32_t size;
	int lzma, ret;

	lzma = !strcmp(img->compression, "lzma");
	if (!lzma && strcmp(img->compression, "none")) {
		printf("Unsupported kernel compression '%s'!\n",
		       img->compression);
		halt();
	}

	if (!img->has_load) {
		printf("Kernel image has no load address!\n");
		halt();
	}

	size = kernel_size(img, lzma);
	if (!size) {
		printf("Invalid kernel image!\n");
		halt();
	}

	if (img->load < RAM_BASE ||
	    img->load + size > (unsigned long)_code_start ||
	    img->load + size < img->load) {
		printf("Kernel at 0x%08x (%u bytes) overlaps the loader!\n",
		       img->load, size);
		halt();
	}

	if (!lzma) {
		printf("Copying kernel to 0x%08x... ", img->load);
		memcpy((void *)img->load, data, size);
		printf("done\n");
		return;
	}

	printf("Decompressing kernel to 0x%08x... ", img->load);

	ret = LzmaDecodeProperties(&state.Properties, data,
				   LZMA_PROPERTIES_SIZE);
	if (ret != LZMA_RESULT_OK) {
		printf("invalid LZMA properties!\n");
		halt();
	}

	state.Probs = alloc(LzmaGetNumProbs(&state.Properties) *
			    sizeof(CProb), 4);

	in.cb.Read = lzma_read;
	in.pos = data + LZMA_HEADER_SIZE;
	in.left = img->size - LZMA_HEADER_SIZE;

	ret = LzmaDecode(&state, &in.cb, (unsigned char *)img->load, size,
			 &out_done);
	if (ret != LZMA_RESULT_OK || out_done != size) {
		printf("failed (%d)!\n", ret);
		halt();
	}

	printf("done\n");
}

static unsigned long dtb_load(const struct fit_image *img)
{
	void *dtb;

	if (strcmp(img->compression, "none")) {
		printf("Compressed DTBs are not supported!\n");
		halt();
	}

	/* The ARM boot protocol requires a 64 bit aligned DTB */
	dtb = alloc(img->size, 8);
	memcpy(dtb, fit + img->offset, img->size);

	return (unsigned long)dtb;
}

void loader_main(void)
{
	struct fit_image kernel, fdt;
	unsigned long dtb;

	watchdog_init();
	cache_enable();

	printf("\n\nOpenWrt kernel loader for Qualcomm IPQ40xx\n");

	fit_load();
	fit_find("kernel", &kernel);
	fit_find("fdt", &fdt);

	kernel_load(&kernel);
	dtb = dtb_load(&fdt);

	printf("Starting kernel at 0x%08x with DTB at 0x%08lx...\n\n",
	       kernel.entry, dtb);

	watchdog_kick();
	boot_kernel(kernel.entry, dtb);
}
