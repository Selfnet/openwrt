// SPDX-License-Identifier: GPL-2.0-only

#include <stdint.h>

#include "cache.h"
#include "config.h"

#define SECTION_SHIFT		20
#define SECTION_COUNT		4096

#define SECT_TYPE		(2 << 0)
#define SECT_B			(1 << 2)
#define SECT_C			(1 << 3)
#define SECT_XN			(1 << 4)
#define SECT_AP_RW		(3 << 10)

void cache_on(uint32_t *ttb);

static uint32_t ttb[SECTION_COUNT] __attribute__((aligned(16384)));

/*
 * Map everything 1:1, RAM below RAM_LIMIT as normal write-back memory and
 * everything else as strongly-ordered, non-executable memory.
 */
void cache_enable(void)
{
	uint32_t addr;
	int i;

	for (i = 0; i < SECTION_COUNT; i++) {
		addr = (uint32_t)i << SECTION_SHIFT;

		if (addr >= RAM_BASE && addr < RAM_LIMIT)
			ttb[i] = addr | SECT_TYPE | SECT_AP_RW | SECT_C | SECT_B;
		else
			ttb[i] = addr | SECT_TYPE | SECT_AP_RW | SECT_XN;
	}

	cache_on(ttb);
}
