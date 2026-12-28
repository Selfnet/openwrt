# SPDX-License-Identifier: GPL-2.0-only
#
# LZMA kernel loader for Qualcomm IPQ40xx based boards
#
# The loader boots an OpenWrt FIT image (lzma or uncompressed kernel and DTB)
# which is either read from SPI-NOR flash at FLASH_OFFS or embedded into the
# loader itself (LOADER_DATA).
#

LZMA_TEXT_START	:= 0x85000000
LOADER_DATA	:=
FLASH_OFFS	:=
WATCHDOG_GPIO	:=

CC		:= $(CROSS_COMPILE)gcc
OBJCOPY		:= $(CROSS_COMPILE)objcopy

CFLAGS		= -Wall -Wstrict-prototypes -O2 -pipe -ffreestanding \
		  -fno-common -fno-pic -fno-stack-protector -fhonour-copts \
		  -fno-asynchronous-unwind-tables -fno-unwind-tables \
		  -fno-tree-loop-distribute-patterns \
		  -ffunction-sections -fdata-sections \
		  -mcpu=cortex-a7 -marm -mgeneral-regs-only -mno-unaligned-access
CFLAGS		+= -D_LZMA_IN_CB -D_LZMA_PROB32

ASFLAGS		= $(CFLAGS) -D__ASSEMBLY__

LDFLAGS		= -nostdlib -static -Wl,--gc-sections -Wl,--build-id=none
LDFLAGS		+= -Wl,-z,noexecstack -Wl,--no-warn-rwx-segments
LDFLAGS		+= -Wl,-e,startup -T loader.lds -Wl,-Ttext,$(LZMA_TEXT_START)

OBJECTS		:= head.o loader.o board.o cache.o fit.o lib.o printf.o \
		   LzmaDecode.o

ifneq ($(strip $(LOADER_DATA)),)
OBJECTS		+= data.o
ASFLAGS		+= -DLOADER_DATA='"$(LOADER_DATA)"'
CFLAGS		+= -DCONFIG_FIT_EMBEDDED
else ifneq ($(strip $(FLASH_OFFS)),)
OBJECTS		+= spi-nor.o
CFLAGS		+= -DCONFIG_FLASH_OFFS=$(FLASH_OFFS)
endif

ifneq ($(strip $(WATCHDOG_GPIO)),)
CFLAGS		+= -DCONFIG_WATCHDOG_GPIO=$(WATCHDOG_GPIO)
endif

all: loader.bin

# Don't build dependencies, this may die if $(CC) isn't gcc
dep:

install:

%.o : %.c
	$(CC) $(CFLAGS) -c -o $@ $<

%.o : %.S
	$(CC) $(ASFLAGS) -c -o $@ $<

data.o: $(LOADER_DATA)

loader.elf: $(OBJECTS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(OBJECTS)

loader.bin: loader.elf
	$(OBJCOPY) -O binary $< $@

mrproper: clean

clean:
	rm -f *.elf *.bin *.o
