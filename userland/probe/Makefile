# The probe: squares and the LCD controller's own address, never a black screen.
CROSS ?= arm-none-eabi-
CFLAGS = -mcpu=cortex-a9 -marm -mfloat-abi=soft -ffreestanding -nostdlib \
         -fno-builtin -fno-stack-protector -fno-pic -O2 -Wall -Wextra
MKIMG = ../../tools/mkfbimg.py

all: probe-uboot.img probe-samsung.img

start.o: start.S
	$(CROSS)gcc $(CFLAGS) -c start.S -o start.o

probe.o: probe.c
	$(CROSS)gcc $(CFLAGS) -c probe.c -o probe.o

probe.elf: start.o probe.o link.ld
	$(CROSS)gcc $(CFLAGS) -T link.ld -o probe.elf start.o probe.o

probe.bin: probe.elf
	$(CROSS)objcopy -O binary probe.elf probe.bin
	@python3 -c "import os;print('probe.bin: %d bytes' % os.path.getsize('probe.bin'))"

probe-uboot.img: probe.bin $(MKIMG)
	python3 $(MKIMG) probe.bin probe-uboot.img --addr 0x30000800

probe-samsung.img: probe.bin $(MKIMG)
	python3 $(MKIMG) probe.bin probe-samsung.img --addr 0x10008000

clean:
	rm -f *.o *.elf *.bin *.img

.PHONY: all clean
