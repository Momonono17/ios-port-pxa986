# The first userland program. Built for armv7, no libc, no runtime.
CROSS ?= arm-none-eabi-
CFLAGS = -mcpu=cortex-a9 -marm -mfloat-abi=soft -ffreestanding -nostdlib \
         -fno-builtin -fno-stack-protector -fno-pic -O2 -Wall -Wextra
MKIMG = ../../tools/mkfbimg.py

all: hello.bin

start.o: start.S
	$(CROSS)gcc $(CFLAGS) -c start.S -o start.o

hello.o: hello.c
	$(CROSS)gcc $(CFLAGS) -c hello.c -o hello.o

hello.elf: start.o hello.o link.ld
	$(CROSS)gcc $(CFLAGS) -T link.ld -o hello.elf start.o hello.o

hello.bin: hello.elf
	$(CROSS)objcopy -O binary hello.elf hello.bin
	@python3 -c "import os;print('hello.bin: %d bytes' % os.path.getsize('hello.bin'))"

# The images that run on the tablet: same builder, same stock-shaped header.
hello-uboot.img: hello.bin $(MKIMG)
	python3 $(MKIMG) hello.bin hello-uboot.img --addr 0x30000800

hello-samsung.img: hello.bin $(MKIMG)
	python3 $(MKIMG) hello.bin hello-samsung.img --addr 0x10008000

clean:
	rm -f *.o *.elf *.bin *.img

.PHONY: all clean
