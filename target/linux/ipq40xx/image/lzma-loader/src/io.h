/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef _IO_H_
#define _IO_H_

#include <stdint.h>

static inline uint32_t readl(uint32_t addr)
{
	return *(volatile uint32_t *)addr;
}

static inline void writel(uint32_t val, uint32_t addr)
{
	*(volatile uint32_t *)addr = val;
}

#endif /* _IO_H_ */
