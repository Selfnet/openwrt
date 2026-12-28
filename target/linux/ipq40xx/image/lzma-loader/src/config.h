/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef _CONFIG_H_
#define _CONFIG_H_

#if !defined(CONFIG_FIT_EMBEDDED) && !defined(CONFIG_FLASH_OFFS)
#error "Either LOADER_DATA or FLASH_OFFS must be set"
#endif

#define RAM_BASE		0x80000000
/* SMEM and TZ are reserved from here on, see qcom-ipq4019.dtsi */
#define RAM_LIMIT		0x87e00000

#define TLMM_BASE		0x01000000
#define KPSS_WDT_BASE		0x0b017000
#define BLSP1_UART1_BASE	0x078af000
#define BLSP1_QUP1_BASE		0x078b5000

#ifndef CONFIG_UART_BASE
#define CONFIG_UART_BASE	BLSP1_UART1_BASE
#endif

#ifndef CONFIG_SPI_BASE
#define CONFIG_SPI_BASE		BLSP1_QUP1_BASE
#endif

#endif /* _CONFIG_H_ */
