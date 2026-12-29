# Godwit on a Raspberry Pi 5

How to build the Godwit image for a Raspberry Pi 5 that boots from an NVMe
drive, and write it to the drive. The build also sets up a Waveshare
[2-CH CAN FD HAT](https://www.waveshare.com/wiki/2-CH_CAN_FD_HAT) for two CAN
buses and a Creative Sound Blaster Play! 3 USB adapter for sound and the
microphone. Run every command on this page from the repository's `os/` folder.

The Pi 5 has the same chip as the CM5 and boots NVMe the same way, so this
board reuses the CM5's layer from [`../rpi-cm5`](../rpi-cm5/README.md): its
`cm5-nvme` (boot from NVMe) and `cm5-godwit` (the HMI on a Pi) features and its
display settings. Its own layer, `meta-rpi5`, adds the fan and USB power
settings, the CAN FD HAT and the sound adapter. Both boards build for the same
Yocto machine, `raspberrypi5`, so this one has its own build directory,
`agl/build-rpi5`.

## What you need

- A Raspberry Pi 5 with an NVMe drive on an M.2 HAT, and its power supply
- A display: HDMI, a 7" DSI panel or Waveshare's 10.1-DSI-TOUCH-B. See
  [Choosing a display](../../docs/displays.md) for what works on the Pi 5, the
  parts and the wiring.
- The Waveshare 2-CH CAN FD HAT (optional), set up as below
- A Creative Sound Blaster Play! 3 USB audio adapter (optional), for the
  speakers and the cabin microphone, connected as below
- One way to write the NVMe drive: a microSD card or USB stick with Raspberry
  Pi OS on it, or a USB NVMe enclosure (see step 2)
- The build machine prepared as described in
  [Prepare the build machine](../../README.md#prepare-the-build-machine-once)

## Connecting the 10.1" panel

The other displays are in
[Connecting the display](../../docs/displays.md#connecting-the-display).

| Connection | Where |
|---|---|
| Video, touch and backlight control | The 22-pin "reverse direction" FFC that comes with the panel, from the panel's DSI port to the Pi's **DSI1** connector (the one nearer the Ethernet port) |
| Power | The panel's power header to a **5V** pin (2 or 4) and a **GND** pin (6) on the Pi's 40-pin header. The FFC does not power the panel. It needs at least 0.92 A. |

Without the power wires the panel stays completely dark: its backlight and
touch controllers do not answer, and the kernel log shows
`failed to enable backlight: -121`.

Do not run the Pi on 12 V through the CAN FD HAT with this panel: the HAT's 5 V
could not run both, and the Pi shut down while starting (8 Dec 2026). Use a
5 V, 5 A USB-C supply.

## The CAN FD HAT

The HAT has two MCP2518FD CAN FD controllers on SPI. Leave it in its default
**mode A** (the four 0R resistors on the front in the "A" position):

Settings calls each port by the name printed beside its terminal on the HAT,
so the screen matches the wiring:

| HAT terminal and Settings name | Controller | Interrupt |
|---|---|---|
| CAN_0 | SPI0, CE0 | GPIO 25 |
| CAN_1 | SPI1, CE0 | GPIO 24 |

- Set the logic-voltage jumper to **3.3V**.
- Fit the 120 Ω termination jumper on a channel only if the Pi is at one end
  of that bus.
- The HAT sits on the 40-pin header, which the panel's 5V and GND wires use
  too. Keep those connected when fitting it, for example through a stacking
  header.

Each port is set up in the HMI under **Settings › CAN Buses**: what it is
connected to (vehicle bus, TrailCurrent bus or not used), classic CAN or CAN
FD, the bit rate, the CAN FD data rate, and listen-only. A change applies
straight away. The defaults are:

| Port | Connected to | Protocol | Rates | Listen only |
|---|---|---|---|---|
| CAN_0 | TrailCurrent bus | Classic CAN | 500 kbit/s | Off |
| CAN_1 | Vehicle bus | CAN FD | 500 kbit/s, 2 Mbit/s data | On |

The TrailCurrent modules' ESP32 controllers are classic CAN only, so keep the
TrailCurrent bus on classic CAN: a classic controller treats any CAN FD frame
on the wire as an error.

Wire CAN_0's H and L to the TrailCurrent harness's CAN H and L. Fit its
termination jumper only if the head unit is at one end of the TrailCurrent
bus; Headwaters or a module usually is. Once its modules are heard, the
Lights, Energy, Water and Level apps and the camper thermostat in Climate
show them, and **Settings › TrailCurrent** lists the modules, sets up the
light buttons (label, icon, and the Torrent channel or Switchback relay each
one switches), names the doors and chooses which warn while driving. The head unit sends only the TrailCurrent commands that already
exist (light brightness, relay toggles, the thermostat setpoint), and none
while the port is listen-only.

### Is the rate right?

The **Status** row of each port says whether the rate it is set to matches
the bus, from the controller's own counters averaged over three seconds:

| Status | Meaning |
|---|---|
| Receiving · 180 frames/s | Frames decode: the rate is right |
| Receiving · 180 frames/s · errors | Most frames decode, some do not: often a CAN FD data rate or sample point that does not quite match |
| Errors · check the bit rate | There is traffic, but nothing decodes at this rate |
| No traffic | Nothing on the bus: the vehicle is off, or a wire is off |

**Detect Rates** finds the rates for you. It needs traffic on the bus, so have
the vehicle on. The port listens, in listen-only mode so nothing is ever sent,
for two seconds at each bit rate, then at each data rate, and offers the rates
that receive frames without errors; nothing changes until you choose **Use**.
If no bit rate decodes on its own (every frame on the bus switches to a faster
data rate), it tries every pair, which takes under a minute. A data rate can
only be checked if the bus carries frames that switch to it; if none do, the
result says so and the data rate is left as it is.

How it works: the HMI saves the choices to `/var/lib/godwit/can.conf` and asks
`godwit-can.path` to apply them (or to detect rates, through
`/run/godwit/can-detect`). `godwit-can-apply` then sets each interface
up with `ip link`, as root. It also runs at boot and whenever a CAN interface
appears or goes.

Which interface is on which terminal is worked out in one place.
`godwit-can-apply` reads the board's port map, `/usr/share/godwit/can-ports`
(`<port> <controller> <name>`: CAN_0 is SPI0, CAN_1 is SPI1), finds each
controller's interface, and publishes the result in `/run/godwit-can/ports`.
It sets the ports up from that file, and the HMI reads the same file for every
port name and interface it shows or uses, so they cannot disagree. The kernel's
names (`can0`, `can1`) follow the order the controllers start in, not the
terminals: if one controller does not start, its port reads "Not found" and the
kernel calls the other `can0`. The Status row in Settings shows the kernel
name for each port. AGL's own CAN network config is told to leave these interfaces
alone (`50-godwit-can.network`).

On the head unit, `candump can0` shows the traffic and
`ip -details -statistics link show can0` the bus state and error counters.
`journalctl -u godwit-can` shows what was applied.

## Sound and the microphone

The Pi 5 has no analogue audio of its own, only sound over HDMI, so the head
unit uses a Creative
[Sound Blaster Play! 3](https://us.creative.com/p/sound-blaster/sound-blaster-play-3)
in one of the USB ports for both directions. It is a standard USB audio
device (`041e:324d`), driven by the `snd-usb-audio` driver built into the
kernel, so there is nothing to install.

| Jack on the adapter | Connect to |
|---|---|
| Headphone (the 4-pole headset jack) | The vehicle amplifier's line input. Playback is up to 24-bit, 96 kHz. |
| Microphone (mono) | The cabin microphone. The jack powers an electret capsule; recording is 24-bit, 48 kHz. |

A headset's microphone on the 4-pole jack works too, but it and the
microphone jack share one input.

WirePlumber makes the adapter the default output and the default microphone
(`61-godwit-audio.conf`), so the HMI's audio and the voice assistant's
`godwit-mic` follow it with no further setup; `wpctl status` marks both with
a `*`. Volume is the HMI's per-role volumes, in software; the adapter's own
output level stays at full.

The microphone starts 15 dB below the adapter's maximum gain, at +15 dB of
its 0 to +30 dB range (`60-godwit-volume.conf` sets the starting level of
every microphone on every board). Whether that suits the cabin microphone
has to be checked by speaking to it: `godwit-wake --trace` prints the wake
word's score, `amixer -c <card> sget Mic` shows the gain, and
`amixer -c <card> sset Mic cap <step>` changes it live, 1 dB a step, until a
voice from the driver's seat is clear and does not clip. A level set this way
is lost at reboot; once the right one is known it belongs in this layer.

## 1. Build

```sh
scripts/setup.sh --board rpi5 --display dsi-10inch     # or hdmi, or dsi-7inch
source agl/build-rpi5/agl-init-build-env
bitbake godwit-image
```

The image lands in `agl/build-rpi5/tmp/deploy/images/raspberrypi5/`, named
`godwit-image-rpi5-<display>.rootfs.wic.zst`. Go back to `os/`
afterwards with `cd ../..`.

## 2. Write the NVMe drive

This erases everything on the drive, including the OS it runs now. Unlike the
CM5, a Pi 5 cannot expose its NVMe drive over USB (`rpiboot`), so write it
one of these two ways.

**From the Pi itself, booted from another card.** A Pi 5 boots from the SD
card before NVMe (the default boot order, `0xf461`), so a Raspberry Pi OS card
leaves the NVMe drive free to write.

1. Copy the image and its block map to the Pi while it runs from the card:

   ```sh
   IMG=agl/build-rpi5/tmp/deploy/images/raspberrypi5/godwit-image-rpi5-dsi-10inch.rootfs.wic   # your display
   scp -L $IMG.zst $IMG.bmap <user>@<pi-address>:
   ```

2. On the Pi, check the NVMe drive is `nvme0n1` and is not the running
   system (no mount points under it), then write it:

   ```sh
   lsblk -o NAME,SIZE,MODEL,MOUNTPOINTS
   sudo apt install bmap-tools
   sudo bmaptool copy godwit-image-rpi5-dsi-10inch.rootfs.wic.zst /dev/nvme0n1
   ```

3. Power off, take the card out, and power on.

**In a USB NVMe enclosure.** Take the drive out, put it in the enclosure on
the build machine, find it with `lsblk`, and write it with
`sudo bmaptool copy <image>.wic.zst /dev/sdX`.

## 3. First boot

- `godwit-preinit` divides the drive on first boot, as on the CM5: system,
  personal data and maps each get a partition.
- The HMI comes up in landscape. The 10.1" panel's native mode is 720x1280
  portrait, so an image built for it turns the HMI with `GODWIT_ROTATION=90`,
  set in the `godwit-hmi.service.d/display-rotation.conf` drop-in. Touch
  follows the rotation. If the picture is upside down for the way the panel is
  mounted, see [Settings you may need](../../docs/displays.md#settings-you-may-need).
- To change to another display, build and flash the image for it. See
  [Changing the display](../../docs/displays.md#changing-the-display-on-a-flashed-unit).
- `godwit-eeprom` (from `cm5-godwit`, see the [CM5 README](../rpi-cm5/README.md#what-meta-rpi-cm5-changes))
  brings the bootloader to the image's version and settings on the first
  boot, and the bootloader writes it at the next restart. After that the Pi
  goes from power to the HMI in about 13 s.
- Hey Peregrine answers questions the HMI's own phrases miss with a language
  model on the CPU, ready about 5 s after the HMI; see
  [the LLM's README](../../../llm/README.md#raspberry-pi-cpu-llamacpp).
- Logging in: `root` has no password (`agl-devel`). Use SSH once Ethernet has
  a DHCP address, or the serial console (GPIO 14/15, 115200 baud).
- Navigation needs a map bundle in `/data/maps`; see
  [../../docs/maps.md](../../docs/maps.md).

## What `meta-rpi5` changes

The display settings are in `../rpi-cm5/meta-rpi-cm5/conf/layer.conf`, shared
with the CM5; this layer only says that the Pi 5's panel is on DSI1. See
[How it works](../../docs/displays.md#how-it-works).

| Change | Why |
|---|---|
| `dtparam=cooling_fan=on` in `config.txt` | Turns on the Pi 5's fan connector |
| `usb_max_current_enable=1` in `config.txt` | Lets the USB ports draw 1.6 A, for the dials and the sound adapter. Needs a supply that really gives 5 A. |
| `wireless-regdb-static` in the image | The Wi-Fi regulatory database |
| Boot logo (shared by every board; the `cm5-godwit` feature sets it up on the Pi) | The TrailCurrent logo from the moment the screen is on until the HMI comes up, on the panel or HDMI: no rainbow square from the firmware, no boot text, no console cursor and no login prompt on the screen (`getty@tty1` is masked by `godwit-console`; the serial console still has one). The logo is in [`os/boot-logo`](../../boot-logo/). |
| `61-godwit-audio.conf` for WirePlumber | Keeps the Sound Blaster Play! 3 the default output and the default microphone whatever else is plugged in. AGL already ranks USB audio above the Pi's HDMI sound; this ranks the adapter above other USB audio too, so another USB microphone cannot take the assistant's ear. |

The `rpi-can-fd-hat` feature, in the same layer, adds the CAN FD HAT:

| Change | Why |
|---|---|
| `dtparam=spi=on`, `dtoverlay=spi1-3cs` and two `dtoverlay=mcp251xfd` lines in `config.txt`, with `spi1-3cs.dtbo` and `mcp251xfd.dtbo` installed | Waveshare's mode A wiring. meta-raspberrypi installs neither overlay. |
| `godwit-can`, `can-utils` and `iproute2` in the image | Settings › CAN Buses, and the tools to watch a bus. BusyBox's `ip` cannot set CAN bit timing. |

The panel, backlight and touch drivers (`panel-waveshare-dsi-v2`,
`waveshare-panel-regulator`, `goodix-ts`) are already in the image as modules.
`godwit-kms-config` (in `meta-godwit`) picks the DRM card with a connected
output. The DSI connector reports connected whenever its overlay is loaded,
panel or not, so a connected HDMI screen is preferred, and the panel is used
otherwise.

## Troubleshooting

| Symptom | Fix |
|---|---|
| No backlight at all | Check the 5V and GND wires to the header, then the FFC (type, orientation, both latches closed). `journalctl -k \| grep -iE 'waveshare\|goodix'` shows `-121` when the panel is unpowered. |
| Backlight on, no picture | `ls /sys/class/drm/` should list `card*-DSI-2`. If it does not, check that `cat /usr/share/godwit/build-info` names your panel; if not, build and flash the image for it. Then `journalctl -u godwit-hmi -b`. |
| Picture upside down | [Settings you may need](../../docs/displays.md#settings-you-may-need) |
| A CAN port shows "Not found" | `journalctl -k \| grep -i mcp251` should show both controllers. Check the HAT is seated, its jumper is on 3.3V and `config.txt` has the `mcp251xfd` lines. |
| A CAN port is up but sees no traffic | Check the bit rates match the bus, CAN_H to CAN_H and CAN_L to CAN_L, and that the bus is terminated at both ends. `ip -details -statistics link show can0` shows the error counters. |
| Touch lands in the wrong place | The HMI maps touch through its rotation, so check that `cat /usr/share/godwit/build-info` names your panel (if not, build and flash the image for it), and that only one touch device is listed in `/dev/input/by-path`. |
| No sound, or the assistant does not hear | `cat /proc/asound/cards` should list the Play! 3, and `wpctl status` should mark its output and its microphone as the defaults (`*`). If HDMI is the default instead, the WirePlumber rule did not match this adapter: compare `wpctl inspect <id> \| grep card.name` with `61-godwit-audio.conf`. |
| The microphone is heard through the speakers | The adapter's microphone monitoring is on; WirePlumber leaves it off when it sets the card up. `amixer -c <card> sset Mic mute` turns it off. |
