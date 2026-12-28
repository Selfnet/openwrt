// SPDX-License-Identifier: GPL-2.0-only
/*
 * Read-only SPI-NOR access through a BLSP QUP in polled FIFO mode, see
 * drivers/spi/spi-qup.c. Clocks and pin muxing are expected to have been set
 * up by the previous bootloader which was loaded from the same flash.
 */

#include <stddef.h>
#include <stdint.h>

#include "board.h"
#include "config.h"
#include "io.h"
#include "spi-nor.h"

#define QUP_CONFIG			(CONFIG_SPI_BASE + 0x0000)
#define QUP_CONFIG_NO_OUTPUT		(1 << 6)
#define QUP_CONFIG_NO_INPUT		(1 << 7)
#define QUP_CONFIG_SPI_MODE		(1 << 8)
#define QUP_CONFIG_N			0x1f
#define QUP_STATE			(CONFIG_SPI_BASE + 0x0004)
#define QUP_STATE_RESET			0
#define QUP_STATE_RUN			1
#define QUP_STATE_CLEAR			2
#define QUP_STATE_PAUSE			3
#define QUP_STATE_MASK			3
#define QUP_STATE_VALID			(1 << 2)
#define QUP_IO_M_MODES			(CONFIG_SPI_BASE + 0x0008)
#define QUP_IO_M_IN_BLOCK_SIZE(x)	(((x) >> 5) & 3)
#define QUP_IO_M_IN_FIFO_SIZE(x)	(((x) >> 7) & 7)
#define QUP_SW_RESET			(CONFIG_SPI_BASE + 0x000c)
#define QUP_OPERATIONAL			(CONFIG_SPI_BASE + 0x0018)
#define QUP_OP_IN_FIFO_NOT_EMPTY	(1 << 5)
#define QUP_OP_OUT_FIFO_FULL		(1 << 6)
#define QUP_ERROR_FLAGS_EN		(CONFIG_SPI_BASE + 0x0020)
#define QUP_OPERATIONAL_MASK		(CONFIG_SPI_BASE + 0x0028)
#define QUP_MX_OUTPUT_CNT		(CONFIG_SPI_BASE + 0x0100)
#define QUP_OUTPUT_FIFO			(CONFIG_SPI_BASE + 0x0110)
#define QUP_MX_WRITE_CNT		(CONFIG_SPI_BASE + 0x0150)
#define QUP_MX_INPUT_CNT		(CONFIG_SPI_BASE + 0x0200)
#define QUP_MX_READ_CNT			(CONFIG_SPI_BASE + 0x0208)
#define QUP_INPUT_FIFO			(CONFIG_SPI_BASE + 0x0218)
#define SPI_CONFIG			(CONFIG_SPI_BASE + 0x0300)
#define SPI_CONFIG_INPUT_FIRST		(1 << 9)
#define SPI_IO_CONTROL			(CONFIG_SPI_BASE + 0x0304)
#define SPI_IO_C_NO_TRI_STATE		(1 << 0)
#define SPI_IO_C_FORCE_CS		(1 << 11)
#define SPI_ERROR_FLAGS_EN		(CONFIG_SPI_BASE + 0x030c)

#define QUP_TIMEOUT			1000000

#define SPINOR_OP_READ			0x03
#define SPINOR_OP_READ_4B		0x13

/* Must not exceed the QUP transfer limit of 65472 words */
#define READ_CHUNK_SIZE			0x10000

static uint32_t fifo_words;

static int qup_wait_valid(void)
{
	int timeout = QUP_TIMEOUT;

	while (!(readl(QUP_STATE) & QUP_STATE_VALID))
		if (!--timeout)
			return -1;

	return 0;
}

static int qup_set_state(uint32_t state)
{
	uint32_t cur;

	if (qup_wait_valid())
		return -1;

	cur = readl(QUP_STATE);
	if ((cur & QUP_STATE_MASK) == QUP_STATE_PAUSE &&
	    state == QUP_STATE_RESET) {
		writel(QUP_STATE_CLEAR, QUP_STATE);
		writel(QUP_STATE_CLEAR, QUP_STATE);
	} else {
		writel((cur & ~QUP_STATE_MASK) | state, QUP_STATE);
	}

	return qup_wait_valid();
}

