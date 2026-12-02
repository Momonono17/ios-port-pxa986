# PXA986 platform expert
#
# Build: make CROSS=arm-none-eabi-      (or arm-linux-gnueabi-)
# Output: pe.bin, a raw image to load at 0x10008000.
#
# The image is freestanding: no libc, no libgcc, no compiler-provided startup.
# Only the compiler's own runtime helpers (which may appear for 64-bit
# division on ARMv7) are pulled in from -lgcc.

CROSS   ?= arm-none-eabi-
CC      := $(CROSS)gcc
OBJCOPY := $(CROSS)objcopy
SIZE    := $(CROSS)size

CFLAGS  := -mcpu=cortex-a9 -marm -mfloat-abi=soft -ffreestanding -nostdlib \
           -fno-builtin -fno-stack-protector -fno-pic -O2 -Wall -Wextra \
           -Wno-unused-parameter -Iinclude
LDFLAGS := -T pe.ld -nostdlib -Wl,--build-id=none

OBJS := boot/start.o \
        lib/io.o lib/console.o \
        drivers/uart.o drivers/a9mpcore.o drivers/gic.o drivers/icu.o \
        pe_main.o

all: pe.bin
	@$(SIZE) pe.elf

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.S
	$(CC) $(CFLAGS) -c $< -o $@

pe.elf: $(OBJS) pe.ld
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(OBJS) -lgcc

pe.bin: pe.elf
	$(OBJCOPY) -O binary $< $@

clean:
	rm -f $(OBJS) pe.elf pe.bin

.PHONY: all clean
