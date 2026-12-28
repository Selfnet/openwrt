/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef _LIB_H_
#define _LIB_H_

#include <stddef.h>

void *memcpy(void *dest, const void *src, size_t n);
void *memset(void *s, int c, size_t n);
int strcmp(const char *s1, const char *s2);
size_t strnlen(const char *s, size_t maxlen);

#endif /* _LIB_H_ */
