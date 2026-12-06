# Faster U-Boot for the reComputer RK3588 and RK3576

Seeed's firmware spent most of the reComputers' start-up in U-Boot, before
Linux: about 12.5 s on the RK3588 and about 3.5 s on the RK3576, scanning USB
and training PCIe links for devices it never boots from. This folder rebuilds
Seeed's own U-Boot with a few small changes and writes it to the box's SPI
flash. Both bench boxes run it since 6 Dec 2026.

| Measured on the bench boxes, 6 Dec 2026 | RK3588, Seeed's U-Boot | RK3588, Godwit's | RK3576, Seeed's U-Boot | RK3576, Godwit's |
|---|---|---|---|---|
| U-Boot start to Linux (kernel's clock at its first line) | 12.6 s | **0.75 s** | 3.36-3.64 s | **1.75 s** |
| Power-on to the HMI's notice screen, by stopwatch | 20 s | **8.5 s** | 11.7-13 s | **10.44 s** |

Linux, its device tree and its drivers are not changed. Every USB port, both
Ethernet ports, the NVMe drive, the M.2 socket (RK3588) and the miniPCIe slot
(RK3576) come up in Linux exactly as before, so USB devices, a LoRa or
cellular card and anything else plugged in later work as they would with
Seeed's firmware. This was checked on both boxes after the change.

Files:

| File | What it is |
|---|---|
| `0001-godwit-boot-speed-rk3588.patch` | The RK3588 changes, applied on top of Seeed's U-Boot |
| `0001-godwit-boot-speed-rk3576.patch` | The RK3576 changes (see [The RK3576](#the-rk3576)) |
| `build-u-boot.sh` | Fetches the exact sources Seeed built from, applies the patch, builds, and packages the image for the flash |

## How the box starts

The SPI flash chip in the box holds, in order:

| Offset | Part | What it does |
|---|---|---|
| 0x8000 | Rockchip's DDR blob and U-Boot SPL (`idbloader`) | Trains the memory, then loads the next part. Tries the **microSD card first** and then the SPI flash. |
| 0x800000 | A FIT image (`u-boot.itb`) | ARM Trusted Firmware (3 parts), U-Boot, and U-Boot's own device tree |

U-Boot then reads `extlinux.conf` from the NVMe drive's first partition and
starts Linux. Only the FIT image at 0x800000 is changed here. The DDR blob, the
SPL and ARM Trusted Firmware are Seeed's, byte for byte.

## What was slow (RK3588)

Seeed's U-Boot is Radxa's Rockchip U-Boot (2017.09 base, branch
`next-dev-v2024.10`) with Seeed's patches from Armbian's build tree. On the
RK3588 it was built from commit `39cd993e` (the `S39cd` in its version
string). Its console log (see
[Seeing U-Boot's log](#seeing-u-boots-log-without-a-serial-cable)) shows three
costs:

1. **A USB-stick scan at every power-on.** `CONFIG_ROCKCHIP_USB_BOOT=y` makes
   the board code run `usb start` and look for a USB drive to boot from,
   before the boot menu even runs. That means bringing up both USB 3
   controllers and four USB 2 hosts and waiting for ports to settle.
2. **Every PCIe slot is trained, used or not.** U-Boot's device tree enables
   all four PCIe controllers: `fe150000` (the NVMe), `fe170000` and `fe190000`
   (the two 2.5 GbE Ethernet chips) and `fe180000` (the second M.2 socket).
   Rockchip's driver waits 220 ms for each one, polls an empty slot for
   another 500 ms, and after any link comes up sleeps a flat 1 s "in case the
   link is still changing speed". That is about 4.4 s for one drive.
3. **USB before NVMe in the boot order.** `boot_targets` starts
   `usb0 mmc1 nvme0`, so even without item 1 the boot menu would scan USB
   first.

U-Boot never sets up the HDMI ports (its device tree has no display nodes),
so the display hardware was not a cause.

## The fix (RK3588)

All four changes are in `0001-godwit-boot-speed-rk3588.patch`:

| Change | Where | Why it is safe |
|---|---|---|
| Drop `CONFIG_ROCKCHIP_USB_BOOT` | defconfig | Godwit always boots from NVMe. USB boot is still possible as a fallback (next row). |
| NVMe first in `boot_targets`: `nvme0 nvme1 usb0 mmc1 ...` | `include/configs/rockchip-common.h` | The other devices are still tried, but only if the NVMe boot fails. |
| Disable `pcie2x1l0`, `pcie2x1l1`, `pcie2x1l2` | U-Boot's device tree only | U-Boot doesn't need the Ethernet chips or the second M.2 socket. Linux has its own device tree and resets and trains every slot itself. |
| Wait 100 ms after a PCIe link comes up instead of 1 s | `drivers/pci/pcie_dw_rockchip.c` | 100 ms is the PCIe specification's minimum wait before talking to a device on a link faster than 5 GT/s. The NVMe link trains at Gen3 x4. |

It also turns on `CONFIG_BOOTSTAGE_PRINTF_TIMESTAMP`, which prints a time on
every U-Boot console line, so the next measurement needs no guesswork.

What is left before Linux on the RK3588: about 0.9 s for the boot ROM, memory
training and the SPL, then 0.75 s of U-Boot, of which 0.38 s is the NVMe link
and 43 ms is loading the 42 MB kernel.

## The RK3576

Seeed's RK3576 U-Boot has neither the start-up USB-stick scan nor the extra
PCIe slots: its defconfig doesn't set `CONFIG_ROCKCHIP_USB_BOOT`, and its
device tree enables one PCIe controller, the NVMe's. The box's miniPCIe slot
is left to Linux, with or without this change. It does still have USB first
in the boot order (with `CONFIG_CMD_USB=y`, the boot menu runs `usb start`
before reaching the NVMe) and the same 1 s wait after the NVMe link.

`0001-godwit-boot-speed-rk3576.patch` therefore makes only these changes:

| Change | Where |
|---|---|
| NVMe first in `boot_targets` | `include/configs/rockchip-common.h` |
| Wait 100 ms after a PCIe link comes up instead of 1 s | `drivers/pci/pcie_dw_rockchip.c` |
| Timestamp every console line (`CONFIG_BOOTSTAGE_PRINTF_TIMESTAMP`) | defconfig |
| Copy U-Boot's console to the boot-log area (`CONFIG_PSTORE`, which Seeed's RK3576 defconfig leaves off) | defconfig |

There is no device tree change.

Differences from the RK3588 worth knowing:

- **Older factory firmware.** The bench RK3576 shipped with U-Boot built
  16 Apr 2026 from Radxa commit `8e7d806e` (`S8e7d` in its version string),
  DDR blob v1.08 and BL31 v1.20. Godwit's build uses the same pinned June
  sources as the RK3588, which adds Seeed's two later device-tree fixes for
  the RK3576: the recovery-key threshold (1 750 µV to 100 000 µV; Seeed found
  the old value let noise on the OTG port push U-Boot into download mode at
  start-up) and the SD slot marked `non-removable`. A `--stock` build's
  device tree differs from the April one on the flash in exactly those two
  places.
- **No boot log.** The April DDR blob doesn't tell U-Boot where the boot-log
  area is, so `/sys/fs/pstore/boot-log-ramoops-0` stays empty even with
  `CONFIG_PSTORE` on. The kernel's clock (first line of `dmesg`) and the
  firmware string on the kernel command line are the checks instead (see
  step 3).
- **Different FIT layout.** The load addresses differ from the RK3588's; the
  script copies them from the box's own image.

Results on the bench RK3576, 6 Dec 2026:

| | Seeed's U-Boot | Godwit's, from a microSD card | Godwit's, in the SPI flash |
|---|---|---|---|
| Firmware string (`androidboot.fwver`) | `uboot-rmbian-201-04/16/2026` | `uboot-39cd993-di-12/06/2026` | the same |
| Linux starts, kernel's clock | 3.36 s cold, 3.64 s restart | 1.78 s (twice) | **1.75 s** |
| Power-on to the notice, by stopwatch | 11.7-13 s (earlier runs) | 12.24 s, 10.47 s | **10.44 s** |

The two card runs were the same boot on the kernel's clock but 1.8 s apart by
stopwatch, so a single hand-timed run is good to about ±1 s. NVMe, both
Ethernet ports, Wi-Fi, USB (hubs and the C920 webcam), the HMI and the
language model all came up as before, with no failed services.

## Seeing U-Boot's log without a serial cable

Rockchip's U-Boot copies its console (SPL, ARM Trusted Firmware and U-Boot)
into the `boot-log` area of the ramoops region the device tree reserves
(0x110000 on the RK3588, 0x40110000 on the RK3576). The kernel shows it when
`CONFIG_PSTORE_BOOT_LOG=y`, which Godwit's kernel config now sets
(`recipes-kernel/linux/files/recomputer-yocto.cfg`, for both boxes). After any
boot:

```
mount -t pstore pstore /sys/fs/pstore     # if it is not mounted yet
cat /sys/fs/pstore/boot-log-ramoops-0
```

This works on the RK3588. On the RK3576 the file doesn't appear (see above).

Lines to look for: `Total: 503.662/896.857 ms` at the end of the SPL (its own
time / time since power-on), `Trying to boot from MMC2` or `MTD2` (the microSD
card or the SPI flash), the timestamps on U-Boot's lines, and its own
`Total:` just before `Starting kernel ...`.

The time base: U-Boot's timestamps start near zero when U-Boot starts, and the
kernel's log carries on from U-Boot's last one. So the first line of `dmesg`
counts U-Boot's time but not the boot ROM, memory training or SPL, which come
before it (about 0.9 s from the SPI flash on the RK3588).

## Step by step

You need:

- A computer with git, make, gcc, bison, flex, python3, the device-tree
  compiler (`dtc`, `fdtget`), `mkimage` (u-boot-tools) and an aarch64 cross
  compiler. On Ubuntu: `sudo apt install git build-essential bison flex
  python3 device-tree-compiler u-boot-tools gcc-aarch64-linux-gnu`.
- SSH to the box as root. The box has no `scp` server, so files go over
  `ssh ... 'cat > file' < file`.
- A microSD card you can wipe, and a card reader. One card per box type: the
  card ends up holding that box's U-Boot and becomes its recovery card. Never
  put an RK3588 card in an RK3576 or the other way round.

Set two variables in your shell first, from the repo's `os/` folder:

```
BOARD=recomputer-rk3588          # or recomputer-rk3576
BOX=root@<the box's address>
F=agl/firmware/$BOARD
```

### 1. Back up the SPI flash

```
mkdir -p $F
ssh $BOX 'cat /dev/mtd0ro' > $F/spi-backup.bin
ssh $BOX 'sha256sum /dev/mtd0ro'
sha256sum $F/spi-backup.bin
```

The two sums must match and the file must be 16,777,216 bytes. Keep this file:
it is the only copy of the box's factory firmware. `agl/` is ignored by git.

To see which firmware the box has: `strings $F/spi-backup.bin | grep 'U-Boot 2017'`
(the `S` field is the Radxa commit) and
`ssh $BOX 'tr " " "\n" < /proc/cmdline | grep fwver'`.

### 2. Build

```
boards/recomputer-rk/u-boot/build-u-boot.sh --board $BOARD --atf-from $F/spi-backup.bin
```

The script:

1. fetches Radxa's U-Boot at commit `39cd993e`;
2. fetches Seeed's patches, defconfig and U-Boot device tree for the board
   from Armbian's build tree at commit `b5f8dae9` and applies them (it skips
   one RK3566 host-tool patch that is already in Radxa's tree);
3. applies `0001-godwit-boot-speed-rk3588.patch` or `-rk3576.patch`;
4. builds `u-boot-nodtb.bin` and `u-boot.dtb`;
5. reads the layout of the box's own FIT image from the backup, copies the
   ARM Trusted Firmware parts out of it, checking each against the SHA-256
   the old image recorded for it, and packs them with the new U-Boot into
   `u-boot-godwit.itb` (`mkimage -E -B 0x200`, the same layout as Seeed's);
6. writes `u-boot-godwit-spi-region.bin`: that image padded with 0xff to
   cover the old one, in whole 4 KB flash blocks.

Results land in `$F`. Run it with `--stock` to build Seeed's U-Boot unchanged:
on the RK3588 its `u-boot-stock.dtb` is byte-identical to the device tree in
the factory flash, which proves the sources match (for the RK3576, see
[The RK3576](#the-rk3576)).

### 3. Test from a microSD card first

The SPL tries the microSD card before the SPI flash, so a card holding the new
image tests it without touching the flash. Take the card out and the box is
back on its own firmware.

On the computer, with the card in the card reader:

1. Find the card. `lsblk -o NAME,SIZE,MODEL,TRAN` and `ls -l /dev/disk/by-id/`
   list it. Use its `/dev/disk/by-id/...` name (it includes the card's
   serial) so the commands below can't hit another disk. Unmount it if it
   was mounted.
2. Write the image 8 MB into the card (sector 16384), where the SPL looks:
   ```
   CARD=/dev/disk/by-id/<the card>
   IMG=$F/u-boot-godwit.itb
   sudo wipefs -a $CARD
   sudo dd if=$IMG of=$CARD bs=512 seek=16384 conv=fsync
   ```
   `wipefs` clears the old partition table, so nothing tries to mount a
   filesystem the image partly overwrote.
3. Check it, reading the card itself rather than the computer's cache:
   ```
   sudo dd if=$CARD bs=512 skip=16384 count=$(( ($(stat -c %s $IMG) + 511) / 512 )) iflag=direct status=none \
       | cmp -n $(stat -c %s $IMG) - $IMG && echo VERIFIED
   ```
4. Put the card in the box's microSD slot and power it off and on. The
   running Linux can't see a card inserted while it runs, but the SPL looks
   at the slot itself at start-up.
5. When it is up, check that the box ran the card's U-Boot:
   ```
   ssh $BOX 'tr " " "\n" < /proc/cmdline | grep fwver; dmesg | head -1'
   ```
   The firmware string should end `uboot-39cd993-di-<build date>` (Seeed's
   reads `uboot-rmbian-...`), and the kernel's first line should carry an
   earlier time than before. On the RK3588 the boot log also says
   `Trying to boot from MMC2`. Check the devices too: `ls /sys/bus/pci/devices`
   (the NVMe, plus the two Realtek Ethernet chips on the RK3588),
   `ip -br link`, `lsusb`, and `systemctl --failed`.

The SPL loads more slowly from the card (about 1.3 s against 0.9 s on the
RK3588), so the stopwatch reads a little slower than it will from the flash.

### 4. Write it to the SPI flash

With the box running (the card can stay in; it is not used for this):

```
R=$F/u-boot-godwit-spi-region.bin
ssh $BOX 'cat > /tmp/region.bin' < $R
sha256sum $R; ssh $BOX 'sha256sum /tmp/region.bin'          # must match
ssh $BOX 'sha256sum /dev/mtd0ro'; sha256sum $F/spi-backup.bin   # must match: the chip is still factory
ssh $BOX 'dd if=/tmp/region.bin of=/dev/mtdblock0 bs=4096 seek=2048 conv=fsync,notrunc && sync && echo 3 > /proc/sys/vm/drop_caches'
```

`seek=2048` in 4 KB blocks is offset 0x800000. `/dev/mtdblock0` erases each
4 KB block before writing it; `/dev/mtd0ro` reads the chip back.

Check the whole chip against what it should now hold, the backup with only
that area replaced:

```
cp $F/spi-backup.bin /tmp/expected.bin
dd if=$R of=/tmp/expected.bin bs=4096 seek=2048 conv=notrunc
ssh $BOX 'cat /dev/mtd0ro' | cmp - /tmp/expected.bin && echo FLASH-VERIFIED
```

Then take the microSD card out, power the box off and on, and check as in
step 3.5: the firmware string is Godwit's with no card in, so it came from
the flash (on the RK3588 the boot log also says `Trying to boot from MTD2`).
Keep the card as the box's recovery card.

### If it goes wrong

- **The box doesn't start after the flash write.** The SPL is untouched, so
  put the microSD card from step 3 back in: the box starts from the card.
  Then write the factory area back (next item), or fix and write again.
- **Going back to Seeed's U-Boot.** Write the same area from the backup:
  ```
  dd if=$F/spi-backup.bin of=/tmp/factory-region.bin bs=4096 skip=2048 count=$(( $(stat -c %s $R) / 4096 ))
  ssh $BOX 'cat > /tmp/region.bin' < /tmp/factory-region.bin
  ssh $BOX 'dd if=/tmp/region.bin of=/dev/mtdblock0 bs=4096 seek=2048 conv=fsync,notrunc && sync'
  ssh $BOX 'cat /dev/mtd0ro' | cmp - $F/spi-backup.bin && echo FACTORY-RESTORED
  ```
- **Nothing starts, even from a card.** Seeed's recovery mode (Maskrom, with
  the recovery button and the USB-C port) can rewrite the whole flash with
  Rockchip's tools. It was not needed here.

## Where the sources come from

- Radxa U-Boot: <https://github.com/radxa/u-boot>, branch `next-dev-v2024.10`,
  commit `39cd993e5d6296635438e84f4576b3a9bf76f86e`.
- Seeed's reComputer patches in Armbian's build tree:
  <https://github.com/armbian/build>, commit
  `b5f8dae9587a1d5aa10656cd5d8a737e55014a25`, folder
  `patch/u-boot/legacy/u-boot-radxa-rk35xx/`: the root `*.patch` files,
  `board_recomputer-<soc>-devkit/`, `defconfig/recomputer-<soc>-devkit_defconfig`
  and `dt/<soc>-recomputer-<soc>-devkit.dts`.
- ARM Trusted Firmware and the DDR blob: Rockchip's, reused from the box's own
  flash (RK3588: BL31 v1.48, DDR v1.20; RK3576: BL31 v1.20, DDR v1.08).
