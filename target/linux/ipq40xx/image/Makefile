include $(TOPDIR)/rules.mk
include $(INCLUDE_DIR)/image.mk

DEVICE_VARS += LOADER_FLASH_OFFS LOADER_WATCHDOG_GPIO LZMA_TEXT_START

define Build/loader-common
	rm -rf $@.src
	$(MAKE) -C lzma-loader \
		PKG_BUILD_DIR="$@.src" \
		TARGET_DIR="$(dir $@)" LOADER_NAME="$(notdir $@)" \
		LZMA_TEXT_START=$(LZMA_TEXT_START) \
		WATCHDOG_GPIO=$(LOADER_WATCHDOG_GPIO) \
		$(1) compile loader.bin
	mv "$@.bin" "$@"
	rm -rf $@.src
endef

# Embed the FIT image in $@ into the loader
define Build/loader-kernel
	$(call Build/loader-common,LOADER_DATA="$@")
endef

# Loader reading the FIT image from SPI-NOR at LOADER_FLASH_OFFS
define Build/loader-flash
	$(call Build/loader-common,FLASH_OFFS=$(LOADER_FLASH_OFFS))
endef

define Device/Default
	PROFILES := Default
	LOADER_FLASH_OFFS :=
	LOADER_WATCHDOG_GPIO :=
	LZMA_TEXT_START := 0x85000000
	KERNEL_DEPENDS = $$(wildcard $(DTS_DIR)/$$(DEVICE_DTS).dts)
	KERNEL_LOADADDR := 0x80208000
	DEVICE_DTS_DIR = ../dts
	DEVICE_DTS = $$(SOC)-$(lastword $(subst _, ,$(1)))
	DEVICE_DTS_CONFIG := config@1
	IMAGES := sysupgrade.bin
	IMAGE/sysupgrade.bin = sysupgrade-tar | append-metadata
	IMAGE/sysupgrade.bin/squashfs :=
	DEVICE_COMPAT_VERSION := 1.1
	DEVICE_COMPAT_MESSAGE := Config cannot be migrated from swconfig to DSA
endef

include $(SUBTARGET).mk

ifeq ($(SUBTARGET),generic)
include generic-tp-link.mk
endif

$(eval $(call BuildImage))
