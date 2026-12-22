CROSS ?= arm-linux-gnueabi-
CFLAGS = -mcpu=cortex-a9 -marm -ffreestanding -nostdlib -fno-builtin -fno-stack-protector -fno-tree-loop-distribute-patterns -O2 -Wall -Wextra
all: boot-timer.img
start.o: start.S
	$(CROSS)gcc $(CFLAGS) -c start.S -o start.o
timer.o: timer.c fbdraw.h pxa986_apbtimer.h
	$(CROSS)gcc $(CFLAGS) -c timer.c -o timer.o
pxa986_apbtimer.o: pxa986_apbtimer.c pxa986_apbtimer.h
	$(CROSS)gcc $(CFLAGS) -c pxa986_apbtimer.c -o pxa986_apbtimer.o
timer.elf: start.o timer.o pxa986_apbtimer.o link.ld
	$(CROSS)gcc $(CFLAGS) -T link.ld -o timer.elf start.o timer.o pxa986_apbtimer.o
timer.bin: timer.elf
	$(CROSS)objcopy -O binary timer.elf timer.bin
boot-timer.img: timer.bin mkimg.py
	python3 mkimg.py timer.bin boot-timer.img
clean:
	rm -f *.o *.elf *.bin *.img
