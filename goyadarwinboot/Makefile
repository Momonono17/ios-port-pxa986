# GoyaDarwinBoot
#
# Build: make                       (host gcc only, no cross compiler needed)
#        make CROSS=arm-none-eabi-  (if one is installed)
# Output: gdboot.bin, a raw blob linked at LOAD_ADDR.
#
# LOAD_ADDR must match the boot.img header's kernel address:
#   U-Boot  (fastboot boot)  0x30000800   -- measured on the tablet
#   S-Boot  (fastboot flash) 0x10008000
#
# The blob is freestanding: no libc, no startup code, no libgcc. Every symbol it
# needs is in start.S, so the only thing the compiler is used for is assembling
# it -- which is why `as` alone is enough and a cross compiler is optional.

CROSS   ?= arm-none-eabi-
AS      := $(CROSS)as
LD      := $(CROSS)ld
OBJCOPY := $(CROSS)objcopy
NM      := $(CROSS)nm

LOAD_ADDR ?= 0x30000800

ASFLAGS := -mcpu=cortex-a9 -mfloat-abi=soft
LDFLAGS := -T gdboot.ld -nostdlib -static -Wl,--defsym,LOAD_ADDR=$(LOAD_ADDR) \
           -Wl,--build-id=none

all: gdboot.bin
	@$(NM) gdboot.elf | grep -q ' _start' || \
	  { echo "ERROR: _start is missing"; exit 1; }
	@$(NM) gdboot.elf | grep -q ' gdboot_payload_offset' || \
	  { echo "ERROR: gdboot_payload_offset is missing"; exit 1; }
	@$(SIZE) gdboot.elf

gdboot.elf: start.o gdboot.ld
	$(LD) $(LDFLAGS) -o $@ start.o

start.o: start.S
	$(AS) $(ASFLAGS) -o $@ $<

gdboot.bin: gdboot.elf
	$(OBJCOPY) -O binary $< $@
	@ls -l $@

clean:
	rm -f start.o gdboot.elf gdboot.bin

.PHONY: all clean
