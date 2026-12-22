CROSS ?= arm-none-eabi-
CC = $(CROSS)gcc
OBJCOPY = $(CROSS)objcopy
CFLAGS = -mcpu=cortex-a9 -marm -ffreestanding -nostdlib -O2 -Wall
all: uart.bin
start.o: start.S
	$(CC) $(CFLAGS) -c start.S -o start.o
uart.o: uart.c uart.h
	$(CC) $(CFLAGS) -c uart.c -o uart.o
uart.elf: start.o uart.o link.ld
	$(CC) $(CFLAGS) -T link.ld -o uart.elf start.o uart.o -lgcc
uart.bin: uart.elf
	$(OBJCOPY) -O binary uart.elf uart.bin
clean:
	rm -f *.o *.elf *.bin
