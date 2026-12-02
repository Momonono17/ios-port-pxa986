CROSS ?= arm-linux-gnueabi-
CFLAGS = -mcpu=cortex-a9 -marm -ffreestanding -nostdlib -fno-builtin -fno-stack-protector -fno-tree-loop-distribute-patterns -O2 -Wall -Wextra
# The image builder lives in tools/, two directories up.
MKIMG = ../../tools/mkfbimg.py

all: boot-fb.img boot-fb2.img
start.o: start.S
	$(CROSS)gcc $(CFLAGS) -c start.S -o start.o
fb.o: fb.c fbdraw.h
	$(CROSS)gcc $(CFLAGS) -c fb.c -o fb.o
fb.elf: start.o fb.o link.ld
	$(CROSS)gcc $(CFLAGS) -T link.ld -o fb.elf start.o fb.o
fb.bin: fb.elf
	$(CROSS)objcopy -O binary fb.elf fb.bin
# Two images, same code, two load addresses: U-Boot was seen loading at
# 0x30000800, the Samsung bootloader at 0x10008000. The linked binary is
# position independent (PC-relative only), so it runs at either.
boot-fb.img: fb.bin $(MKIMG)
	python3 $(MKIMG) fb.bin boot-fb.img --addr 0x30000800

boot-fb2.img: fb.bin $(MKIMG)
	python3 $(MKIMG) fb.bin boot-fb2.img --addr 0x10008000
clean:
	rm -f *.o *.elf *.bin *.img
.PHONY: all clean
