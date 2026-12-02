CROSS ?= arm-linux-gnueabi-
CFLAGS = -mcpu=cortex-a9 -marm -ffreestanding -nostdlib -fno-builtin -fno-stack-protector -fno-tree-loop-distribute-patterns -O2 -Wall -Wextra
all: boot-fb.img
start.o: start.S
	$(CROSS)gcc $(CFLAGS) -c start.S -o start.o
fb.o: fb.c fbdraw.h
	$(CROSS)gcc $(CFLAGS) -c fb.c -o fb.o
fb.elf: start.o fb.o link.ld
	$(CROSS)gcc $(CFLAGS) -T link.ld -o fb.elf start.o fb.o
fb.bin: fb.elf
	$(CROSS)objcopy -O binary fb.elf fb.bin
boot-fb.img: fb.bin mkimg.py
	python3 mkimg.py fb.bin boot-fb.img
clean:
	rm -f *.o *.elf *.bin *.img
