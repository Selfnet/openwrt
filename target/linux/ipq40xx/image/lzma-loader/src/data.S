/* SPDX-License-Identifier: GPL-2.0-only */

	.section .rodata.fit, "a"
	.balign	64
	.global	_fit_start
_fit_start:
	.incbin	LOADER_DATA
	.global	_fit_end
_fit_end:
