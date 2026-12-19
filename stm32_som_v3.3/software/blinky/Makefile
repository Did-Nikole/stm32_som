# Makefile for stm32_som_v3.3 Blinky Placeholder Application (@ 0x08010000)
# Supports dual silicon targets:
#   make TARGET=f407zet6   (STM32F407ZET6, chip_id 0x0413, 512 KB Flash)
#   make TARGET=f429zgt6   (STM32F429ZGT6, chip_id 0x0419, 1024 KB Flash)
#   make all-targets       (Builds both targets into build/f407zet6 and build/f429zgt6)

PREFIX    := arm-none-eabi-
CC        := $(PREFIX)gcc
OBJCOPY   := $(PREFIX)objcopy
SIZE      := $(PREFIX)size

TARGET    ?= f407zet6
VERSION   ?= 3.3.0

SRC_DIR   := src
INC_DIR   := inc
BUILD_DIR := build/$(TARGET)
PACK_TOOL := ../bootloader/tools/pack_firmware.py

ifeq ($(TARGET),f429zgt6)
  TARGET_DEFINE := -DTARGET_F429ZGT6
  APP_LD        := STM32F429ZGTx_APP.ld
  MCU_NAME      := stm32f429zgt6
else ifeq ($(TARGET),f407zet6)
  TARGET_DEFINE := -DTARGET_F407ZET6
  APP_LD        := STM32F407ZETx_APP.ld
  MCU_NAME      := stm32f407zet6
else
  $(error Unsupported TARGET '$(TARGET)'. Use TARGET=f407zet6 or TARGET=f429zgt6)
endif

CPU_FLAGS := -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
CFLAGS    := $(CPU_FLAGS) -Os -g3 -std=c11 -I$(INC_DIR) $(TARGET_DEFINE) \
             -ffunction-sections -fdata-sections -fno-builtin \
             -Wall -Wextra -Werror
LDFLAGS   := $(CPU_FLAGS) -nostartfiles -nostdlib -Wl,--gc-sections

APP_SRCS  := startup.c clock.c i2c_eeprom.c boot_status.c version.c app_main.c
APP_OBJS  := $(addprefix $(BUILD_DIR)/,$(APP_SRCS:.c=.o))

APP_ELF   := $(BUILD_DIR)/blinky.elf
APP_BIN   := $(BUILD_DIR)/blinky.bin
APP_HEX   := $(BUILD_DIR)/blinky.hex
APP_UPD   := $(BUILD_DIR)/firmware.upd

.PHONY: all all-targets app upd size flash clean

all: app upd size

all-targets:
	$(MAKE) TARGET=f407zet6 all
	$(MAKE) TARGET=f429zgt6 all

app: $(APP_BIN) $(APP_HEX)

upd: $(APP_UPD)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c $(wildcard $(INC_DIR)/*.h) | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(APP_ELF): $(APP_OBJS) $(APP_LD)
	$(CC) $(LDFLAGS) -T $(APP_LD) -Wl,-Map=$(BUILD_DIR)/blinky.map $(APP_OBJS) -lgcc -o $@

$(APP_BIN): $(APP_ELF)
	$(OBJCOPY) -O binary $< $@

$(APP_HEX): $(APP_ELF)
	$(OBJCOPY) -O ihex $< $@

$(APP_UPD): $(APP_BIN) $(PACK_TOOL)
	python3 $(PACK_TOOL) $(APP_BIN) $(APP_UPD) $(VERSION) --mcu $(MCU_NAME)

size: $(APP_ELF)
	@echo "=== [$(TARGET)] Blinky Main App Size (@ 0x08010000) ==="
	$(SIZE) $(APP_ELF)

flash: $(APP_BIN)
	st-flash --reset write $(APP_BIN) 0x08010000

clean:
	rm -rf build
