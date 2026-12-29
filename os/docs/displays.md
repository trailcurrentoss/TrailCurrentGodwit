# Choosing a display

Godwit builds for three displays on five boards. You choose both when you set
up the build:

```sh
scripts/setup.sh --board <board> --display <display>
```

| `--display` | The screen | Size and touch |
|---|---|---|
| `hdmi` | Any landscape HDMI screen | Touch over the screen's USB cable |
| `dsi-7inch` | A 7" DSI panel that works like the **original** Raspberry Pi Touch Display. Tested with Elecrow's. | 800 x 480, capacitive touch over the ribbon |
| `dsi-10inch` | Waveshare [10.1-DSI-TOUCH-B](https://www.waveshare.com/wiki/10.1-DSI-TOUCH-B) | 720 x 1280, turned to landscape by Godwit, capacitive touch over the ribbon |

That is the only setting. The image then has the right screen driver settings,
the boot logo the right way up and the HMI in landscape, with no file to edit
after flashing.

**Other panels need their own support, even at the same size.** In particular
the Raspberry Pi Touch Display 2 (720 x 1280) and Waveshare's 10.1-DSI-TOUCH-**A**
do not work with these settings.

## What works today

Check your combination here before buying anything.

| Board | `hdmi` | `dsi-7inch` | `dsi-10inch` |
|---|---|---|---|
| Raspberry Pi 5 (`rpi5`) | Works | Picture works. **Touch did not respond** on the bench (8 Dec 2026); not solved yet. | Works |
| Raspberry Pi CM5 (`rpi-cm5`) | Builds, not yet tried | Picture works. Touch not checked; it uses the same driver as the Pi 5. | Builds, not yet tried |
| reComputer RK3576 (`recomputer-rk3576`) | Builds, not yet tried | Works | Works |
| reComputer RK3588 (`recomputer-rk3588`) | Builds, not yet tried | Works | Builds, not yet tried |
| Dragon Q6A (`dragon-q6a`) | Works | **Does not plug in.** See [Dragon Q6A](#dragon-q6a). | **Does not plug in.** See [Dragon Q6A](#dragon-q6a). |

"Works" means picture and touch were seen working on that board with that
screen. "Builds, not yet tried" means the image is made from the same drivers
as a combination that works, but nobody has run it on the hardware.

## What to buy

| Display | Parts |
|---|---|
| `hdmi` | An HDMI touch screen, an HDMI cable, a USB cable for touch, and the screen's own power supply. Choose one with touch: the HMI hides the mouse pointer and ignores the keyboard. |
| `dsi-7inch` | The panel, and a **15-pin to 22-pin** DSI cable if the panel has a 15-pin connector. The boards here all have the 22-pin one. |
| `dsi-10inch` | The panel (its box has a 22-pin cable), and two jumper wires for 5V and GND |

## Connecting the display

**Turn the power off before you touch a ribbon cable.** Lift the connector's
locking tab, push the ribbon in straight and all the way, and close the tab.

### HDMI

| Board | Port |
|---|---|
| Raspberry Pi 5, CM5 base board | The first HDMI port (HDMI0) |
| reComputer RK3576 | The HDMI output |
| reComputer RK3588 | An HDMI **output**. The box also has an HDMI input, which shows nothing. |
| Dragon Q6A | The HDMI port |

Plug the screen's USB touch cable into any USB port on the board.

### DSI panels: which connector

| Board | Connector | Which way round |
|---|---|---|
| Raspberry Pi 5 | **DSI1** (CAM/DISP 1), the one nearer the Ethernet port | As the panel maker's Pi 5 guide shows |
| CM5 base board | **CAM/DISP 0** | As the base board maker's guide shows |
| reComputer RK3576 | The DSI connector. The other ribbon connectors are camera inputs. | Contacts facing **away** from the black locking tab |
| reComputer RK3588 | The DSI connector. The other ribbon connectors are camera inputs. | Not recorded yet. If the panel stays dark, turn the power off and try the ribbon the other way round. |

On a Pi 5 or CM5 you can use the other DSI connector: see
[Settings you may need](#settings-you-may-need).

### DSI panels: power

| Panel | Power |
|---|---|
| 7", Elecrow | Through the ribbon. Nothing else to connect. |
| 7", others | Check the maker's page. The original Raspberry Pi Touch Display needs 5V and GND wires as well. |
| 10.1", Waveshare | **The ribbon does not power it.** Connect the panel's power header to 5V and GND on the board's 40-pin header: 5V on pin 2 or 4, GND on pin 6. It needs at least 0.92 A. |

**Raspberry Pi 5 powered with 12 V through the CAN FD HAT:** do not use that
supply with the 10.1" panel. The HAT's 5 V output could not run both, and the
Pi shut down while starting (8 Dec 2026). Power the Pi from a 5 V, 5 A USB-C
supply instead.

## Build and flash

Prepare the build computer once, as
[the OS guide](../README.md#prepare-the-build-machine-once) describes. Run
these from the `os/` folder.

**1. Set up the build** with your board and display. This makes the build
directory the first time:

```sh
scripts/setup.sh --board recomputer-rk3576 --display dsi-10inch
```

**2. Build.** `setup.sh` ends by printing these two commands with the right
folder for your board:

```sh
source agl/build-recomputer-rk3576/agl-init-build-env
bitbake godwit-image
cd ../..
```

| `--board` | Build directory | Image folder, inside it |
|---|---|---|
| `rpi5` | `agl/build-rpi5` | `tmp/deploy/images/raspberrypi5` |
| `rpi-cm5` | `agl/build-raspberrypi5` | `tmp/deploy/images/raspberrypi5` |
| `dragon-q6a` | `agl/build-dragon-q6a` | `tmp/deploy/images/dragon-q6a` |
| `recomputer-rk3576` | `agl/build-recomputer-rk3576` | `tmp/deploy/images/recomputer-rk3576` |
| `recomputer-rk3588` | `agl/build-recomputer-rk3588` | `tmp/deploy/images/recomputer-rk3588` |

The image is named after the board and the display:
`godwit-image-<board>-<display>.rootfs.wic.zst`, for example
`godwit-image-recomputer-rk3576-dsi-10inch.rootfs.wic.zst`.

**3. Flash it.** This erases the drive, including maps and settings. How
depends on the board:

| Board | Guide | Choosing the display's image |
|---|---|---|
| Raspberry Pi 5 | [Write the NVMe drive](../boards/rpi5/README.md#2-write-the-nvme-drive) | Copy the file with your display's name |
| Raspberry Pi CM5 | [Flash the NVMe drive](../boards/rpi-cm5/README.md#2-flash-the-nvme-drive) | `sudo boards/rpi-cm5/flash-cm5.sh --display <display>` |
| reComputer RK3576, RK3588 | [Write the drive](../boards/recomputer-rk/README.md#2-write-the-drive) | `sudo boards/recomputer-rk/flash-recomputer.sh --board <board> --display <display> --device /dev/sdX` |
| Dragon Q6A | [Flash](../boards/dragon-q6a/README.md#2-flash) | Stage the file with your display's name |

Without `--display`, the CM5 and reComputer scripts take the newest image of
any display. They show the file name and ask before writing.

### Building for another display

Run `setup.sh` again with the same board and the new display, then build:

```sh
scripts/setup.sh --board recomputer-rk3576 --display hdmi
source agl/build-recomputer-rk3576/agl-init-build-env
bitbake godwit-image
```

Only that one setting changes, and nearly everything already built is used
again. The images for the other displays stay where they are.

## Check it on the head unit

```sh
cat /usr/share/godwit/build-info            # the board and display the image was built for
grep . /sys/class/drm/card*-*/status        # the connected screens
```

You should see the TrailCurrent logo in landscape, then the HMI in landscape.
Then touch all four corners.

## Settings you may need

These go in the build directory's `conf/site.conf`. Build again after adding
one.

| You want | Add |
|---|---|
| The 10.1" panel mounted the other way up | `GODWIT_DISPLAY_ROTATION = "270"` |
| A Pi 5 panel on the other DSI connector (DSI0) | `RPI_DSI_PORT = "dsi0"` |
| A CM5 panel on CAM/DISP 1 | `RPI_DSI_PORT = "dsi1"` |

## Changing the display on a flashed unit

Flashing the other image is the simple way, but it erases maps and settings.
To keep them, make the same change by hand over SSH. The files are on the boot
partition, `/boot`.

**reComputer:** all three device trees are already there. In
`/boot/extlinux/extlinux.conf`, change the `fdt` line (on the RK3588 replace
both `rk3576`):

| Display | `fdt` line |
|---|---|
| `hdmi` | `fdt /rk3576-recomputer-rk3576-godwit.dtb` |
| `dsi-7inch` | `fdt /rk3576-recomputer-rk3576-godwit-dsi-7inch.dtb` |
| `dsi-10inch` | `fdt /rk3576-recomputer-rk3576-godwit-dsi-10inch.dtb` |

For the 10.1" panel also add `fbcon=rotate:1` to the end of the `append` line;
for the others take it out.

**Raspberry Pi:** in `/boot/config.txt`, have one of these lines, or neither
for HDMI. On a CM5 add `,dsi0` to the end of the line.

```
dtoverlay=vc4-kms-dsi-7inch
dtoverlay=vc4-kms-dsi-waveshare-panel-v2,10_1_inch_b,rotation=90
```

**The HMI's rotation** is in its own file, which only an image built for the
10.1" panel has. When moving to the 10.1" panel from another image, add it.
The system partition is read-only, so make it writable for the change:

```sh
mount -o remount,rw /
mkdir -p /usr/lib/systemd/system/godwit-hmi.service.d
printf '[Service]\nEnvironment=GODWIT_ROTATION=90\n' \
    > /usr/lib/systemd/system/godwit-hmi.service.d/display-rotation.conf
mount -o remount,ro /
```

It does no harm on the other screens: the HMI only makes a quarter turn on a
portrait screen. Restart the unit when you are done.

## If the screen stays dark

| What you see | What to do |
|---|---|
| Nothing at all, on a reComputer or a Dragon Q6A, with an image built for a DSI panel | The panel must be connected. These boards wait for it, and **HDMI stays dark too** until it is found. For an HDMI screen, use the `hdmi` image. |
| No backlight on the 10.1" panel | Check its 5V and GND wires first, then the ribbon |
| Backlight on, but no picture | Turn the power off and check the ribbon: right connector, right way round, pushed in fully, tab closed. On the RK3576 a ribbon put in backwards looks exactly like this. |
| The panel is dark, and the image is for the other DSI panel | The two panels need different images. `cat /usr/share/godwit/build-info` shows which one this is. |
| The picture is upside down | `GODWIT_DISPLAY_ROTATION = "270"`, above |
| HDMI screen says "No Signal" | Check the cable is in an HDMI **output**, then `journalctl -u godwit-hmi -b` |
| Picture is fine, touch does nothing | HDMI: connect the screen's USB cable. DSI: `cat /proc/bus/input/devices` should list `ft5x06` (7") or `Goodix` (10.1"). On a Pi with the 7" panel this is a known problem, see [What works today](#what-works-today). |

To see what the panel's drivers reported:

```sh
journalctl -k | grep -iE 'dsi|panel|waveshare|goodix|ft5x06|tc358762'
```

An error `-121` there means the panel did not answer: no power, or a ribbon
problem.

## Dragon Q6A

**Use HDMI on the Dragon Q6A.** Its display connector is not the 22-pin kind
these panels use. It has 39 contacts, 0.3 mm apart, for Radxa's own displays,
and it has no 5 V. The ribbons do not fit, and there is no adapter to buy that
we know of.

The signals the panels need are all there, so an adapter board could work. From
Radxa's [schematic V1.21](https://dl.radxa.com/dragon/q6a/hw/radxa_dragon_q6a_schematic_v1.21.pdf),
page 29, connector J10:

| J10 pins | Signal | For |
|---|---|---|
| 7, 8 | DSI lane 0, minus and plus | Both panels |
| 10, 11 | DSI lane 1, minus and plus | The 10.1" panel, which runs on two lanes |
| 13, 14 | DSI clock, minus and plus | Both panels |
| 26, 27 | I2C data and clock, 3.3 V | Power, backlight and touch on both panels |
| 1, 30, 31 | 3.3 V, switched by GPIO 38 | Both panels |
| 34, 35, 38, 39 | Backlight supply for Radxa's displays | **Leave unconnected.** It is a higher voltage made for a bare backlight. |
| 6, 9, 12, 15, 18, 21, 22, 28, 29, 32, 33 | GND | Both panels |

The panel's 5 V would come from the 40-pin header.

The software side is prepared: `--display dsi-7inch` and `--display dsi-10inch`
build an image with the panel's drivers and a device tree for that connector.
Nobody has run either on a panel. `setup.sh` prints a reminder of this when you
choose one.

## How it works

`setup.sh --display` writes `GODWIT_DISPLAY` to the build directory's
`conf/auto.conf`. Everything else follows from it:

| Part | Where |
|---|---|
| The list of displays, the rotation, and the `display-<name>` override that recipes and settings can use | `meta-godwit/conf/layer.conf` |
| The HMI's rotation, and `/usr/share/godwit/build-info` | `meta-godwit/recipes-godwit/godwit-display` |
| The image's name | `meta-godwit/recipes-images/images/godwit-image.bb` |
| Raspberry Pi 5 and CM5: the panel's `dtoverlay` line in `config.txt` | `boards/rpi-cm5/meta-rpi-cm5/conf/layer.conf` |
| reComputers: a device tree per display, and `extlinux.conf` naming one | `boards/recomputer-rk/meta-recomputer-rk`: the kernel recipe and `classes/recomputer-rk-boot.bbclass` |
| Dragon Q6A: a device tree per display, one of which goes on the boot partition | `boards/dragon-q6a/meta-dragon-q6a`: the kernel recipe, `conf/machine/dragon-q6a.conf` and `files/wic/dragon-q6a.wks.in` |

To add a display, add its name to `GODWIT_DISPLAYS` in `layer.conf` and to
`DISPLAYS` in `scripts/setup.sh`, then give each board's layer its settings for
it.
