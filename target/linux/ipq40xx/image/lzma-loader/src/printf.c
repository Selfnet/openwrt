// SPDX-License-Identifier: GPL-2.0-only

#include <stdarg.h>

#include "board.h"
#include "printf.h"

static void putc_crlf(int c)
{
	if (c == '\n')
		board_putc('\r');
	board_putc(c);
}

static void print_num(unsigned long val, unsigned int base, int width,
		      char pad)
{
	static const char digits[] = "0123456789abcdef";
	char buf[12];
	int i = 0;

	do {
		buf[i++] = digits[val % base];
		val /= base;
	} while (val);

	while (width-- > i)
		putc_crlf(pad);

	while (i--)
		putc_crlf(buf[i]);
}

/* Supports %c, %s, %d, %u, %x and %p with an optional zero padded width */
void printf(const char *fmt, ...)
{
	va_list ap;
	const char *s;
	int width;
	char pad;
	long val;

	va_start(ap, fmt);

	for (; *fmt; fmt++) {
		if (*fmt != '%') {
			putc_crlf(*fmt);
			continue;
		}

		fmt++;
		pad = ' ';
		width = 0;

		if (*fmt == '0') {
			pad = '0';
			fmt++;
		}

		while (*fmt >= '0' && *fmt <= '9')
			width = width * 10 + *fmt++ - '0';

		if (*fmt == 'l')
			fmt++;

		switch (*fmt) {
		case 'c':
			putc_crlf(va_arg(ap, int));
			break;
		case 's':
			for (s = va_arg(ap, const char *); *s; s++)
				putc_crlf(*s);
			break;
		case 'd':
			val = va_arg(ap, long);
			if (val < 0) {
				putc_crlf('-');
				val = -val;
			}
			print_num(val, 10, width, pad);
			break;
		case 'u':
			print_num(va_arg(ap, unsigned long), 10, width, pad);
			break;
		case 'p':
			width = 8;
			pad = '0';
			/* fall through */
		case 'x':
			print_num(va_arg(ap, unsigned long), 16, width, pad);
			break;
		case '\0':
			fmt--;
			break;
		default:
			putc_crlf(*fmt);
			break;
		}
	}

	va_end(ap);
}
