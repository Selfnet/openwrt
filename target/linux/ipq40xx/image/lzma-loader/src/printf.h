/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef _PRINTF_H_
#define _PRINTF_H_

void printf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

#endif /* _PRINTF_H_ */
