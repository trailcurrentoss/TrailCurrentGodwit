# Faster U-Boot for the reComputer RK3588

Seeed's firmware on the reComputer RK3588 took about 13.5 s to get from
power-on to starting Linux, 12.5 s of it in U-Boot scanning USB and
training PCIe links for devices it never boots from. This folder rebuilds
Seeed's own U-Boot with four small changes and writes it to the box's SPI
flash.

| Measured on the bench box, 6 Dec 2026 | Seeed's U-Boot | Godwit's U-Boot |
|---|---|---|
| U-Boot start to "Starting kernel" | about 12.5 s | 0.75 s |
| Power-on to the HMI's notice screen, by stopwatch | 20 s | **8.5 s** |

Linux, its device tree and its drivers are not changed. Every USB port, both
Ethernet ports, the NVMe drive and the M.2 socket come up in Linux exactly as
before, so USB devices, a LoRa or cellular card and anything else plugged in
later work as they would with Seeed's firmware.

Files:

| File | What it is |
|---|---|
| `0001-godwit-boot-speed-rk3588.patch` | The four changes, applied on top of Seeed's U-Boot |
| `0001-godwit-boot-speed-rk3576.patch` | The same for the RK3576, without the device tree change (see [The RK3576](#the-rk3576)) |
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

## What was slow

Seeed's U-Boot is Radxa's Rockchip U-Boot (2017.09 base, branch
`next-dev-v2024.10`, commit `39cd993e`: the `S39cd` in its version string)
with Seeed's patches from Armbian's build tree. Its console log (see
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

## The fix

All four changes are in `0001-godwit-boot-speed-rk3588.patch`:

| Change | Where | Why it is safe |
|---|---|---|
| Drop `CONFIG_ROCKCHIP_USB_BOOT` | defconfig | Godwit always boots from NVMe. USB boot is still possible as a fallback (next row). |
| NVMe first in `boot_targets`: `nvme0 nvme1 usb0 mmc1 ...` | `include/configs/rockchip-common.h` | The other devices are still tried, but only if the NVMe boot fails. |
| Disable `pcie2x1l0`, `pcie2x1l1`, `pcie2x1l2` | U-Boot's device tree only | U-Boot doesn't need the Ethernet chips or the second M.2 socket. Linux has its own device tree and resets and trains every slot itself. |
| Wait 100 ms after a PCIe link comes up instead of 1 s | `drivers/pci/pcie_dw_rockchip.c` | 100 ms is the PCIe specification's minimum wait before talking to a device on a link faster than 5 GT/s. The NVMe link trains at Gen3 x4. |

It also turns on `CONFIG_BOOTSTAGE_PRINTF_TIMESTAMP`, which prints a time on
every U-Boot console line, so the next measurement needs no guesswork.

What is left before Linux: about 0.9 s for the boot ROM, memory training and
the SPL, then 0.75 s of U-Boot, of which 0.38 s is the NVMe link and 43 ms is
loading the 42 MB kernel.

## Seeing U-Boot's log without a serial cable

Rockchip's U-Boot copies its console (SPL, ARM Trusted Firmware and U-Boot)
into the `boot-log` area of the ramoops region the device tree reserves at
0x110000. The kernel shows it when `CONFIG_PSTORE_BOOT_LOG=y`, which Godwit's
kernel config now sets (`recipes-kernel/linux/files/recomputer-yocto.cfg`, for
both boxes). After any boot:

```
mount -t pstore pstore /sys/fs/pstore     # if it is not mounted yet
cat /sys/fs/pstore/boot-log-ramoops-0
```

Lines to look for: `Total: 503.662/896.857 ms` at the end of the SPL (its own
time / time since power-on), `Trying to boot from MMC2` or `MTD2` (the microSD
card or the SPI flash), the timestamps on U-Boot's lines, and its own
`Total:` just before `Starting kernel ...`.

The time base: U-Boot's timestamps start near zero when U-Boot starts, and the
kernel's log carries on from U-Boot's last one. So the first line of `dmesg`
counts U-Boot's time but not the boot ROM, memory training or SPL, which come
before it (about 0.9 s from the SPI flash).

## Step by step

You need:

- A computer with git, make, gcc, bison, flex, python3, the device-tree
  compiler (`dtc`, `fdtget`), `mkimage` (u-boot-tools) and an aarch64 cross
  compiler. On Ubuntu: `sudo apt install git build-essential bison flex
  python3 device-tree-compiler u-boot-tools gcc-aarch64-linux-gnu`.
- SSH to the box as root. Below, `BOX` stands for `root@<the box's address>`;
  set it in your shell (`BOX=root@...`). The box has no `scp` server, so files
  go over `ssh ... 'cat > file' < file`.
- A microSD card you can wipe, and a card reader.

### 1. Back up the SPI flash

On the computer, from the repo's `os/` folder:

```
mkdir -p agl/firmware/recomputer-rk3588
ssh $BOX 'cat /dev/mtd0ro' > agl/firmware/recomputer-rk3588/spi-backup.bin
ssh $BOX 'sha256sum /dev/mtd0ro'
sha256sum agl/firmware/recomputer-rk3588/spi-backup.bin
```

The two sums must match and the file must be 16,777,216 bytes. Keep this file:
it is the only copy of the box's factory firmware. `agl/` is ignored by git.

### 2. Build

```
boards/recomputer-rk/u-boot/build-u-boot.sh --board recomputer-rk3588 \
    --atf-from agl/firmware/recomputer-rk3588/spi-backup.bin
```

The script:

1. fetches Radxa's U-Boot at commit `39cd993e`;
2. fetches Seeed's patches, defconfig and U-Boot device tree from Armbian's
   build tree at commit `b5f8dae9` and applies them (it skips one RK3566
   host-tool patch that is already in Radxa's tree);
3. applies `0001-godwit-boot-speed-rk3588.patch` (or `-rk3576`);
4. builds `u-boot-nodtb.bin` and `u-boot.dtb`;
5. reads the layout of the box's own FIT image from the backup, copies the
   ARM Trusted Firmware parts out of it, checking each against the SHA-256
   the old image recorded for it, and packs them with the new U-Boot into
   `u-boot-godwit.itb` (`mkimage -E -B 0x200`, the same layout as Seeed's);
6. writes `u-boot-godwit-spi-region.bin`: that image padded with 0xff to
   cover the old one, in whole 4 KB flash blocks.

Results land in `agl/firmware/recomputer-rk3588/`. Run it with `--stock` to
build Seeed's U-Boot unchanged: its `u-boot-stock.dtb` is byte-identical to the
device tree in a factory box's flash, which proves the sources match.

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
   IMG=agl/firmware/recomputer-rk3588/u-boot-godwit.itb
   sudo wipefs -a $CARD
   sudo dd if=$IMG of=$CARD bs=512 seek=16384 conv=fsync
   ```
   `wipefs` clears the old partition table, so nothing tries to mount a
   filesystem the image partly overwrote.
3. Check it:
   ```
   sudo dd if=$CARD bs=512 skip=16384 count=$(( ($(stat -c %s $IMG) + 511) / 512 )) status=none \
       | cmp -n $(stat -c %s $IMG) - $IMG && echo VERIFIED
   ```
4. Put the card in the box's microSD slot and power it off and on. The
   running Linux can't see a card inserted while it runs (the slot's power
   only switches on once a card is detected), but the SPL powers the slot
   itself at start-up.
5. When it is up, read the log (above). It should say
   `Trying to boot from MMC2`, U-Boot's version should end in your build's
   date, and U-Boot's lines should carry timestamps. Check the devices too:
   `lspci` (the NVMe and two Realtek Ethernet chips), `ip -br link`, `lsusb`.

The SPL loads more slowly from the card (about 1.3 s against 0.9 s), so the
stopwatch reads a little slower than it will from the flash.

### 4. Write it to the SPI flash

With the box running (the card can stay in; it is not used for this):

```
R=agl/firmware/recomputer-rk3588/u-boot-godwit-spi-region.bin
ssh $BOX 'cat > /tmp/region.bin' < $R
sha256sum $R; ssh $BOX 'sha256sum /tmp/region.bin'          # must match
ssh $BOX 'dd if=/tmp/region.bin of=/dev/mtdblock0 bs=4096 seek=2048 conv=fsync,notrunc && sync && echo 3 > /proc/sys/vm/drop_caches'
```

`seek=2048` in 4 KB blocks is offset 0x800000. `/dev/mtdblock0` erases each
4 KB block before writing it; `/dev/mtd0ro` reads the chip back.

Check the whole chip against what it should now hold, the backup with only
that area replaced:

```
cp agl/firmware/recomputer-rk3588/spi-backup.bin /tmp/expected.bin
dd if=$R of=/tmp/expected.bin bs=4096 seek=2048 conv=notrunc
ssh $BOX 'cat /dev/mtd0ro' | cmp - /tmp/expected.bin && echo FLASH-VERIFIED
```

Then take the microSD card out, power the box off and on, and check the log
says `Trying to boot from MTD2`.

### If it goes wrong

- **The box doesn't start after the flash write.** The SPL is untouched, so
  put the microSD card from step 3 back in: the box starts from the card.
  Then write the factory area back (next item), or fix and write again.
- **Going back to Seeed's U-Boot.** Write the same area from the backup:
  ```
  dd if=agl/firmware/recomputer-rk3588/spi-backup.bin of=/tmp/factory-region.bin bs=4096 skip=2048 count=$(( $(stat -c %s $R) / 4096 ))
  ssh $BOX 'cat > /tmp/region.bin' < /tmp/factory-region.bin
  ssh $BOX 'dd if=/tmp/region.bin of=/dev/mtdblock0 bs=4096 seek=2048 conv=fsync,notrunc && sync'
  ssh $BOX 'cat /dev/mtd0ro' | cmp - agl/firmware/recomputer-rk3588/spi-backup.bin && echo FACTORY-RESTORED
  ```
- **Nothing starts, even from a card.** Seeed's recovery mode (Maskrom, with
  the recovery button and the USB-C port) can rewrite the whole flash with
  Rockchip's tools. It was not needed here.

## The RK3576

Seeed's RK3576 U-Boot has neither the start-up USB-stick scan nor the extra
PCIe slots: its defconfig doesn't set `CONFIG_ROCKCHIP_USB_BOOT`, and its
device tree enables one PCIe controller, the NVMe's (the box's miniPCIe slot
is left to Linux, with or without this change). It does still have USB first
in the boot order (with `CONFIG_CMD_USB=y`, the boot menu runs `usb start`
before reaching the NVMe) and the same 1 s wait after the NVMe link.

`0001-godwit-boot-speed-rk3576.patch` therefore makes only those two changes,
plus the timestamps; there is no device tree change. Build it with
`--board recomputer-rk3576` and follow the same steps, with
`agl/firmware/recomputer-rk3576/` in place of the RK3588's folder. Its U-Boot
took about 3.2 s; expected after the change: under 1 s, about 2–2.5 s off its
11.7–13 s cold start. Not yet tested on the box.

## Where the sources come from

- Radxa U-Boot: <https://github.com/radxa/u-boot>, branch `next-dev-v2024.10`,
  commit `39cd993e5d6296635438e84f4576b3a9bf76f86e`.
- Seeed's reComputer patches in Armbian's build tree:
  <https://github.com/armbian/build>, commit
  `b5f8dae9587a1d5aa10656cd5d8a737e55014a25`, folder
  `patch/u-boot/legacy/u-boot-radxa-rk35xx/` (the root `*.patch` files,
  `board_recomputer-rk3588-devkit/`, `defconfig/recomputer-rk3588-devkit_defconfig`
  and `dt/rk3588-recomputer-rk3588-devkit.dts`).
- ARM Trusted Firmware (BL31 v1.48) and the DDR blob (v1.20): Rockchip's,
  reused from the box's own flash.
