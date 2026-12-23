CROSS ?= arm-linux-gnueabi-
CFLAGS = -mcpu=cortex-a7 -marm -ffreestanding -nostdlib
all: boot-screen.img
screen.elf: start.S link.ld
	$(CROSS)gcc $(CFLAGS) -T link.ld -o $@ start.S
screen.bin: screen.elf
	$(CROSS)objcopy -O binary $< $@
boot-screen.img: screen.bin mkimg.py
	python3 mkimg.py screen.bin $@
clean:
	rm -f *.elf *.bin *.img *.tar