/* Full duplex transfer of @len bytes in SPI words of @wsize bytes */
static int qup_xfer(const uint8_t *tx, uint8_t *rx, uint32_t len, int wsize)
{
	uint32_t words = len / wsize;
	uint32_t tx_words = 0, rx_words = 0;
	uint32_t cfg, op, word;
	int timeout = QUP_TIMEOUT;
	int i;

	if (!words)
		return 0;

	if (qup_set_state(QUP_STATE_RESET))
		return -1;

	writel(words, QUP_MX_READ_CNT);
	writel(words, QUP_MX_WRITE_CNT);
	writel(0, QUP_MX_INPUT_CNT);
	writel(0, QUP_MX_OUTPUT_CNT);

	cfg = readl(QUP_CONFIG);
	cfg &= ~(QUP_CONFIG_NO_INPUT | QUP_CONFIG_NO_OUTPUT | QUP_CONFIG_N);
	cfg |= QUP_CONFIG_SPI_MODE | (wsize * 8 - 1);
	writel(cfg, QUP_CONFIG);

	if (qup_set_state(QUP_STATE_RUN))
		return -1;

	while (rx_words < words) {
		op = readl(QUP_OPERATIONAL);

		if (op & QUP_OP_IN_FIFO_NOT_EMPTY) {
			/* Input words are right aligned */
			word = readl(QUP_INPUT_FIFO);
			if (rx)
				for (i = wsize - 1; i >= 0; i--)
					*rx++ = word >> (8 * i);
			rx_words++;
			timeout = QUP_TIMEOUT;
		} else if (tx_words < words && tx_words - rx_words < fifo_words &&
			   !(op & QUP_OP_OUT_FIFO_FULL)) {
			/* Output words are left aligned */
			word = 0;
			if (tx)
				for (i = 0; i < wsize; i++)
					word |= (uint32_t)*tx++ << (24 - 8 * i);
			writel(word, QUP_OUTPUT_FIFO);
			tx_words++;
		} else if (!--timeout) {
			qup_set_state(QUP_STATE_RESET);
			return -1;
		}
	}

	return qup_set_state(QUP_STATE_RESET);
}

static void qup_set_cs(int assert)
{
	uint32_t ctrl = readl(SPI_IO_CONTROL);

	if (assert)
		ctrl |= SPI_IO_C_FORCE_CS;
	else
		ctrl &= ~SPI_IO_C_FORCE_CS;

	writel(ctrl, SPI_IO_CONTROL);
}

int spi_nor_init(void)
{
	uint32_t iomode, blk_size;

	writel(1, QUP_SW_RESET);
	if (qup_set_state(QUP_STATE_RESET))
		return -1;

	/* FIFO mode, SPI mode 0, chip select 0 */
	writel(0, QUP_OPERATIONAL);
	writel(0, QUP_IO_M_MODES);
	writel(0, QUP_OPERATIONAL_MASK);
	writel(0, QUP_ERROR_FLAGS_EN);
	writel(0, SPI_ERROR_FLAGS_EN);
	writel(SPI_CONFIG_INPUT_FIRST, SPI_CONFIG);
	writel(SPI_IO_C_NO_TRI_STATE, SPI_IO_CONTROL);

	iomode = readl(QUP_IO_M_MODES);
	blk_size = QUP_IO_M_IN_BLOCK_SIZE(iomode);
	blk_size = blk_size ? blk_size * 16 : 4;
	fifo_words = blk_size * (2 << QUP_IO_M_IN_FIFO_SIZE(iomode)) / 4;

	return 0;
}

/*
 * Plain single I/O reads, using 4-byte addressing only beyond 16 MiB. The
 * flash is expected to be in its 3-byte address mode default.
 */
int spi_nor_read(uint32_t offs, void *buf, uint32_t len)
{
	uint8_t *dst = buf;
	uint8_t cmd[5];
	uint32_t chunk, aligned;
	int cmd_len, ret;

	while (len) {
		chunk = len < READ_CHUNK_SIZE ? len : READ_CHUNK_SIZE;
		aligned = chunk & ~3;

		if (offs + chunk > 0x1000000) {
			cmd[0] = SPINOR_OP_READ_4B;
			cmd[1] = offs >> 24;
			cmd_len = 5;
		} else {
			cmd[0] = SPINOR_OP_READ;
			cmd_len = 4;
		}
		cmd[cmd_len - 3] = offs >> 16;
		cmd[cmd_len - 2] = offs >> 8;
		cmd[cmd_len - 1] = offs;

		qup_set_cs(1);
		ret = qup_xfer(cmd, NULL, cmd_len, 1);
		if (!ret)
			ret = qup_xfer(NULL, dst, aligned, 4);
		if (!ret)
			ret = qup_xfer(NULL, dst + aligned, chunk - aligned, 1);
		qup_set_cs(0);

		if (ret)
			return ret;

		watchdog_kick();

		offs += chunk;
		dst += chunk;
		len -= chunk;
	}

	return 0;
}
