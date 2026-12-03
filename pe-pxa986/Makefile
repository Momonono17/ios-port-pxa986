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
NM      := $(CROSS)nm
GREP    := grep

CFLAGS  := -mcpu=cortex-a9 -marm -mfloat-abi=soft -ffreestanding -nostdlib \
           -fno-builtin -fno-stack-protector -fno-pic -O2 -Wall -Wextra \
           -Wno-unused-parameter -Iinclude/shim -Iinclude -I../drivers/xnu/timer
# PE_LOAD_ADDR: where the image will actually run. U-Boot loads a boot.img
# kernel at 0x30000800; the Samsung bootloader uses 0x10008000. An image linked
# for one address and loaded at the other has every absolute address wrong.
PE_LOAD_ADDR ?= 0x10008000
LDFLAGS := -T pe.ld -nostdlib -Wl,--build-id=none \
           -Wl,--defsym,PE_LOAD_ADDR=$(PE_LOAD_ADDR)

OBJS := boot/start.o boot/stacks.o \
        lib/io.o lib/console.o \
        drivers/uart.o drivers/a9mpcore.o drivers/gic.o drivers/icu.o \
        drivers/lcd.o drivers/samsung.o drivers/timer.o drivers/apbtimer.o \
        pe_main.o

# objects keep the path of their source: boot/, lib/ and drivers/

all: pe.bin
	@$(SIZE) pe.elf
	@$(NM) pe.elf | $(GREP) -w _start || \
	  { echo "ERROR: _start is not in pe.elf"; exit 1; }
	@for s in pe_svc_stack_top pe_irq_stack_top pe_fiq_stack_top \
	          pe_abt_stack_top pe_und_stack_top; do \
	  $(NM) pe.elf | $(GREP) -qw $$s || \
	    { echo "ERROR: stack symbol $$s missing"; exit 1; }; \
	done

# Explicit rules: this make refuses two pattern rules whose stem is the same
# file name (start.o from start.c and from start.S), so each source is named.
boot/start.o: boot/start.S
	$(CC) $(CFLAGS) -c $< -o $@

boot/smoke.o: boot/smoke.S
	$(CC) $(CFLAGS) -c $< -o $@

boot/stacks.o: boot/stacks.c
	$(CC) $(CFLAGS) -c $< -o $@

lib/io.o: lib/io.c
	$(CC) $(CFLAGS) -c $< -o $@

lib/console.o: lib/console.c
	$(CC) $(CFLAGS) -c $< -o $@

drivers/uart.o: drivers/uart.c
	$(CC) $(CFLAGS) -c $< -o $@

drivers/a9mpcore.o: drivers/a9mpcore.c
	$(CC) $(CFLAGS) -c $< -o $@

drivers/gic.o: drivers/gic.c
	$(CC) $(CFLAGS) -c $< -o $@

drivers/icu.o: drivers/icu.c
	$(CC) $(CFLAGS) -c $< -o $@

drivers/timer.o: drivers/timer.c include/timer.h include/a9mpcore.h
drivers/lcd.o: drivers/lcd.c include/lcd.h
	$(CC) $(CFLAGS) -c $< -o $@

drivers/samsung.o: drivers/samsung.c include/samsung.h
	$(CC) $(CFLAGS) -c $< -o $@

drivers/apbtimer.o: ../drivers/xnu/timer/pxa986_apbtimer.c
	$(CC) $(CFLAGS) -c $< -o $@

pe_main.o: pe_main.c
	$(CC) $(CFLAGS) -c $< -o $@

pe.elf: $(OBJS) pe.ld
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(OBJS) -lgcc

pe.bin: pe.elf
	$(OBJCOPY) -O binary $< $@

# The smoke test: one page of assembly, no C, to prove the bootloader runs our
# code at all (see boot/smoke.S). Linked at 0x10008000 like the real kernel.
smoke: smoke.bin
	@$(SIZE) smoke.elf

# Its own linker script: the real pe.ld expects the C runtime's .bss symbols.
smoke.elf: boot/smoke.o smoke.ld
	$(CC) -mcpu=cortex-a9 -marm -mfloat-abi=soft -nostdlib -Wl,--build-id=none \
	  -T smoke.ld -o $@ boot/smoke.o

smoke.bin: smoke.elf
	$(OBJCOPY) -O binary $< $@

clean:
	rm -f $(OBJS) pe.elf pe.bin smoke.elf smoke.bin

.PHONY: all clean smoke
