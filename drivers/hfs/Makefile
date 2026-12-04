# make_hfs: a small static binary for the tablet, built with the same toolchain
# as everything else here.
#
# The volume header is big endian and the offsets are fixed, so the structure is
# checked by a host test that reads back what this writes.

# make_hfs runs on the machine that prepares the card, not on the tablet: it is
# a host tool. Building it for arm-none-eabi fails at link time because that
# toolchain has no system libc (_open, _write, _close, _lseek are not there),
# and it would be pointless anyway.
HOSTCC ?= cc
CFLAGS := -O2 -Wall -Wextra -Werror -std=c99

all: make_hfs_host

make_hfs_host: make_hfs.c
	$(HOSTCC) $(CFLAGS) -o $@ $<

check: make_hfs_host
	sh ./tests/check_volume.sh ./make_hfs_host

clean:
	rm -f make_hfs_host
