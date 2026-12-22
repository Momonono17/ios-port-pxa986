CROSS ?= arm-linux-gnueabi-
CC = $(CROSS)gcc
OBJCOPY = $(CROSS)objcopy
CFLAGS = -mcpu=cortex-a9 -marm -ffreestanding -nostdlib -O2
all: boot-return.img
start.o: start.S
	$(CC) $(CFLAGS) -c start.S -o start.o
return.elf: start.o link.ld
	$(CC) $(CFLAGS) -T link.ld -o return.elf start.o -lgcc
return.bin: return.elf
	$(OBJCOPY) -O binary return.elf return.bin
boot-return.img: return.bin mkimg.py
	python3 mkimg.py return.bin boot-return.img
clean:
	rm -f *.o *.elf *.bin *.img
