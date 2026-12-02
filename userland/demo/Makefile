# The userland demo: stages on the real screen, no libc, no interrupts.
CROSS ?= arm-none-eabi-
CFLAGS = -mcpu=cortex-a9 -marm -mfloat-abi=soft -ffreestanding -nostdlib \
         -fno-builtin -fno-stack-protector -fno-pic -O2 -Wall -Wextra
MKIMG = ../../tools/mkfbimg.py

all: demo-uboot.img demo-samsung.img

start.o: start.S
	$(CROSS)gcc $(CFLAGS) -c start.S -o start.o

console.o: ../libc/console.c ../libc/console.h
	$(CROSS)gcc $(CFLAGS) -c ../libc/console.c -o console.o

demo.o: demo.c ../libc/console.h
	$(CROSS)gcc $(CFLAGS) -c demo.c -o demo.o

demo.elf: start.o demo.o console.o link.ld
	$(CROSS)gcc $(CFLAGS) -T link.ld -o demo.elf start.o demo.o console.o

demo.bin: demo.elf
	$(CROSS)objcopy -O binary demo.elf demo.bin
	@python3 -c "import os;print('demo.bin: %d bytes' % os.path.getsize('demo.bin'))"

demo-uboot.img: demo.bin $(MKIMG)
	python3 $(MKIMG) demo.bin demo-uboot.img --addr 0x30000800

demo-samsung.img: demo.bin $(MKIMG)
	python3 $(MKIMG) demo.bin demo-samsung.img --addr 0x10008000

clean:
	rm -f *.o *.elf *.bin *.img

.PHONY: all clean
