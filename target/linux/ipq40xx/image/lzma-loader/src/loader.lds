/* SPDX-License-Identifier: GPL-2.0-only */

OUTPUT_ARCH(arm)
SECTIONS {
	.text : {
		_code_start = .;
		*(.text.head)
		*(.text)
		*(.text.*)
		*(.rodata)
		*(.rodata.*)
	}

	. = ALIGN(4);
	.data : {
		*(.data)
		*(.data.*)
	}

	. = ALIGN(4);
	_code_end = .;

	.bss (NOLOAD) : {
		_bss_start = .;
		*(.bss)
		*(.bss.*)
		*(COMMON)
		. = ALIGN(4);
		_bss_end = .;
	}

	. = ALIGN(16);
	. = . + 0x4000;
	_stack = .;

	. = ALIGN(4096);
	_heap_start = .;

	/DISCARD/ : {
		*(.ARM.exidx*)
		*(.ARM.extab*)
		*(.ARM.attributes)
		*(.comment)
		*(.note*)
	}
}
