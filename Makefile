# PS4 Payload SDK Makefile (produces .elf and raw .bin for GoldHEN 2.4b18 BinLoader)
PS4_PAYLOAD_SDK ?= /opt/ps4-payload-sdk

CC      := $(PS4_PAYLOAD_SDK)/bin/orbis-clang
OBJCOPY := llvm-objcopy

CFLAGS  := -Wall -Wextra -O2 -ffunction-sections -fdata-sections
LDFLAGS := -Wl,--gc-sections -lkernel -lSceSysUtil

TARGET_ELF := build/eboot_copier_1102.elf
TARGET_BIN := build/eboot_copier_1102.bin

all: $(TARGET_BIN)

$(TARGET_ELF): src/main.c
	@mkdir -p build
	$(CC) $(CFLAGS) $< -o $@ $(LDFLAGS)

$(TARGET_BIN): $(TARGET_ELF)
	$(OBJCOPY) -O binary $< $@
	@ls -lh $(TARGET_ELF) $(TARGET_BIN)

clean:
	rm -rf build

.PHONY: all clean
