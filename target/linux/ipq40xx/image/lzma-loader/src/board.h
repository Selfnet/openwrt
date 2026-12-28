/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef _BOARD_H_
#define _BOARD_H_

void board_putc(int c);
void watchdog_init(void);
void watchdog_kick(void);

#endif /* _BOARD_H_ */
