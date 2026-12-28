/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef _CACHE_H_
#define _CACHE_H_

void cache_enable(void);
void boot_kernel(unsigned long entry, unsigned long dtb) __attribute__((noreturn));

#endif /* _CACHE_H_ */
