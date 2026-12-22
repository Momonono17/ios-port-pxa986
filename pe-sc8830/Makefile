# Spreadtrum SC8830 / SC7730S (SM-T113, goyavewifi) platform expert
#
# Build: make CROSS=arm-none-eabi-
# Output: pe.bin, a raw image to load at 0x80008000.

CROSS   ?= arm-none-eabi-
CC      := $(CROSS)gcc
OBJCOPY := $(CROSS)objcopy
SIZE    := $(CROSS)size
NM      := $(CROSS)nm
GREP    := grep

CFLAGS  := -mcpu=cortex-a7 -marm -mfloat-abi=soft -ffreestanding -nostdlib \
           -fno-builtin -fno-stack-protector -fno-pic -O2 -Wall -Wextra \
           -Wno-unused-parameter -Iinclude/shim -Iinclude
PE_LOAD_ADDR ?= 0x80008000
LDFLAGS := -T pe.ld -nostdlib -Wl,--build-id=none \
           -Wl,--defsym,PE_LOAD_ADDR=$(PE_LOAD_ADDR)

OBJS := boot/start.o boot/stacks.o \
        lib/io.o lib/console.o \
        drivers/uart.o drivers/gic.o drivers/lcd.o drivers/samsung.o \
        pe_main.o

all: pe.bin
	@$(SIZE) pe.elf
	@$(NM) pe.elf | $(GREP) -w _start || \
	  { echo "ERROR: _start is not in pe.elf"; exit 1; }
	@for s in pe_svc_stack_top pe_irq_stack_top pe_fiq_stack_top \
	          pe_abt_stack_top pe_und_stack_top; do \
	  $(NM) pe.elf | $(GREP) -qw $$s || \
	    { echo "ERROR: stack symbol $$s missing"; exit 1; }; \
	done

boot/start.o: boot/start.S
	$(CC) $(CFLAGS) -c $< -o $@

boot/stacks.o: boot/stacks.c
	$(CC) $(CFLAGS) -c $< -o $@

lib/io.o: lib/io.c
	$(CC) $(CFLAGS) -c $< -o $@

lib/console.o: lib/console.c
	$(CC) $(CFLAGS) -c $< -o $@

drivers/uart.o: drivers/uart.c
	$(CC) $(CFLAGS) -c $< -o $@

drivers/gic.o: drivers/gic.c
	$(CC) $(CFLAGS) -c $< -o $@

drivers/lcd.o: drivers/lcd.c include/lcd.h
	$(CC) $(CFLAGS) -c $< -o $@

drivers/samsung.o: drivers/samsung.c include/samsung.h
	$(CC) $(CFLAGS) -c $< -o $@

pe_main.o: pe_main.c
	$(CC) $(CFLAGS) -c $< -o $@

pe.elf: $(OBJS) pe.ld
	$(CC) $(CFLAGS) $(LDFLAGS) $(OBJS) -lgcc -o $@

pe.bin: pe.elf
	$(OBJCOPY) -O binary $< $@

clean:
	rm -f $(OBJS) pe.elf pe.bin

.PHONY: all clean
