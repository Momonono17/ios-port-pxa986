# make_hfs: a small static binary for the tablet, built with the same toolchain
# as everything else here.
#
# The volume header is big endian and the offsets are fixed, so the structure is
# checked by a host test that reads back what this writes.

CROSS   ?= arm-none-eabi-
CC      := $(CROSS)gcc
STRIP   := $(CROSS)strip

CFLAGS  := -Os -Wall -Wextra -Werror -std=c99 -ffunction-sections -fdata-sections

# -static without -nostdlib: the linker pulls in only what the code uses
# (write, lseek, open, close, memset), so the binary stays small and runs on a
# system with no libc at all.
all: make_hfs

make_hfs: make_hfs.c
	$(CC) $(CFLAGS) -o $@ $< -static -Wl,--gc-sections
	$(STRIP) $@
	@echo "make_hfs: $$(wc -c < $@) bytes"

# The host build runs on the developer machine or the CI runner, so the structure
# can be checked without a tablet.
host: make_hfs.c
	$(HOSTCC) -O1 -Wall -Wextra -Werror -std=c99 -o make_hfs_host $<

check: host
	./tests/check_volume.sh ./make_hfs_host

clean:
	rm -f make_hfs make_hfs_host
