# The launcher: the home screen, drawn on the framebuffer U-Boot reserved.
CROSS ?= arm-none-eabi-
CFLAGS = -mcpu=cortex-a9 -marm -mfloat-abi=soft -ffreestanding -nostdlib \
         -fno-builtin -fno-stack-protector -fno-pic -O2 -Wall -Wextra
MKIMG = ../../tools/mkfbimg.py

all: ui-uboot.img ui-samsung.img

start.o: start.S
	$(CROSS)gcc $(CFLAGS) -c start.S -o start.o

gfx.o: ../gfx/gfx.c ../gfx/gfx.h ../libc/font5x7.h
	$(CROSS)gcc $(CFLAGS) -c ../gfx/gfx.c -o gfx.o

ui.o: ui.c ui.h ../gfx/gfx.h
	$(CROSS)gcc $(CFLAGS) -c ui.c -o ui.o

main.o: main.c ui.h ../gfx/gfx.h
	$(CROSS)gcc $(CFLAGS) -c main.c -o main.o

# -lgcc for the compiler's own helpers: a 32-bit divide on ARMv7 has no
# instruction, so gcc calls __aeabi_uidiv, which lives in libgcc.
ui.elf: start.o main.o ui.o gfx.o link.ld
	$(CROSS)gcc $(CFLAGS) -T link.ld -o ui.elf start.o main.o ui.o gfx.o -lgcc

ui.bin: ui.elf
	$(CROSS)objcopy -O binary ui.elf ui.bin
	@python3 -c "import os;print('ui.bin: %d bytes' % os.path.getsize('ui.bin'))"

ui-uboot.img: ui.bin $(MKIMG)
	python3 $(MKIMG) ui.bin ui-uboot.img --addr 0x30000800

ui-samsung.img: ui.bin $(MKIMG)
	python3 $(MKIMG) ui.bin ui-samsung.img --addr 0x10008000

clean:
	rm -f *.o *.elf *.bin *.img

.PHONY: all clean
