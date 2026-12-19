# Top-level Makefile for stm32_som_v3.3 Software Suite
#
# Subprojects:
#   bootloader/  - Git submodule (stm32_sdcard_bootloader, BOARD=stm32_som_v33)
#   blinky/      - Placeholder main application (@ 0x08010000) + firmware.upd
#   testsuite/   - Standalone hardware self-test firmware (@ 0x08000000)
#
# Usage:
#   make                     # Build bootloader + blinky + firmware.upd + testsuite (f407zet6)
#   make TARGET=f429zgt6     # Build everything for STM32F429ZGT6
#   make all-targets         # Build everything for both f407zet6 and f429zgt6
#   make flash-all           # Flash bootloader (0x08000000) + blinky (0x08010000)
#   make flash-testsuite     # Flash hardware testsuite (0x08000000)
#   make test                # Run automated testsuite.py (build, flash, reboot, verify)

TARGET  ?= f407zet6
VERSION ?= 3.3.0
PYTHON  ?= python3

ifeq ($(TARGET),f429zgt6)
  BOOT_MCU := stm32f429zgt6
else ifeq ($(TARGET),f407zet6)
  BOOT_MCU := stm32f407zet6
else
  $(error Unsupported TARGET '$(TARGET)'. Use TARGET=f407zet6 or TARGET=f429zgt6)
endif

BOOT_BUILD_NAME := stm32_som_v33_$(TARGET)
BOOT_BIN        := bootloader/build/$(BOOT_BUILD_NAME)/bootloader.bin
BLINKY_BIN      := blinky/build/$(TARGET)/blinky.bin
TESTSUITE_BIN   := testsuite/build/$(TARGET)/testsuite_flash.bin

.PHONY: all all-targets bootloader blinky upd testsuite \
        flash-bootloader flash-blinky flash-all flash-testsuite test clean

all: bootloader blinky testsuite

all-targets:
	$(MAKE) TARGET=f407zet6 all
	$(MAKE) TARGET=f429zgt6 all

bootloader:
	$(MAKE) -C bootloader BOARD=stm32_som_v33 MCU=$(BOOT_MCU) BUILD_NAME=$(BOOT_BUILD_NAME) bootloader

blinky:
	$(MAKE) -C blinky TARGET=$(TARGET) VERSION=$(VERSION) all

upd:
	$(MAKE) -C blinky TARGET=$(TARGET) VERSION=$(VERSION) upd

testsuite:
	$(MAKE) -C testsuite TARGET=$(TARGET) all

flash-bootloader: bootloader
	st-flash --reset write $(BOOT_BIN) 0x08000000

flash-blinky: blinky
	st-flash --reset write $(BLINKY_BIN) 0x08010000

flash-all: bootloader blinky
	st-flash write $(BOOT_BIN) 0x08000000
	st-flash --reset write $(BLINKY_BIN) 0x08010000

flash-testsuite: testsuite
	st-flash --reset write $(TESTSUITE_BIN) 0x08000000

test:
	$(PYTHON) testsuite.py --target $(TARGET)

clean:
	$(MAKE) -C bootloader clean
	$(MAKE) -C blinky clean
	$(MAKE) -C testsuite clean
