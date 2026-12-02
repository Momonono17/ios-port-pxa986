# PXA986 SDHCI / eMMC driver for XNU

Status: **written, self-tested on the host, never built against XNU, never run
on the tablet.**

## What it is

`pxa986_sdhci.c` drives the SD Host Controller blocks of the PXA986 — the
standard SDHCI register set, not a Marvell-specific one, so the register
semantics come from the public SD Host Controller Simplified Specification.

Two layers, same shape as the serial driver:

1. **Register layer** (`sdhci_*`): reset, clock, power, interrupt status,
   command submission, PIO and ADMA2 data paths, card identification (eMMC
   via CMD1, SD via CMD8/ACMD41), EXT_CSD read, 8-bit bus width, block
   read/write. No XNU dependency.
2. **XNU glue**: an IOService that owns the controller and exposes the card as
   a block device. Left as `HOOK()` points.

| Hook | What it needs from the tree |
|------|-----------------------------|
| `HOOK(clock)` | the SDHCI input clock (50 MHz assumed; not documented for this SoC) |
| `HOOK(IOService)` | `class PXA986SDHCI : public IOService`, `start()`/`stop()` |
| `HOOK(interrupt)` | the ICU source of the controller found, cascaded through GIC SPI 1 |
| `HOOK(block device)` | an `IOBlockStorageDevice` calling `pxa986_sdhci_read/write` |
| `HOOK(root)` | which controller holds the system image, once the tablet says so |

## Controller bases

From the T110 kernel (see `notes/registres-pxa986.md`): SDH0 `0xd4280000`,
SDH1 `0xd4280800`, SDH2 `0xd4281000`. **Which one is the eMMC and which is the
SD slot is not known** — the two T110 source files even disagree on the
numbering. The driver therefore probes all three and reports what answered;
it never assumes.

## Host self-test

    cc -DPXA986_SDHCI_HOST -I. pxa986_sdhci.c tests/pxa986_sdhci_test.c -o t && ./t

The test replaces the six register accessors with a fake controller and
checks: accessor widths and byte order, reset success and stuck-reset
failure, the identification and data clock divisors, command submission
(argument, index, R2 response extraction, error code kept, timeout is not
success), the single/multi-block/DMA transfer setup, the ADMA2 table for a
transfer larger than 64 KiB, and a block read and write through the PIO path.

## What is still uncertain

- The SDHCI input clock, and whether the bootloader leaves the block clocked
  and the pin mux set.
- The ICU source numbers of the three controllers.
- Card detect wiring (the driver reads PRESENT_STATE, which is enough if the
  controller has a card-detect pin wired).
- eMMC boot partitions and RPMB: not implemented.
- 8-bit bus width is attempted for eMMC only when EXT_CSD says the card
  supports it; otherwise the driver falls back to 4-bit.
