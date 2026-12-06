# Boot time

How long each board takes from power-on to the HMI's first screen, where
that time goes, and what is still to find out. The figures are bench
measurements. Add a row whenever a board is measured again.

## Results so far

| Board | Power-on to the first screen | Measured | What was on the drive |
|---|---|---|---|
| Seeed reComputer RK3576 | 16-17 s, by stopwatch | 3 Dec 2026 | Map only (no search or routing data), sample photos |
| Seeed reComputer RK3576, with the SELinux reload fix | 13 s, by stopwatch | 3 Dec 2026 | The same |
| Seeed reComputer RK3576, also with the notice shown before Nav loads | 11.69 s, by stopwatch from plugging in the power (cold start) | 3 Dec 2026 | The same |
| Seeed reComputer RK3576, with the SELinux reload fix and the language model | 13 s, by stopwatch from a cold power-on | 5 Dec 2026 | Map only, demo media, Qwen3 1.7B |
| Seeed reComputer RK3588, with the SELinux reload fix and the update stamps | 9 s, by stopwatch from a restart | 5 Dec 2026 | Map, routing, demo media, Qwen3 1.7B |
| Seeed reComputer RK3588, the same | 22.7 s, by stopwatch from a cold power-on | 5 Dec 2026 | The same |
| Seeed reComputer RK3588, the same, Seeed's U-Boot | 20 s, by stopwatch from a cold power-on | 6 Dec 2026 | The same |
| Seeed reComputer RK3588, with Godwit's U-Boot in the SPI flash | **8.5 s**, by stopwatch from a cold power-on | 6 Dec 2026 | The same |
| Seeed reComputer RK3576, Godwit's U-Boot from a microSD card | 12.24 s and 10.47 s, by stopwatch from a cold power-on | 6 Dec 2026 | Map only, demo media, Qwen3 1.7B |
| Seeed reComputer RK3576, with Godwit's U-Boot in the SPI flash | **10.44 s**, by stopwatch from a cold power-on | 6 Dec 2026 | The same |
| Raspberry Pi 5 | About 28 s, by stopwatch | Earlier tests, date not recorded | The bench unit has the full North America bundle (map, search, routing) |
| Radxa Dragon Q6A | About 28 s, by stopwatch | Earlier tests, date not recorded | The bench unit has the full North America bundle (map, search, routing) |

The first screen is the acceptance (notice) screen the HMI shows at start-up.

## Where the time goes on the RK3576

Rockchip's kernel clock starts counting at power-on, so the kernel log's
timestamps include the time spent in the firmware.

| Stage | Done at | Took |
|---|---|---|
| Seeed's firmware sets up the memory, runs U-Boot and starts Linux (no boot menu) | 3.2 s | 3.2 s |
| The kernel starts Godwit's first process (`godwit-preinit`) | 3.3 s | 0.15 s |
| System services start, up to the HMI | 7.8 s | 4.5 s |
| The HMI draws its first frame, the acceptance screen | 9.6 s | 1.8 s |
| (Stopwatch: the acceptance screen seen) | 16-17 s | 6-7 s not in any log |

`systemd-analyze` reported 1.7 s for the kernel and 7.8 s for system
services. The longest single service was `systemd-tmpfiles-setup` at 2.9 s,
which the HMI waits for.

### Measured on 3 Dec 2026 with frame timing and debug logging

One boot ran with `QSG_RENDER_TIMING=1` (Qt logs every frame) and
`SYSTEMD_LOG_LEVEL=debug`, both set for that boot only with
`systemd.setenv=` on the kernel command line:

