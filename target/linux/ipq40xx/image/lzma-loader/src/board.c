// SPDX-License-Identifier: GPL-2.0-only

#include <stdint.h>

#include "board.h"
#include "config.h"
#include "io.h"

/* UARTDM, see drivers/tty/serial/msm_serial.c */
#define UART_SR			(CONFIG_UART_BASE + 0x08)
#define UART_SR_TX_READY	(1 << 2)
#define UART_SR_TX_EMPTY	(1 << 3)
#define UART_CR			(CONFIG_UART_BASE + 0x10)
#define UART_CR_RESET_TX_READY	(3 << 8)
#define UART_ISR		(CONFIG_UART_BASE + 0x14)
#define UART_ISR_TX_READY	(1 << 7)
#define UART_NCF_TX		(CONFIG_UART_BASE + 0x40)
#define UART_TF			(CONFIG_UART_BASE + 0x70)
#define UART_TIMEOUT		100000

/* KPSS watchdog, see drivers/watchdog/qcom-wdt.c */
#define WDT_RST			(KPSS_WDT_BASE + 0x04)
#define WDT_EN			(KPSS_WDT_BASE + 0x08)

#define TLMM_GPIO_CFG(n)	(TLMM_BASE + 0x1000 * (n))
#define TLMM_GPIO_CFG_FUNC	(0xf << 2)
#define TLMM_GPIO_CFG_OE	(1 << 9)
#define TLMM_GPIO_IO(n)		(TLMM_BASE + 0x1000 * (n) + 0x4)
#define TLMM_GPIO_IO_OUT	(1 << 1)

static int uart_wait(uint32_t reg, uint32_t mask)
{
	int timeout = UART_TIMEOUT;

	while (!(readl(reg) & mask))
		if (!--timeout)
			return -1;

	return 0;
}

/*
 * The UART has been set up by the previous bootloader. Characters are sent
 * one at a time to keep this simple, see __msm_console_write().
 */
void board_putc(int c)
{
	int timeout = UART_TIMEOUT;

	while (!(readl(UART_SR) & UART_SR_TX_EMPTY)) {
		if (readl(UART_ISR) & UART_ISR_TX_READY)
			break;
		if (!--timeout)
			return;
	}
	writel(UART_CR_RESET_TX_READY, UART_CR);

	writel(1, UART_NCF_TX);
	readl(UART_NCF_TX);

	if (uart_wait(UART_SR, UART_SR_TX_READY))
		return;

	writel(c, UART_TF);
}

void watchdog_init(void)
{
#ifdef CONFIG_WATCHDOG_GPIO
	uint32_t cfg = readl(TLMM_GPIO_CFG(CONFIG_WATCHDOG_GPIO));

	cfg &= ~TLMM_GPIO_CFG_FUNC;
	cfg |= TLMM_GPIO_CFG_OE;
	writel(cfg, TLMM_GPIO_CFG(CONFIG_WATCHDOG_GPIO));
#endif

	watchdog_kick();
}

/*
 * Keep the SoC watchdog from biting if the previous bootloader left it
 * enabled and toggle the input of an external GPIO watchdog, if any.
 */
void watchdog_kick(void)
{
	if (readl(WDT_EN) & 1)
		writel(1, WDT_RST);

#ifdef CONFIG_WATCHDOG_GPIO
	writel(readl(TLMM_GPIO_IO(CONFIG_WATCHDOG_GPIO)) ^ TLMM_GPIO_IO_OUT,
	       TLMM_GPIO_IO(CONFIG_WATCHDOG_GPIO));
#endif
}
