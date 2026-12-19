# Makefile for stm32_som_v3.3 SD-Card Auto-Updater Bootloader & Reference App
# Supports dual silicon targets:
#   make TARGET=f407zet6   (STM32F407ZET6, chip_id 0x0413, 512 KB Flash, Sectors 4..7)
#   make TARGET=f429zgt6   (STM32F427/429ZGT6, chip_id 0x0419, 1024 KB Flash, Sectors 4..11)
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

ifeq ($(TARGET),f429zgt6)
  TARGET_DEFINE := -DTARGET_F429ZGT6
  APP_LD        := STM32F429ZGTx_APP.ld
  CHIP_ID_HEX   := 0x00000419
else ifeq ($(TARGET),f407zet6)
  TARGET_DEFINE := -DTARGET_F407ZET6
  APP_LD        := STM32F407ZETx_APP.ld
  CHIP_ID_HEX   := 0x00000413
else
  $(error Unsupported TARGET '$(TARGET)'. Use TARGET=f407zet6 or TARGET=f429zgt6)
endif

CPU_FLAGS := -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
CFLAGS    := $(CPU_FLAGS) -Os -g3 -std=c11 -I$(INC_DIR) $(TARGET_DEFINE) \
             -ffunction-sections -fdata-sections -fno-builtin \
             -Wall -Wextra -Werror
LDFLAGS   := $(CPU_FLAGS) -nostartfiles -nostdlib -Wl,--gc-sections

BOOT_LD   := STM32F407ZETx_BOOT.ld

BOOT_SRCS := startup.c clock.c led_tim6.c i2c_eeprom.c sdio_sd.c fat32_ro.c flash_ops.c main.c
APP_SRCS  := startup.c clock.c i2c_eeprom.c boot_status.c version.c app_main.c

BOOT_OBJS := $(addprefix $(BUILD_DIR)/boot_,$(BOOT_SRCS:.c=.o))
APP_OBJS  := $(addprefix $(BUILD_DIR)/app_,$(APP_SRCS:.c=.o))

BOOT_ELF  := $(BUILD_DIR)/bootloader.elf
BOOT_BIN  := $(BUILD_DIR)/bootloader.bin
BOOT_HEX  := $(BUILD_DIR)/bootloader.hex

APP_ELF   := $(BUILD_DIR)/app.elf
APP_BIN   := $(BUILD_DIR)/app.bin
APP_HEX   := $(BUILD_DIR)/app.hex
APP_UPD   := $(BUILD_DIR)/firmware.upd

.PHONY: all all-targets bootloader app upd size flash flash-app flash-openocd erase clean

all: bootloader app upd size

all-targets:
	$(MAKE) TARGET=f407zet6 all
	$(MAKE) TARGET=f429zgt6 all

bootloader: $(BOOT_BIN) $(BOOT_HEX)

app: $(APP_BIN) $(APP_HEX)

upd: $(APP_UPD)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/boot_%.o: $(SRC_DIR)/%.c $(wildcard $(INC_DIR)/*.h) | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/app_%.o: $(SRC_DIR)/%.c $(wildcard $(INC_DIR)/*.h) | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BOOT_ELF): $(BOOT_OBJS) $(BOOT_LD)
	$(CC) $(LDFLAGS) -T $(BOOT_LD) -Wl,-Map=$(BUILD_DIR)/bootloader.map $(BOOT_OBJS) -lgcc -o $@

$(BOOT_BIN): $(BOOT_ELF)
	$(OBJCOPY) -O binary $< $@

$(BOOT_HEX): $(BOOT_ELF)
	$(OBJCOPY) -O ihex $< $@

$(APP_ELF): $(APP_OBJS) $(APP_LD)
	$(CC) $(LDFLAGS) -T $(APP_LD) -Wl,-Map=$(BUILD_DIR)/app.map $(APP_OBJS) -lgcc -o $@

$(APP_BIN): $(APP_ELF)
	$(OBJCOPY) -O binary $< $@

$(APP_HEX): $(APP_ELF)
	$(OBJCOPY) -O ihex $< $@

$(APP_UPD): $(APP_BIN) $(SRC_DIR)/pack_firmware.py
	python3 $(SRC_DIR)/pack_firmware.py $(APP_BIN) $(APP_UPD) $(VERSION) $(CHIP_ID_HEX)

size: $(BOOT_ELF) $(APP_ELF)
	@echo "=== [$(TARGET)] Bootloader Size (Sector 0..3, max 65536 bytes) ==="
	$(SIZE) $(BOOT_ELF)
	@echo "=== [$(TARGET)] Reference App Size (@ 0x08010000) ==="
	$(SIZE) $(APP_ELF)

flash: $(BOOT_BIN)
	st-flash --reset write $(BOOT_BIN) 0x08000000

flash-app: $(APP_BIN)
	st-flash --reset write $(APP_BIN) 0x08010000

flash-openocd: $(BOOT_ELF)
	openocd -f interface/stlink.cfg -f target/stm32f4x.cfg \
		-c "program $(BOOT_ELF) verify reset exit"

erase:
	st-flash erase

clean:
	rm -rf build