- **The HMI's first frame is at 9.6 s** on the kernel's clock, 1.5 s after
  the HMI starts. It then draws continuously (the notice's pulse), with no
  pause longer than 0.4 s, so the acceptance screen is up at about 10 s.
- After a warm restart of the HMI alone, its first frame comes 0.8 s after
  it starts.
- **`systemd-tmpfiles-setup` finishes its own work at 5.2 s, but systemd
  only marks it done at 7.65 s.** The 2.5 s in between are not in its debug
  log. Its last step was setting the access list on the journal file in
  `/var/log/journal`. Run again by hand on a running box, the whole service
  takes 0.05 s. The HMI starts right after it, so this wait delays the
  screen directly.
- **The stopwatch reads 6-7 s more than the logs.** The kernel's clock reads
  3.2 s when Linux starts, so it counts some firmware time, but not
  everything from power-on: the boot ROM and memory setup before that clock
  starts, and the power supply itself, are not in any log. How the stopwatch
  was started (power plugged in, or a restart) matters here.

### Fixed: a systemd reload on every boot (3 Dec 2026)

The 2.5 s wait was not `systemd-tmpfiles-setup` itself. AGL's
`systemd-selinux-relabel.service` labels a few files systemd generates in
`/etc`, then runs `systemctl disable` on itself, which makes systemd reload
every unit ("Reloading finished in 1903 ms"). Nothing else can start or
finish while that runs. It is meant to happen once, on the first boot, but
with a read-only root and `/etc` rebuilt in memory the disable never sticks,
so it happened on every boot.

`godwit-image.bb` (`godwit_readonly_root`) now adds an override that keeps
the labelling and drops the disable, on every board with `godwit-storage`.
Tested on the RK3576 before the image change:

| On the kernel's clock | Before | After |
|---|---|---|
| systemd reload | 1.9 s | none |
| `systemd-tmpfiles-setup` finished | 7.65 s | 4.91 s |
| HMI started | 7.8 s | 4.95 s |
| HMI has the graphics chip | 9.8 s | 7.1 s |
| `systemd-analyze` userspace | 7.8 s | 4.6 s |

The Pi 5 and the Dragon Q6A boot the same read-only way, so they should
gain the same 2-3 s. Check with `journalctl -b | grep "Reloading finished"`
on their current images: a line there means they have it too.

### Cold start, 3 Dec 2026: 11.69 s

The HMI now shows the safety notice first and loads the screen behind it
(Nav and its map engine) in the background (`HeadUnit.qml`). A cold start,
timed from plugging in the power to the notice appearing, took 11.69 s.
The box's own log for that boot:

| On the kernel's clock | |
|---|---|
| Linux starts | 3.20 s |
| HMI starts | 5.22 s |
| HMI's own code running | 5.81 s |
| Map engine starts, behind the notice | 7.32 s |

Frame timing was off for this boot, so the notice's first frame isn't
logged. From the earlier timed boots it comes about 1.5 s after the HMI
starts, so near 6.7 s. That leaves about 5 s of the stopwatch reading
before the kernel's clock starts counting: the power supply, the boot ROM
and the start of Seeed's firmware.

### With the language model, 4 Dec 2026

The voice assistant's language model (Qwen3 1.7B on the NPU) now starts at
boot too. It starts after the HMI and loads in the background, so the
acceptance screen doesn't wait for it:

| On the kernel's clock | |
|---|---|
| HMI starts | 5.34 s |
| Language model service starts | 5.78 s |
| Model loaded on the NPU and ready | 11.40 s |

`systemd-analyze`: 1.7 s kernel + 4.6 s userspace, the same as before the
model was added.

## The RK3588, 5 Dec 2026

The RK3588's image predated the reload fix above, and the box was booting
slower than the RK3576. Its log showed the reload and a second cause.

### Fixed: the linker cache and journal catalog rebuilt on every boot

systemd runs `ldconfig.service` and `systemd-journal-catalog-update.service`
when `/etc` or `/var` is older than `/usr`, which it reads from
`/etc/.updated` and `/var/.updated` (`ConditionNeedsUpdate`). The image
shipped neither file, so with `/etc` and `/var` rebuilt in memory every boot
looked like the first after an update. Both ran for about 2.7 s, at the same
moment as the reload and the HMI's start, and their output was thrown away at
power-off. The image's own linker cache lists the same 350 libraries as the
one rebuilt at boot, so nothing depended on the rebuild.

`godwit-image.bb` (`godwit_readonly_root`) now writes both files, stamped
with `/usr`'s time as `systemd-update-done` would. `godwit-deploy` runs
`ldconfig` on the partition after installing, so a library a deployed
package adds still reaches the cache.

### Before and after, both fixes applied live

| | Before | After |
|---|---|---|
| systemd reload | 1.9 s | none |
| `ldconfig`, journal catalog | 2.7 s each, every boot | skipped |
| HMI started (kernel's clock) | 7.33 s | 4.40 s |
| Wake word listening (kernel's clock) | 8.35 s | 5.57 s |
| `systemd-analyze` | 1.6 s kernel + 6.5 s userspace | 1.4 s kernel + 4.1 s userspace |
| Power-on to the notice, by stopwatch | not timed | 9 s |

Linux starts when the kernel's clock reads 2.87 s, against the RK3576's
3.2 s. The language model is ready on the NPU at 9.0 s, behind the notice.
The other boards boot the same read-only way, so the update stamps should
help them too: `journalctl -b | grep "Rebuild Dynamic Linker"` shows whether
a board runs the rebuild.

On the RK3576 the two rebuilds were short (0.4 s and 0.1 s) and finished
about when the HMI started, so the stamps (applied live on 5 Dec 2026) should
gain it only a fraction of a second. Its drive's linker cache was also
missing `librkllmrt.so`, which an earlier `godwit-deploy` had added: only the
rebuild at every boot had been listing it. The new `godwit-deploy` and the
stamps fixed both. Not timed since.

### Cold start against a restart

Timed right after the 9 s restart, from a cold power-on:

| On the kernel's clock | Restart (9 s by stopwatch) | Cold power-on (22.7 s by stopwatch) |
|---|---|---|
| Linux starts | 2.87 s | 2.98 s |
| Screen up (DSI) | about 3.1 s | 3.06 s |
| HMI started | 4.40 s | 4.52 s |
| Wake word listening | 5.57 s | 5.73 s |

Everything the logs see is the same. By stopwatch the screen came on, showing
the kernel's boot text, at about 15 s, and the notice at 22.7 s. So a cold
start spends **about 12 s before the kernel's clock starts**, against about
5 s on the RK3576 (11.69 s cold, 3 Dec 2026). A restart skips most of it.
Where those 12 s go (the power-on circuit, the boot ROM or memory training) no
log on the box can show; the debug serial console can.

This was found on 6 Dec 2026 (next section): the time was U-Boot's, and the
6 Dec boot log shows the kernel's clock does count it. Why the 5 Dec cold
start showed Linux starting at 2.98 s on that clock is not known.

The same cold start also logged:

- `rtc-pcf8563 6-0051: hctosys: unable to read the hardware clock`: the clock
  starts at the image's build date until the network sets it.
- `FAT-fs (nvme0n1p1): Volume was not properly unmounted`: the boot partition
  was marked dirty at the previous power-off.

## The RK3588's firmware, 6 Dec 2026: 20 s to 8.5 s

The 12 s were U-Boot's. With the kernel option `CONFIG_PSTORE_BOOT_LOG` the
box shows U-Boot's own console log after every boot, with no serial cable
(`/sys/fs/pstore/boot-log-ramoops-0`). On a cold power-on with Seeed's
U-Boot, Linux started at 12.6 s on the kernel's clock, and the log showed
why:

- Seeed's U-Boot looks for a USB stick to boot from at every start
  (`CONFIG_ROCKCHIP_USB_BOOT`), bringing up all six USB host controllers.
- It trains all four PCIe links, the NVMe's and three it never uses (the two
  Ethernet chips and the second M.2 socket): 0.7 s for each empty slot, and a
  flat 1 s sleep after each link that comes up. About 4.4 s in all.
- Its boot order puts USB before the NVMe.
- It does not set up the HDMI ports at all.

Godwit's U-Boot is Seeed's, rebuilt from the same sources with those three
things changed in U-Boot only (Linux still brings up every port and slot).
Tested first from a microSD card, then written to the SPI flash:

| | Seeed's U-Boot | Godwit's U-Boot, microSD test | Godwit's U-Boot, SPI flash |
|---|---|---|---|
| Boot ROM, memory training, SPL | 0.9 s | 1.3 s | 0.9 s |
| U-Boot, start to "Starting kernel" | about 12.5 s | 0.70 s | 0.75 s |
| HMI started, kernel's clock | about 17 s | 4.2 s | 4.4 s |
| Power-on to the notice, by stopwatch | 20 s | 12 s | **8.5 s** |

How it was found, the changes, and step-by-step instructions to build, test
and write it are in
[boards/recomputer-rk/u-boot/README.md](../boards/recomputer-rk/u-boot/README.md).

**The kernel's clock on these boxes** starts near zero when U-Boot starts
(U-Boot's own timestamps begin at 0.08 s, and the kernel's log carries on from
U-Boot's last one). So it counts U-Boot's time, but not the boot ROM, memory
training or SPL before it, about 0.9 s.

### The RK3576, 6 Dec 2026

Seeed's RK3576 U-Boot (built 16 Apr 2026 from Radxa commit `8e7d806e`) doesn't
have the USB-stick scan or the extra PCIe slots, but it does scan USB before
the NVMe and sleeps 1 s after the NVMe link. Godwit's RK3576 build changes
just those two things (plus timestamps and the boot log), on the same June
sources as the RK3588's, which also bring in Seeed's two later device-tree
fixes for the RK3576 (the recovery-key threshold and the SD slot).

| | Seeed's U-Boot | Godwit's U-Boot, microSD test | Godwit's U-Boot, SPI flash |
|---|---|---|---|
| Linux starts, kernel's clock | 3.36 s (cold), 3.64 s (restart) | 1.78 s (twice) | 1.75 s |
| HMI started, journal's clock | 5.40 s | 5.46 s | 5.40 s |
| Power-on to the notice, by stopwatch | 11.7-13 s | 12.24 s, 10.47 s | **10.44 s** |

Written to the SPI flash on 6 Dec 2026 after the microSD test, the same way
as the RK3588 (only the U-Boot area at 0x800000; the rest of the chip checked
byte-identical to the factory backup).

The two stopwatch readings of the same boot (identical on the kernel's clock)
differ by 1.8 s, so single hand-timed runs are only good to about ±1 s.
Every device came up as before (NVMe, both Ethernet ports, Wi-Fi, USB, the
webcam), with no failed services, and the display shows no `POST_BUF_EMPTY`
errors on the RK3576. The HMI's start time doesn't move on the journal's
clock, which starts with the kernel's timekeeping; the saving is all before
Linux.

Seeed's RK3576 U-Boot doesn't copy its log to the boot-log area
(`CONFIG_PSTORE` is off in its defconfig), and with it on, the box's April
DDR blob still doesn't tell U-Boot where that area is, so the RK3576 shows
no U-Boot log in `/sys/fs/pstore`. The kernel's clock is the measure there.

Still unexplained on the RK3576: on its kernel clock the HMI starts at about
5.5 s and draws its first frame about 1.5 s later, but the stopwatch reads
10.5-12 s, so several seconds pass before U-Boot (power-up, boot ROM, memory
training, SPL) or before the screen shows the first frame. The debug serial
console would show the SPL's own timing.

## Before Linux starts: each board's firmware

Every board runs its maker's firmware first. The firmware wakes the chip,
sets up the memory, finds the drive, and hands over to Linux. It differs a
lot between boards, and it is part of every stopwatch reading. Godwit now
replaces U-Boot on the RK3588 (above); the other boards still run their
maker's firmware unchanged.

| | Radxa Dragon Q6A | Raspberry Pi 5 and CM5 | Seeed reComputer RK3576 and RK3588 |
|---|---|---|---|
| Where the firmware lives | SPI flash chip on the board | EEPROM chip on the board | SPI flash chip in the box |
| What runs, in order | Qualcomm's boot ROM, Qualcomm's early loaders (they set up the memory), then **UEFI**, then **systemd-boot** from the drive | The boot ROM, then the **EEPROM bootloader**, which loads Linux itself | Rockchip's boot ROM, a memory set-up step, ARM Trusted Firmware, then **U-Boot** |
| How it finds the drive | UEFI starts its own drivers for every kind of storage and USB, looks for a bootable drive, and starts systemd-boot from it. systemd-boot then loads Linux. | The bootloader tries each place in its boot order. A Pi 5 tries the microSD card before NVMe by default (`0xf461`), so with no card it checks the empty slot first. | U-Boot reads a short text file (`extlinux.conf`) from the NVMe drive and loads Linux. Seeed's firmware tries the microSD card first, so the card stays out. |
| Boot menu | systemd-boot, set to wait 0 s; press a key to see it | None | None; `extlinux.conf` waits 0 s |
| Measured so far | Not yet | Not yet | Linux starts when the kernel's clock reads 3.2 s (RK3576). RK3588: 12.6 s with Seeed's U-Boot, 0.75 s with Godwit's. That clock starts with U-Boot; about 0.9 s of boot ROM, memory training and SPL come before it |

In plain terms:

- **UEFI (Dragon Q6A)** works like a PC's firmware. It's general-purpose: it
  sets up most of the hardware itself so it can boot from almost anything,
  then hands over to a second bootloader, systemd-boot, which loads Linux.
  Two loaders and a full hardware set-up make it the most work of the three.
- **The EEPROM bootloader (Pi 5 and CM5)** is Raspberry Pi's own small
  firmware. It loads Linux straight from the drive, with no second
  bootloader in between (Godwit turns AGL's U-Boot off on these boards).
  What can cost it time is the boot order: each place it tries and finds
  empty adds a delay before it gets to the NVMe drive.
- **U-Boot (Seeed's Rockchip boxes)** is a small loader. It reads one short
  file from the drive and starts Linux, with no menu and no second
  bootloader. Seeed's build also scans USB and trains every PCIe link first,
  which cost the RK3588 about 12 s; Godwit's build skips that in U-Boot.

**What the logs can and can't show.** On the reComputers the kernel's clock
starts with U-Boot, so it counts U-Boot's time. It misses the power supply
settling, the boot ROM, memory training and the SPL (about 0.9 s). That is
part of why the stopwatch reads more than the logs. U-Boot's own log, with
those earlier stages, is in `/sys/fs/pstore/boot-log-ramoops-0` (kernel
option `CONFIG_PSTORE_BOOT_LOG`). On the Pi 5 and the Q6A it is not yet
known whether their kernel clocks count the firmware time at all, so their
firmware can only be timed by stopwatch until that is checked.

**How to time the firmware on any board:** start the stopwatch at power-on
and stop it at the first kernel message on the serial console (or the first
text on the screen). Do it for a cold power-on and for a restart: a cold
start may include memory training that a restart skips.

## Other likely reasons the RK3576 is faster (not yet checked)

- **Search starting at the same time as the HMI.** The search service
  (`photon.service`, a Java program) only starts when search data is
  installed. On the RK3576 it never ran. On the Pi 5 and the Q6A, with the
  full North America bundle, it starts alongside the HMI and loads a 95 GB
  index, so it may be competing with the HMI for the processor and the drive.
- **The SELinux reload** (fixed above) was costing every board with the
  read-only layout about 2 s. Their earlier stopwatch readings include it.

None of the boards has been timed with the same data on its drive yet.

## Carried to the Raspberry Pi boards (4 Dec 2026, not yet timed)

- The SELinux reload fix and the notice shown before Nav loads are shared
  (`godwit-image.bb`, the HMI), so every board gets them in its next build.
- The `cm5-godwit` feature (CM5 and Pi 5 DSI) now boots the kernel `quiet`.
  The Pi images were writing the whole kernel boot log to the 115200-baud
  serial console; the RK3576 and the Q6A already boot `quiet`.
- `config.txt`: `disable_splash=1` (no rainbow splash) and `boot_delay=0`.
- Still to try, by stopwatch: a `BOOT_ORDER` with NVMe first. It is stored in
  each Pi's EEPROM, not in the image.

## Next steps

- Time each board's firmware by stopwatch (power-on to the first kernel
  message), cold and on a restart.
- Measure the Pi 5 and the Q6A the same way:
  `systemd-analyze`, `systemd-analyze critical-chain godwit-hmi.service`,
  `systemd-analyze blame`, and the kernel log's timestamps
  (`journalctl -b -o short-monotonic`). Note whether their kernel clock
  includes the firmware time, as the RK3576's does.
- On a board with search installed, boot once with `photon.service`
  stopped from starting, and compare.
- RK3576: find the several seconds the logs don't show (before U-Boot, or
  before the first frame reaches the screen): time the backlight coming on,
  or capture one boot on the debug serial console for the SPL's timing.
- Time the RK3576 cold again now it has the update stamps.
- Time the RK3576 again with the same data as the others, if a larger drive
  is fitted.
