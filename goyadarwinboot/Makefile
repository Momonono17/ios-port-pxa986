# GoyaDarwinBoot
#
# Build: make                       (host gcc only, no cross compiler needed)
#        make CROSS=arm-none-eabi-  (if one is installed)
# Output: gdboot.bin, a raw blob linked at LOAD_ADDR.
#
# Not .PHONY: it is a real file, and make must be able to see it as up to date.
#
# LOAD_ADDR must match the boot.img header's kernel address:
#   U-Boot  (fastboot boot)  0x30000800   -- measured on the tablet
#   S-Boot  (fastboot flash) 0x10008000
#
# The blob is freestanding: no libc, no startup code, no libgcc. Every symbol it
# needs is in start.S, so the only thing the compiler is used for is assembling
# it -- which is why `as` alone is enough and a cross compiler is optional.

CROSS   ?= arm-none-eabi-
CC      := $(CROSS)gcc
AS      := $(CROSS)as
LD      := $(CROSS)ld
OBJCOPY := $(CROSS)objcopy
NM      := $(CROSS)nm

LOAD_ADDR ?= 0x30000800

ASFLAGS := -mcpu=cortex-a9 -mfloat-abi=soft
LDFLAGS := -T gdboot.ld -nostdlib -static --defsym=LOAD_ADDR=$(LOAD_ADDR) \
           --build-id=none

# The checks live in the recipe that produces the ELF, not in a phony `all`:
# a phony target is rebuilt every run, and listing it as the default made make
# report "gdboot.elf: No such file or directory" right after building it.
all: gdboot.bin

gdboot.elf: start.o gdload.o gdboot.ld
	$(LD) $(LDFLAGS) -o $@ start.o gdload.o
	@$(NM) $@ | grep -q ' _start' || \
	  { echo "ERROR: _start is missing"; exit 1; }
	@$(NM) $@ | grep -q ' gdboot_payload_offset' || \
	  { echo "ERROR: gdboot_payload_offset is missing"; exit 1; }
	@$(NM) $@ | grep -q ' __gdboot_end' || \
	  { echo "ERROR: __gdboot_end is missing (the kernel would have nowhere to go)"; exit 1; }

start.o: start.S
	$(AS) $(ASFLAGS) -o $@ $<

gdload.o: gdload.c
	$(CC) -c -Os -marm -mcpu=cortex-a9 -mfloat-abi=soft -ffreestanding -fno-builtin -fno-pic -fno-stack-protector -fno-tree-loop-distribute-patterns -fno-unwind-tables -fno-asynchronous-unwind-tables -std=gnu99 -o $@ $<

gdboot.bin: gdboot.elf
	$(OBJCOPY) -O binary $< $@
	@ls -l $@

clean:
	rm -f start.o gdboot.elf gdboot.bin

.PHONY: clean
