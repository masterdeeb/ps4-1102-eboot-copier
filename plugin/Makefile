# GoldHEN 2.4b18 Plugin Makefile (OpenOrbis + GoldHEN_Plugins_SDK)
TOOLCHAIN := $(OO_PS4_TOOLCHAIN)
GH_SDK    := $(GOLDHEN_SDK)
TARGET    := build/eboot_copier.prx
ELF_OUT   := build/eboot_copier.elf
OELF_OUT  := build/eboot_copier.oelf

CC        := clang
LD        := ld.lld
LIBS      := -lSceLibcInternal -lGoldHEN_Hook -lkernel -lSceSysmodule
CFLAGS    := --target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -O2 -Wall -c -isysroot $(TOOLCHAIN) -isystem $(TOOLCHAIN)/include -I$(GH_SDK)/include
LDFLAGS   := -m elf_x86_64 -pie --script $(TOOLCHAIN)/link.x -e _init --eh-frame-hdr -L$(TOOLCHAIN)/lib -L$(GH_SDK) $(LIBS)

all: $(TARGET)

build:
	@mkdir -p build

build/main.o: main.c | build
	$(CC) $(CFLAGS) -o $@ $<

$(TARGET): build/main.o
	$(LD) $(GH_SDK)/build/crtprx.o build/main.o -o $(ELF_OUT) $(LDFLAGS)
	$(TOOLCHAIN)/bin/linux/create-fself -in=$(ELF_OUT) -out=$(OELF_OUT) --lib=$(TARGET) --paid 0x3800000000000011

clean:
	rm -rf build

.PHONY: all clean
