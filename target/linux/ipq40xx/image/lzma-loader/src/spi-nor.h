/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef _SPI_NOR_H_
#define _SPI_NOR_H_

#include <stdint.h>

int spi_nor_init(void);
int spi_nor_read(uint32_t offs, void *buf, uint32_t len);

#endif /* _SPI_NOR_H_ */
