# Makefile for stm32_som_v3.3 Hardware Testsuite Firmware
# Supports dual silicon targets:
#   make TARGET=f407zet6   (STM32F407ZET6, 512 KB Flash)
#   make TARGET=f429zgt6   (STM32F429ZGT6, 1024 KB Flash)
#   make all-targets       (Builds both targets)

PREFIX    := arm-none-eabi-
CC        := $(PREFIX)gcc
OBJCOPY   := $(PREFIX)objcopy
SIZE      := $(PREFIX)size

TARGET    ?= f407zet6

SRC_DIR   := src
INC_DIR   := inc
BUILD_DIR := build/$(TARGET)

ifeq ($(TARGET),f429zgt6)
  TARGET_DEFINE := -DTARGET_F429ZGT6
else ifeq ($(TARGET),f407zet6)
  TARGET_DEFINE := -DTARGET_F407ZET6
else
  $(error Unsupported TARGET '$(TARGET)'. Use TARGET=f407zet6 or TARGET=f429zgt6)
endif

CPU_FLAGS := -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
CFLAGS    := $(CPU_FLAGS) -Os -g3 -std=c11 -I$(INC_DIR) $(TARGET_DEFINE) \
             -ffunction-sections -fdata-sections -fno-builtin \
             -Wall -Wextra -Werror
LDFLAGS   := $(CPU_FLAGS) -nostartfiles -nostdlib -Wl,--gc-sections

SRCS      := startup.c clock_test.c genuine_check.c usb_cdc.c i2c_eeprom.c sdio_sd.c som_periph_test.c main.c
OBJS      := $(addprefix $(BUILD_DIR)/,$(SRCS:.c=.o))

FLASH_ELF := $(BUILD_DIR)/testsuite_flash.elf
FLASH_BIN := $(BUILD_DIR)/testsuite_flash.bin
FLASH_HEX := $(BUILD_DIR)/testsuite_flash.hex
RAM_ELF   := $(BUILD_DIR)/testsuite_ram.elf

.PHONY: all all-targets flash-img ram-img size flash clean

all: flash-img ram-img size

all-targets:
	$(MAKE) TARGET=f407zet6 all
	$(MAKE) TARGET=f429zgt6 all

flash-img: $(FLASH_BIN) $(FLASH_HEX)

ram-img: $(RAM_ELF)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c $(wildcard $(INC_DIR)/*.h) | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(FLASH_ELF): $(OBJS) linker_flash.ld
	$(CC) $(LDFLAGS) -T linker_flash.ld -Wl,-Map=$(BUILD_DIR)/flash.map $(OBJS) -lgcc -o $@

$(FLASH_BIN): $(FLASH_ELF)
	$(OBJCOPY) -O binary $< $@

$(FLASH_HEX): $(FLASH_ELF)
	$(OBJCOPY) -O ihex $< $@

$(RAM_ELF): $(OBJS) linker_ram.ld
	$(CC) $(LDFLAGS) -T linker_ram.ld -Wl,-Map=$(BUILD_DIR)/ram.map $(OBJS) -lgcc -o $@

size: $(FLASH_ELF)
	@echo "=== [$(TARGET)] Testsuite Size ==="
	$(SIZE) $(FLASH_ELF)

flash: $(FLASH_BIN)
	st-flash --reset write $(FLASH_BIN) 0x08000000

clean:
	rm -rf build
