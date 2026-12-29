# Seeed reComputer RK3588 and RK3576

The reComputer RK3588 and reComputer RK3576 are small computers from Seeed
Studio. Each is a Rockchip board in a metal case with a fan. Godwit builds a
head unit image for both. They are extra boards: the Dragon Q6A, Raspberry Pi 5
and CM5 builds stay as they are.

Both boxes have an NPU, a part of the chip built for running AI models. Godwit
uses it for the voice assistant's language model (see
[The models](#the-models-on-these-boards)).

The two boxes share one board layer, `meta-recomputer-rk`. Each box has its own
`board.env` and build directory:

| Box | `--board` | Build directory |
|---|---|---|
| reComputer RK3588 | `recomputer-rk3588` | `agl/build-recomputer-rk3588` |
| reComputer RK3576 | `recomputer-rk3576` | `agl/build-recomputer-rk3576` |

## The boxes

These figures come from Seeed's product pages and documentation, checked on
3 December 2026. Sources are listed below the table.

| | reComputer RK3588 | reComputer RK3576 |
|---|---|---|
| Processor | Rockchip RK3588: 4 Cortex-A76 cores at up to 2.4 GHz and 4 Cortex-A55 cores at up to 1.8 GHz | Rockchip RK3576: 4 Cortex-A72 cores at up to 2.2 GHz and 4 Cortex-A53 cores at up to 2.0 GHz |
| Graphics | Arm Mali-G610 MC4 | Arm Mali-G52 MC3 |
| NPU | 6 TOPS (INT8) | 6 TOPS (INT8) |
| Memory (LPDDR5) | RK3588-30: 8 GB. RK3588-40: 16 GB. 32 GB to order. | RK3576-20: 4 GB. RK3576-30: 8 GB. RK3576-40: 16 GB. |
| Drive slots | M.2 Key M 2280 (PCIe 3.0, 4 lanes) and M.2 Key M 2242 (PCIe 2.1, 1 lane) | M.2 Key M 2280 (PCIe 2.1, 1 lane, about 500 MB/s). NVMe drives only; M.2 SATA drives do not work. |
| Ethernet | 2 × 2.5 Gb (PoE on one, with an extra module) | 2 × 1 Gb (PoE on one, with an extra module) |
| Wi-Fi and Bluetooth | Wi-Fi 6 and Bluetooth 5.4, built in | Wi-Fi 6 and Bluetooth 5.4, built in |
| USB | 4 × USB 3.0 Type-A, 1 × USB-C (OTG and DisplayPort) | 1 × USB 3.0 and 3 × USB 2.0 Type-A, 1 × USB-C (OTG and DisplayPort) |
| Screens | 2 × HDMI 2.1 out (and 1 × HDMI 2.0 in), 1 × MIPI DSI | 1 × HDMI 2.1 out, 1 × MIPI DSI |
| DSI connector | 22-pin, 4-lane | 22-pin, 4-lane, 0.5 mm pitch |
| Expansion | 40-pin header, miniPCIe slot, nano SIM slot | 40-pin header (I2C, UART, SPI, CAN, PWM), miniPCIe slot, nano SIM slot |
| Audio | ES8311 codec (in Seeed's device tree) | 3.5 mm headset jack with mic; ES8311 codec |
| Clock | PCF8563 real-time clock (in Seeed's device tree) | PCF8563 real-time clock, 2-pin battery header |
| Power in | 9-19 V DC. A 12 V 3 A adapter is in the box. | 9-19 V DC. A 12 V 3 A adapter is in the box. |
| Working temperature | 0-55 °C | 0-60 °C |
| Size | 122 × 92 × 54 mm | 122 × 92 × 54 mm |
| Cooling | Heatsink and fan | Heatsink and fan |
| As shipped | Armbian on a 32 GB microSD card | Armbian on a 32 GB microSD card |

Things to know:

- **Memory size.** Godwit was brought up on the 16 GB models, the RK3588-40
  and RK3576-40. The image is the same whatever the memory size.
- **Both NPUs are rated at 6 TOPS.** What the RK3588 adds is faster processor
  cores, 2.5 Gb Ethernet and a faster drive slot. In practice the RK3588's NPU
  has three cores to the RK3576's two, and the RK3588 has the wider memory
  bus, which matters more for a language model than the rating does. Neither
  NPU has memory of its own. Measured side by side in
  [llm/README.md](../../../llm/README.md#the-two-rockchip-npus).
- **No eMMC.** The RK3576-40 on the bench has no eMMC: the chip's eMMC
  controller starts, but no card answers it (checked 5 Dec 2026). Godwit
  boots from NVMe on both boxes.
- **Power.** 9-19 V is not a vehicle supply. A 12 V system reaches 14.4 V while
  charging and spikes much higher when the engine is cranked or a load drops
  off. In a vehicle, feed the box through a regulated supply that rides through
  those events.
- **Temperature.** 0 °C is the bottom of the rated range. A rig parked in the
  cold will be below it.

Sources (the two product pages are affiliate links: if you buy through them,
TrailCurrent earns a small commission, at no extra cost to you):

- [reComputer RK3588-40 product page](https://www.seeedstudio.com/reComputer-RK3588-40-p-6818.html?sensecap_affiliate=VV2uC3c&referring_service=link) (affiliate link)
- [reComputer RK3576-40 product page](https://www.seeedstudio.com/reComputer-RK3576-40-p-6954.html?sensecap_affiliate=VV2uC3c&referring_service=link) (affiliate link)
- [reComputer RK3588 overview](https://sensecraft.seeed.cc/ai-lab/en/tutorials/rk/edge-ai-computer/rk3588/recomputer-rk3588-overview)
  and [reComputer RK3576 overview](https://sensecraft.seeed.cc/ai-lab/en/tutorials/rk/edge-ai-computer/rk3576/recomputer-rk3576-overview) (Seeed's AI Lab documentation)
- [Using the reComputer RK3576's hardware interfaces](https://sensecraft.seeed.cc/ai-lab/en/tutorials/rk/edge-ai-computer/rk3576/interface-usage-guidelines/use-recomputer-rk3576-hardware-interfaces-and-fan-control)
- [Installing Armbian on an NVMe drive in the reComputer RK3576](https://sensecraft.seeed.cc/ai-lab/en/tutorials/rk/edge-ai-computer/rk3576/getting-start/flash-os/install-armbian-on-an-nvme-ssd-on-recomputer-rk3576)
- The codec and clock rows come from Seeed's device trees, copied into
  `meta-recomputer-rk/recipes-kernel/linux/files/seeed/`.

## What Godwit uses on each box

| | reComputer RK3588 | reComputer RK3576 |
|---|---|---|
| Screen | HDMI, a 7" DSI panel or Waveshare's 10.1" DSI panel. See [Choosing a display](../../docs/displays.md). | HDMI, a 7" DSI panel or Waveshare's 10.1" DSI panel. See [Choosing a display](../../docs/displays.md). |
| Graphics driver | panthor, with Mesa's panfrost driver | panfrost |
| Language models | Qwen3 1.7B for commands and Qwen3 4B for questions, on the NPU (all 3 cores); [chosen per build or box](#choosing-the-models-and-how-much-memory-to-buy) | Qwen3 1.7B on the NPU, both NPU cores |
| CAN bus | None yet. The 40-pin header has no CAN pins; a CAN HAT is planned. | Two CAN ports on the 40-pin header (pins 11/13 and 38/40), classic CAN only with this kernel. Each needs a 3.3 V CAN transceiver; [`EDA/rk3576-can-i2c-breakout`](../../../EDA/rk3576-can-i2c-breakout/) has both, plus I2C connectors for the GPS and IMU. |
| GPS (GNSS) | u-blox NEO-M9N on I2C3, header pins 3 and 5, as `/dev/gnss-i2c` | u-blox NEO-M9N on I2C3, header pins 3 and 5, as `/dev/gnss-i2c` |
| Wi-Fi and Bluetooth | AIC8800D80. Bluetooth is on serial port `ttyS6`. | AIC8800D80. Bluetooth is on serial port `ttyS4`. |
| Debug console | Header pins 8 (TX) and 10 (RX) at 1,500,000 baud, as `ttyFIQ0` | `ttyFIQ0` at 1,500,000 baud; the header pins are still to be confirmed |

## Setting one up

### What you need

- The reComputer, with Seeed's firmware as shipped. It starts the system from
  an NVMe drive.
- An M.2 2280 NVMe drive (not SATA) and a USB NVMe enclosure, to write the
  drive from the build computer.
- A 9-19 V DC supply. The 12 V adapter in the box is fine on the bench.
- A screen: HDMI, a 7" DSI panel or Waveshare's 10.1-DSI-TOUCH-B.
  [Choosing a display](../../docs/displays.md) has the parts and the wiring for
  each. Touch and the USB dials control the HMI, as on the other boards.
- An Ethernet cable to the network, for SSH.

### 1. Build the image

Prepare the build computer once, as [the OS guide](../../README.md) describes.
Then:

```sh
# or recomputer-rk3576, and hdmi, dsi-7inch or dsi-10inch
scripts/setup.sh --board recomputer-rk3588 --display dsi-7inch
source agl/build-recomputer-rk3588/agl-init-build-env
bitbake godwit-image
```

The image lands in
`agl/build-recomputer-rk3588/tmp/deploy/images/recomputer-rk3588/`, named
`godwit-image-recomputer-rk3588-<display>.rootfs.wic.zst`.

Without a language model the image still builds and works. The voice assistant
then understands only the phrases the HMI knows itself. To include the model,
make it first ([How a model file is made](#how-a-model-file-is-made)) and
add this line to the build directory's `conf/site.conf`:

```
GODWIT_RKLLM_MODEL_DIR = "/path/to/the/folder/with/the/rkllm/files"
```

On the RK3588 that folder needs two files by default, the command model and
the question model (`qwen3-1.7b-w8a8-rk3588.rkllm` and
`qwen3-4b-w8a8-rk3588.rkllm`), which suits a 16 GB box. For an 8 GB box, or
other models, see
[Choosing the models](#choosing-the-models-and-how-much-memory-to-buy).

### 2. Write the drive

Put the NVMe drive in the USB enclosure and plug it into the build computer.
List the USB drives to find it:

```sh
sudo boards/recomputer-rk/flash-recomputer.sh --check
```

Then write it. **Everything on the drive is erased.**

```sh
sudo boards/recomputer-rk/flash-recomputer.sh --board recomputer-rk3588 --display dsi-7inch --device /dev/sdX
```

The script shows the drive and the image file and asks before it writes. Check
the `Image:` line names the right board and display: an RK3588 image does not
start on an RK3576, and the other way round. Then eject the drive:

```sh
udisksctl power-off -b /dev/sdX
```

### 3. First start

1. Fit the drive in the reComputer's M.2 2280 slot.
2. **Take out the microSD card that came in the box.** Seeed's firmware starts
   from the microSD card first when one is in.
3. Connect the screen and Ethernet, then power on.

Seeed's firmware reads `extlinux/extlinux.conf` from the drive's first
partition and starts Godwit's kernel and device tree. On the first start,
`godwit-preinit` grows the system partition and adds the data and maps
partitions, as on the other boards. Then the HMI appears.

The HMI is built for touch and the dials. It hides the mouse pointer and does
not use a keyboard, so with only a mouse and keyboard it looks frozen. Work on
it over SSH instead.

**Replace U-Boot for a faster start (optional, recommended).** Seeed's
U-Boot scans USB and trains PCIe links before it starts Linux: about 12 s on
the RK3588, about 3.5 s on the RK3576. Godwit's rebuild of it brings the cold
start from 20 s to 8.5 s on the RK3588 and from 11.7-13 s to 10.4 s on the
RK3576. It goes in the box's SPI flash, not on the drive, so it is done once
per box: see [u-boot/README.md](u-boot/README.md).

### 4. Connect over SSH

Find the box's address in your router's list of connected devices. It is
called `TrailCurrentGodwit` until you change the Device Name in Settings. Then:

```sh
ssh root@<address>
```

### 5. Check the hardware

This list is checked on a running box. The status column shows what has been
confirmed so far.

| What | How to check | Status |
|---|---|---|
| The box starts Godwit from the NVMe drive | It reaches the HMI | Works on both (3 Dec 2026) |
| Graphics | `cat /sys/kernel/debug/dri/*/name` lists panthor (RK3588) or panfrost (RK3576), and the HMI draws smoothly | Works on both (RK3588 4 Dec 2026: panthor, with the HMI drawn through Mesa panfrost on the Mali-G610). |
| NPU driver | `cat /sys/kernel/debug/rknpu/version` shows 0.9.8 | Works on both |
| Language model | `curl 127.0.0.1:11434/` answers with `"runtime": "rkllm"`. A spoken request gets an answer in a few seconds, and `cat /sys/kernel/debug/rknpu/load` shows the NPU busy while the processor stays mostly idle. | Works on both. Spoken commands and spoken questions answered end to end on both boxes (5 Dec 2026). Speeds in [Bench tests](#bench-tests-5-december-2026). |
| Wake word and speech to text | Say "Hey Peregrine" and a request; `journalctl -u godwit-hmi` shows `godwit.wake: heard` and `godwit.dictation: heard` | Works on both (5 Dec 2026). The RK3588 with a USB mic (Jabra Speak 410, Logitech C920); the RK3576 through its own jack. See [Microphones](#microphones). |
| GPS | `i2cdetect -y 3` shows the receiver at 0x42, and `/dev/gnss-i2c` exists | Works on the RK3576: position on the map (29 Dec 2026). To check on the RK3588 |
| Audio | The ES8311 card appears in `wpctl status`; then a rule makes it the default speaker and mic | The ES8311 is the default speaker and mic on both (5 Dec 2026). A USB mic, when plugged in, becomes the default mic instead. The jack's mic level is still to be tuned (see [Not done yet](#not-done-yet)). |
| Bluetooth | `aic8800-bt.service` is running and `hci0` exists | To check |
| Clock | `/dev/rtc0` is the PCF8563 and keeps time with the power off | Not on the RK3588 tested: after a cold start the kernel logs `rtc-pcf8563 6-0051: hctosys: unable to read the hardware clock`, so the clock starts at the image's build date until the network sets it. Possibly no backup battery fitted. RK3576 to check. |
| CAN (RK3576) | Both ports show in Settings › CAN Buses with a transceiver fitted | CAN_0 works at 500 kbit/s with an SN65HVD230 transceiver (29 Dec 2026). CAN_1 starts, but has not been tried on a bus. |
| DSI screen and touch | `cat /sys/class/drm/card0-DSI-1/status` says `connected`, and `/proc/bus/input/devices` lists `generic ft5x06` | Works on both: picture at 800 × 480 and touch (RK3576 3 Dec 2026, RK3588 4 Dec 2026), and pinch-zoom on the map |

## The DSI touch screen

Both boxes drive a 7" 800 × 480 DSI touch screen made like the original
Raspberry Pi Touch Display, such as Elecrow's. It plugs into the box's 22-pin
DSI connector with a ribbon cable and gets its power the same way. Each box has
one DSI connector; the other ribbon connectors are CSI camera inputs.

Seeed's own screen support is for the newer Raspberry Pi Touch Display 2,
which works differently, so Godwit has its own:

- **Picture and backlight.** A small controller on the screen (I2C address
  0x45) switches its power and backlight. It also sets up the chip that turns
  the DSI signal into the panel's picture.
- **Touch.** The FT5x06 touch controller (I2C address 0x38) is capacitive: a
  light touch with a bare finger works, a glove or plain stylus does not. The
  ribbon cable carries no "screen touched" signal, so the box asks the
  controller 60 times a second. Several fingers at once work.

The two boxes wire the connector differently, so each has its own device tree
file:

| | RK3588 | RK3576 |
|---|---|---|
| File | `rk3588-recomputer-dsi-7inch.dtsi` | `rk3576-recomputer-dsi-7inch.dtsi` |
| DSI | DSI0, through MIPI DC-PHY0, fed by video port 3 | DSI, fed by video port 2 |
| I2C | I2C4 (pins M1), shared with the box's EEPROM at 0x57 | I2C0 (pins M1) |

Build with `--display dsi-7inch` for this screen.

### Fixed: display errors on the RK3588 (6 Dec 2026)

**What was wrong.** On the RK3588 the kernel log filled with
`rockchip-vop2 fdd90000.vop: [drm:vop2_isr] *ERROR* POST_BUF_EMPTY irq err at vp3 line 23`
about 175 times a second (about three times a frame, with thousands more
"callbacks suppressed"), from the moment the screen first lit at 2.4 s, long
before the HMI started. The picture looked normal, but the display
controller (the VOP) was running out of pixels to hand the DSI output at the
top of every frame (lines 23-26 are the first visible lines), and every
error was an interrupt and a log line.

**Why.**

1. The screen's driver (`panel-raspberrypi-touchscreen.c`) asks for H
   800 / 801 / 806 / 854 at 26 MHz: a 1-pixel front porch, a 5-pixel sync
   and an 854-pixel line.
2. Rockchip's DSI driver (`dw-mipi-dsi2-rockchip.c`, `mode_valid`) raises
   any horizontal region under 4 pixels to 4, a known limit of the DSI
   block. That gives H 800 / 804 / 809 / 857.
3. On the RK3588 the VOP feeds the DSI host **4 pixels per clock** (its
   `mipi_pixclk` is a quarter of the pixel clock). The VOP driver
   (`rockchip_drm_vop2.c`, `vop2_crtc_mode_fixup`) aligns the active width
   to 4 pixels, but not the sync or the line total. A 5-pixel sync and an
   857-pixel line don't divide into 4-pixel steps, and the VOP's output
   buffer underflowed every frame.

Checked and ruled out on the way: the clock (the mode asks for 26 MHz and the
VOP makes 25.826 MHz, but the DSI host's line timing registers show it uses
the same 25.827 MHz), and memory bandwidth (800 × 480 is trivial for this
chip).

**The fix.** `0002-drm-rockchip-vop2-align-rk3588-mipi-htimings-to-4-pixels.patch`
(in `recipes-kernel/linux/files/`) rounds the sync start, sync end and line
total up to 4 pixels for RK3588 MIPI outputs only. For this screen that is H
800 / 804 / 812 / 860 at the same clock, 59.38 Hz instead of 59.59 Hz. The DSI
host copies the same adjusted mode for its own line timing, so both sides
agree. HDMI, DisplayPort and the RK3576 are not affected.

**Result.** No `POST_BUF_EMPTY` at all after a reboot (against about 175 a
second before). The picture, motion and touch looked unchanged on the bench
screen.

**How to check a box.**

```sh
dmesg | grep -c POST_BUF_EMPTY                       # 0 with the fix
grep -A8 "Video Port3" /sys/kernel/debug/dri/0/summary
```

In the summary, `H:` is the mode as asked for and `Fixed H:` is what the VOP
runs. With the fix, every `Fixed H:` value is a multiple of 4
(`800 804 812 860`).

**Other DSI screens.** The fix is in the display controller's driver, not
in anything specific to this screen, so it covers any DSI screen on the
RK3588 and nobody has to tune timings per screen. Timings that are already
multiples of 4 pass through unchanged; others are padded by up to 3 pixels
per line, which lowers the refresh rate by at most about 0.5 %. Not covered
or not tested:

- a screen with unusually strict timing that rejects the padding: give it a
  mode that is already 4-pixel aligned;
- dual-channel DSI (one large screen across both DSI outputs), where
  Rockchip's DSI driver uses an 8-pixel minimum;
- the RK3576, whose display controller is different and is not changed by
  the patch. It shows no `POST_BUF_EMPTY` errors with this screen (checked
  6 Dec 2026).

**Use a DSI image only with its screen connected.** With no panel plugged in,
the display system waits for it and HDMI does not come on either. For an HDMI
screen, build with `--display hdmi`.

### The Waveshare 10.1" panel

Build with `--display dsi-10inch` for Waveshare's
[10.1-DSI-TOUCH-B](https://www.waveshare.com/wiki/10.1-DSI-TOUCH-B)
(720 x 1280, turned to landscape by the HMI). Power, ribbon direction and
changing the display of a flashed box are in
[Choosing a display](../../docs/displays.md).

**Status:** picture and touch work on the RK3576. Not yet tested on the RK3588,
which uses the same drivers and settings. The drivers come from Raspberry Pi's
kernel, with one change: this panel runs in DSI burst mode, because with the
original settings the RK3576 showed only a white screen
(`0003-drm-panel-add-waveshare-dsi-touch-panels.patch`).

## The models on these boards

Five AI models can run on the head unit, all of them offline. The language
models are the part that differs on these boxes, and the part you can choose.
The rest are the same on every Godwit board.

| Job | Model | Runs on | Licence |
|---|---|---|---|
| Hearing "Hey Peregrine" | openWakeWord, with the `hey_peregrine` model trained for TrailCurrent ([wake/README.md](../../../wake/README.md)) | The processor, with ONNX Runtime | Apache-2.0 (openWakeWord's parts) |
| Turning speech into text | Whisper `base.en` (its 8-bit copy), through whisper.cpp | The processor | MIT |
| Understanding a spoken command the HMI's own phrases miss | **Qwen3 1.7B**, through Rockchip's RKLLM 1.3.1 | **The NPU** | Apache-2.0 (model), BSD-3-Clause and MIT (runtime) |
| Answering questions ("how far is the Moon?", "tell me a story") | **Qwen3 4B** on the RK3588 by default; Qwen3 1.7B on the RK3576. [You can choose](#choosing-the-models-and-how-much-memory-to-buy). | **The NPU** | Apache-2.0 |
| Speaking prompts and answers | Piper, with the LJSpeech English voice | The processor | MIT (Piper, voice), GPL-3.0-or-later (espeak-ng) |

The command model turns a spoken request into one of the HMI's commands
(directions, a call, a text, the radio, music) written as JSON. The HMI checks
every answer before acting on it. A request that is no command goes to the
question model, whose answer is spoken a sentence at a time as it is written.
How that works is in [llm/README.md](../../../llm/README.md).

Two models are used because they do different jobs. Commands must be quick,
since the HMI waits for the model on every command its own phrases miss; Qwen3
1.7B answers one in about half a second. Answers are better from a larger
model, and Qwen3 4B is noticeably better at questions that need reasoning (see
[Why Qwen3 4B for questions](#why-qwen3-4b-for-questions-rk3588)). Both stay
loaded on the NPU together, each in its own part of the NPU's address space.

Whisper uses the 8-bit copy of `base.en` on both boxes. On the RK3576 its
usual build also needs instructions (dot product and half-precision maths)
that the A72 and A53 cores lack, so `recomputer-rk3576.conf` sets
`WHISPER_ARM_ARCH` and transcribes on all eight cores (`WHISPER_THREADS`): a
sentence took 7.9 s instead of 15.4 s on 5 Dec 2026. The RK3588 uses four
threads, and the HMI asks Whisper for a 15 s audio window instead of its usual
30 s; together they took a 5.5 s question from 4.1 s to about 1.3 s on 6 Dec
2026, with the same words heard.

## Choosing the models, and how much memory to buy

The models live in the box's main memory (the NPU has none of its own), so
the choice of models and the memory size go together. Seeed sells the RK3576
with 4, 8 or 16 GB and the RK3588 with 8 or 16 GB.

| Memory | What fits | Settings |
|---|---|---|
| **16 GB** | **The smartest setup**: Qwen3 1.7B for commands and Qwen3 4B for questions, with room for offline search. The RK3588 image's default. | Nothing to change |
| **8 GB** | **The mid-range choice**: Qwen3 1.7B for both commands and questions. Answers are quicker to start and less good at reasoning. | No question model |
| **4 GB** (RK3576 only) | **Possible but tight.** Needs no language model (the HMI's own phrase matching still handles the common commands), or other features limited. | Language model off |

Measured on the bench, without offline search installed (search's Java
service can use up to about 2.5 GB more):

| | Memory in use |
|---|---|
| RK3588, HMI, Qwen3 1.7B | about 2.9 GB |
| RK3588, HMI, Qwen3 1.7B and Qwen3 4B | about 7.4 GB |
| RK3576, HMI, Qwen3 1.7B, peak while answering with a busy map on screen | 2.66 GB |

A box that runs out of memory doesn't slow down: the kernel stops a program,
which could be the HMI. Leave headroom. How to measure a box yourself is in
[os/tools/memwatch/README.md](../../tools/memwatch/README.md).

There are three ways to set the models. None needs anything but a Linux
computer and a terminal.

### A. In a build (every box made from it)

The build reads three settings from the build directory's `conf/site.conf`
(`os/agl/build-<board>/conf/site.conf`, which git ignores):

| Setting | What it picks | If not set |
|---|---|---|
| `GODWIT_RKLLM_MODEL_DIR` | The folder holding the converted models (`.rkllm` files) | No language model in the image at all |
| `GODWIT_RKLLM_MODEL` | The command model, by the name it was converted with | `qwen3-1.7b` |
| `GODWIT_RKLLM_CONVERSE_MODEL` | The question model. Set it to `""` to have the command model answer questions too. | `qwen3-4b` on the RK3588, none on the RK3576 |

A model's name is the start of its file name: the build looks for
`<name>-w8a8-rk3588.rkllm` on the RK3588 and `<name>-w4a16-rk3576.rkllm` on
the RK3576 in `GODWIT_RKLLM_MODEL_DIR`. Make them as in
[How a model file is made](#how-a-model-file-is-made).

1. Convert the models you want (once per model and chip).
2. Edit `conf/site.conf`. For example, for an 8 GB RK3588:

   ```
   GODWIT_RKLLM_MODEL_DIR = "/home/you/llm-models/rkllm"
   GODWIT_RKLLM_CONVERSE_MODEL = ""
   ```

   For the 16 GB default, set only `GODWIT_RKLLM_MODEL_DIR`, with both
   `qwen3-1.7b-w8a8-rk3588.rkllm` and `qwen3-4b-w8a8-rk3588.rkllm` in that
   folder. For no language model, leave `GODWIT_RKLLM_MODEL_DIR` out.
3. Build the image as usual ([Build the image](#1-build-the-image)) and write
   it to the drive.

To update a box that is already running instead of writing a new image,
build only the model package and install it:

```sh
bitbake godwit-llm-model
# copy tmp/deploy/rpm/recomputer_rk3588/godwit-llm-model-1.0-r0.recomputer_rk3588.rpm to the box's /tmp, then on the box:
godwit-deploy /tmp/godwit-llm-model-1.0-r0.recomputer_rk3588.rpm
systemctl restart godwit-llm
```

The box has no `scp` server; copy with
`ssh root@<address> 'cat > /tmp/<file>' < <file>`.

### B. On a running box, without rebuilding

A box reads `/data/llm/models.env` after the image's own settings, and it
wins. Models copied to `/data/llm` stay through restarts and software
updates; a factory reset erases them, and the box goes back to the models in
its image.

1. Copy the converted model to the box (from the computer that has it):

   ```sh
   ssh root@<address> 'mkdir -p /data/llm'
   ssh root@<address> 'cat > /data/llm/qwen3-4b-w8a8-rk3588.rkllm' < qwen3-4b-w8a8-rk3588.rkllm
   ```

   Compare `sha256sum` of the file on both sides before going on.

2. Write `/data/llm/models.env` on the box (`ssh root@<address>`, then
   `vi /data/llm/models.env`, or `cat > /data/llm/models.env` and type it,
   ending with Ctrl+D). Use one of these:

   A question model from `/data/llm`:

   ```
   RKLLM_CONVERSE_MODEL=/data/llm/qwen3-4b-w8a8-rk3588.rkllm
   RKLLM_CONVERSE_DOMAIN=1
   GODWIT_LLM_CONVERSE_LABEL=qwen3:4b-npu
   ```

   No question model (the command model answers questions too), for example
   an image built for 16 GB running on an 8 GB box:

   ```
   RKLLM_CONVERSE_MODEL=
   ```

   A different command model:

   ```
   RKLLM_MODEL=/data/llm/<name>-w8a8-rk3588.rkllm
   GODWIT_LLM_LABEL=<name for the logs>
   ```

   The language model off (the HMI keeps its own phrase matching):

   ```
   RKLLM_MODEL=
   ```

3. Restart the service and check it:

   ```sh
   systemctl restart godwit-llm
   journalctl -u godwit-llm -b --no-pager | tail
   ```

   Expect `ready on the NPU` for the command model and, with a question
   model, `conversation model ... ready (NPU domain 1)` a few seconds later.
   With the model off it says `the language model is turned off`.

   If `systemctl restart` answers "start of the service was attempted too
   often", it was restarted more than three times in ten minutes (a guard
   against a model that keeps failing). Run
   `systemctl reset-failed godwit-llm`, then `systemctl start godwit-llm`.

To undo, delete `/data/llm/models.env` and restart the service.

Only Qwen3 models have been tried; the service writes Qwen3's chat format
(`GODWIT_LLM_TEMPLATE=qwen3`). Another family needs its template added to
`llm/godwit_llm.py` first.

### C. Which model answered?

`journalctl -u godwit-llm -f` shows each request: commands as
`answered in ...`, questions as `streamed in ... (qwen3:4b-npu)` with the name
of the model that answered.

### Why Qwen3 1.7B for commands

The Dragon Q6A runs Llama 3.2 1B, but in a form made for Qualcomm's NPU only.
Rockchip's NPU needs a model converted by Rockchip's own tool, so the model
could be chosen again. Qwen3 1.7B was picked because:

- RKLLM supports Qwen3, and the conversion works with RKLLM 1.3.1.
- It is a little larger than the Q6A's model, which should help it follow the
  HMI's examples and write clean JSON.
- It is small enough to answer in about half a second on a 6 TOPS NPU.
- Its licence, Apache-2.0, allows shipping it in the image.

Rockchip publishes no speed figures for Qwen3 1.7B. Its
[benchmark for RKLLM 1.3.1](https://github.com/airockchip/rknn-llm/blob/release-v1.3.1/benchmark.md)
gives the nearest models:

| Model | Box | Format | Words out per second (tokens/s) | Memory |
|---|---|---|---|---|
| Qwen2.5 1.5B | RK3588 | w8a8 | 16.7 | 1.7 GB |
| Qwen3 0.6B | RK3588 | w8a8 | 32.9 | 0.8 GB |
| Qwen3 0.6B | RK3576 | w4a16 | 24.9 | 0.5 GB |

Measured on the boxes, Qwen3 1.7B writes about 11 tokens/s on the RK3588 and
10 on the RK3576 ([Bench tests](#bench-tests-5-december-2026)).

### Why Qwen3 4B for questions (RK3588)

Tried on the RK3588 on 6 Dec 2026 against Qwen3 1.7B, both loaded together:

| | Qwen3 1.7B | Qwen3 4B |
|---|---|---|
| File | 2.4 GB | 4.8 GB |
| Memory, on top of the rest | about 2.3 GB | about 4.5 GB |
| First word of an answer | 0.27 s | 0.5 s |
| Writing speed | about 9.7 tokens/s | about 4.5 tokens/s (14-19 characters a second) |

Both answered plain facts correctly (the Sears Tower, the capital of
Australia, the distance to the Moon). The 4B was better at questions that
need reasoning: it knew water boils at a lower temperature at altitude (about
193°F at 10,000 feet) where the 1.7B said higher, it explained all-wheel
against four-wheel drive correctly, and it gave better advice on a camper's
water lines in a frost. It is not always right: it was confidently wrong
about a low-fuel decision and a battery warning light.

From "Hey Peregrine" to the first word of an answer took 11.6-14.4 s on the
bench with the 4B answering, after the Whisper speed-up. The 4B writes at
about the speed the voice speaks, so answers are spoken a whole sentence at a
time: starting on part of a sentence was tried and gave awkward pauses.

On the RK3576 a 4B would need the 4-bit conversion, which took a day for the
1.7B, and its slower memory would make it write more slowly than the voice
speaks. It has not been tried.

### How a model file is made

RKLLM cannot load a model as Qwen publishes it. The model first has to be
converted on a desktop computer with Rockchip's `rkllm-toolkit`, and that
toolkit's version must match the runtime on the box (1.3.1). The converted
file is not something you can download, so it is made once and kept out of
git.

Conversion does two things:

- **Quantization.** It stores the model's numbers in fewer bits so it fits the
  NPU and runs fast. *w8a8* means 8-bit weights and 8-bit maths. *w4a16* means
  4-bit weights and 16-bit maths: a smaller file, and much faster on the
  RK3576's NPU.
- **Splitting.** It splits the model across the NPU's cores: 3 on the RK3588,
  2 on the RK3576.

| | RK3588 | RK3576 |
|---|---|---|
| Format | w8a8 | w4a16 |
| Method | normal | grq: slower to convert, more accurate at 4 bits |
| NPU cores | 3 | 2 |
| Qwen3 1.7B | `qwen3-1.7b-w8a8-rk3588.rkllm`, 2.4 GB, about 25 minutes to convert | `qwen3-1.7b-w4a16-rk3576.rkllm`, 1.5 GB, about 24 hours (23 h 41 min) |
| Qwen3 4B | `qwen3-4b-w8a8-rk3588.rkllm`, 4.8 GB, about 11 minutes | not made |

Times are on a 20-core desktop with no GPU; Rockchip recommends an NVIDIA
(CUDA) GPU for grq.

The steps:

1. **Download the model** from Hugging Face:
   [Qwen/Qwen3-1.7B](https://huggingface.co/Qwen/Qwen3-1.7B) (about 4 GB) or
   [Qwen/Qwen3-4B](https://huggingface.co/Qwen/Qwen3-4B) (about 8 GB). The
   folder needs `config.json`, the tokenizer files and the `.safetensors`
   files. If the Hugging Face tools stall, fetch each file with `curl`, for
   example
   `curl -LC - -o model-00001-of-00003.safetensors https://huggingface.co/Qwen/Qwen3-4B/resolve/main/model-00001-of-00003.safetensors`,
   and compare each file's `sha256sum` with the one Hugging Face lists for it.

2. **Install the toolkit** in its own Python environment. It needs x86-64
   Linux and Python 3.10 to 3.12. The wheel and `requirements.txt` come from
   the `rkllm-toolkit/packages` folder of Rockchip's
   [rknn-llm release-v1.3.1](https://github.com/airockchip/rknn-llm/tree/release-v1.3.1).

   ```sh
   python3.12 -m venv .venv && . .venv/bin/activate
   pip install torch==2.6.0 torchvision==0.21.0 --index-url https://download.pytorch.org/whl/cpu
   pip install -r requirements.txt
   pip install --no-deps rkllm_toolkit-1.3.1-cp312-cp312-linux_x86_64.whl
   ```

3. **Convert.** [`llm/rkllm/convert_model.py`](../../../llm/rkllm/convert_model.py)
   holds the settings in the table above. It writes one file per box into
   `--out-dir`; `--platform` picks one box, and `--name` sets the start of the
   file name (the name the build settings use):

   ```sh
   python3 llm/rkllm/convert_model.py --model-dir Qwen3-1.7B --out-dir rkllm --platform rk3588
   python3 llm/rkllm/convert_model.py --model-dir Qwen3-1.7B --out-dir rkllm --platform rk3576
   python3 llm/rkllm/convert_model.py --model-dir Qwen3-4B --name qwen3-4b --out-dir rkllm --platform rk3588
   ```

   Each conversion uses all the processor's cores. Run it with a memory cap,
   for example under `systemd-run --user --scope -p MemoryMax=60G` (the 4B
   loads as 16 GB of 32-bit numbers before it is converted).

4. **Use it**, in a build (A) or on a running box (B) above.

On the box the command model is `/usr/share/godwit/llm/model.rkllm`, the
question model `/usr/share/godwit/llm/converse.rkllm`, and the image's
settings `/usr/share/godwit/llm/models.env`.

## Bench tests, 5 December 2026

Both boxes are the 16 GB -40 models with a 128 GB NVMe drive, the 7" DSI
screen, the demo media and North America map tiles.

### Memory: would a 4 GB box do?

Measured on the RK3576 with a log written every second:

| What was running | Memory in use |
|---|---|
| Language model loaded, HMI stopped | 1.70 GB |
| HMI on the home screen | 1.95 GB |
| Map on screen and music playing | 2.06 GB |
| The same, while Whisper transcribed (full-size model) | 2.43 GB at the peak |

The language model's service holds 1.26-1.29 GB of that, and the HMI
250-340 MB. On the RK3588, with its larger model, 2.8 GB is in use once the
HMI has started. There is no swap, and `/etc`, `/var` and `/tmp` are kept in
memory.

So the peak measured would fit a 4 GB box (the RK3576-20) with about 1.3 GB
to spare. Not measured yet: a long spoken answer while the map and music run,
the Aircraft and Ships apps, a camera, and a whole day's use. A box that runs
out of memory doesn't slow down; the kernel stops a program, which could be
the HMI. Godwit has not been tried on a 4 GB box.

### The voice assistant, end to end (RK3576)

From the end of a spoken question to the first word of the answer:

| Step | Before | After |
|---|---|---|
| Whisper turns the speech into text | 14.9 s, for 3.9 s of speech | 7.4 s, for 4.4 s of speech |
| The language model checks for a command | 6.7 s | 0.6 s |
| It writes the first sentence of the answer | 2.8 s | the same |
| Piper turns that sentence into speech | 1.5 s | the same |
| **Total** | **about 26 s** | **about 12 s** |

What changed: Whisper's 8-bit model on all eight cores (below), and the HMI
reading the language model's command examples ahead of time
([llm/README.md](../../../llm/README.md#commands)).

On the RK3588 the same steps take about 3.8 s, 0.5-1.4 s (3.7 s right after
a conversation, before the examples were read ahead), 1.5-2 s and a fraction
of a second.

### Whisper on the processor

The same 3.9 s sentence, spoken by Piper, through `whisper-cli` with the HMI's
own settings:

| Box | Model | Threads | Time |
|---|---|---|---|
| RK3588 | `base.en` (half precision) | 4 | 3.70-3.79 s |
| RK3576 | `base.en` | 4 (on the A72s, pinned or not) | 15.4 s |
| RK3576 | `base.en` | 4 on the A53s | 35.0 s |
| RK3576 | `base.en` | 8 | 12.7 s |
| RK3576 | `base.en-q8_0` (8-bit) | 4 / 6 / 8 | 9.3 / 8.1 / 7.9 s |
| RK3576 | `base.en-q5_1` (5-bit) | 4 | 10.3 s on average over four sentences |

The RK3576's A72 and A53 cores lack the half-precision maths the full-size
model's weights need; the 8-bit copy avoids it. Over four test sentences the
8-bit and 5-bit copies heard exactly the words the full-size model heard,
including the same slip ("seer's tower" for "Sears Tower"). The RK3576 now
ships the 8-bit copy and uses eight threads (`WHISPER_MODEL`,
`WHISPER_THREADS` in `recomputer-rk3576.conf`).

Most of Whisper's time is fixed: it always processes a 30 s window, however
short the request. Moving its encoder to the NPU is the next idea; Rockchip's
model zoo has a Whisper example for both chips. Not tried yet.

### Microphones

- **The 3.5 mm jack is a 4-pole headset jack** (mic on the sleeve). A mic with
  a 3-pole plug, such as the Sujeetec SJ-B02 clip-on mic, needs a headset
  splitter (CTIA): plugged straight in, its mic contact is shorted to ground.
  Straight into the RK3588 it read −88 dBFS between words (digital silence),
  only −45 dBFS while speaking, and the wake word never triggered.
- Apparently the same mic in the RK3576's jack let the wake word trigger
  (score 0.99), with ordinary room noise between words (about −49 dBFS). Why
  the two jacks differ is not known yet.
- **USB mics work on both:** a Jabra Speak 410 (mic and speaker in one; wake
  word scored 1.0 and spoken questions were answered end to end) and a
  Logitech C920's mic.

### Boot

With the boot fixes, the RK3588 starts the HMI 4.4 s into the kernel's clock.
From a cold power-on it showed the notice at 20-22.7 s with Seeed's U-Boot,
which spent about 12 s scanning USB and training PCIe links. With Godwit's
U-Boot ([u-boot/README.md](u-boot/README.md)) it shows the notice at
**8.5 s**. The RK3576 took 11.7-13 s cold, and 10.44 s with Godwit's U-Boot.
Details in
[boot-time.md](../../docs/boot-time.md#the-rk3588s-firmware-6-dec-2026-20-s-to-85-s).

### Other findings

- **Video plays on the processor.** Qt reports `No HW decoder found` for
  H.264, so the HMI's video player doesn't use the chip's video decoder. The
  demo clips (832 × 480) play fine.
- After a power-off the boot partition (FAT) was marked "not properly
  unmounted". Nothing was lost.

## What the layer changes

| Area | What and how |
|---|---|
| Kernel | `linux-recomputer-rk`, Linux 6.1 from Rockchip, through Armbian's `linux-rockchip` tree (branch `rk-6.1-rkr7.2`), at the commit Seeed's own Yocto layer uses. It has the NPU driver. Seeed's board device trees and console patches are in `files/seeed/` (MIT licence). |
| U-Boot (SPI flash) | Not part of the image. `u-boot/` rebuilds Seeed's U-Boot with NVMe first, a 100 ms wait after the PCIe link, and on the RK3588 no USB-stick scan and only the NVMe's PCIe slot; written once per box ([u-boot/README.md](u-boot/README.md)). The kernel's `CONFIG_PSTORE_BOOT_LOG` shows U-Boot's log in `/sys/fs/pstore`. |
| Device tree | `<soc>-recomputer-<soc>-godwit.dts` adds Godwit's changes to Seeed's tree: panthor on the RK3588, I2C3 for GPS, and the RK3576's two CAN ports on the header. |
| Drive layout | `recomputer-rk.wks.in`: a GPT disk with a FAT boot partition 1 (kernel, device tree, `extlinux.conf` written by `recomputer-rk-boot.bbclass`) and the system on partition 2. The first 16 MB stay empty. |
| Graphics | Mesa with panfrost (`mesa.bbappend`). Panthor's firmware comes from `linux-firmware-mali-csffw-arch108`. |
| Screen | `godwit-kms-config` (in meta-godwit) points the HMI at the card the screen is on. On these boxes the graphics chip is a separate card. |
| Boot screen | The TrailCurrent logo, drawn by the kernel from [`os/boot-logo`](../../boot-logo/), until the HMI starts. `loglevel=3` in `extlinux.conf` keeps all but critical kernel messages off the screen, and `godwit-console` removes the login prompt. The journal and the serial login are unchanged. |
| DSI screen | `--display` picks one of three device trees: the box's own for HDMI, or the same tree with `<soc>-recomputer-dsi-7inch.dtsi` or `<soc>-recomputer-dsi-10inch.dtsi` added. The kernel has the screen's drivers, and `0001-input-edt-ft5x06-poll-without-an-interrupt.patch` (from Raspberry Pi's kernel) lets the touch driver work without an interrupt line. On the RK3588, `0002-drm-rockchip-vop2-align-rk3588-mipi-htimings-to-4-pixels.patch` aligns the DSI horizontal timing to 4 pixels, which stops the `POST_BUF_EMPTY` errors ([details](#fixed-display-errors-on-the-rk3588-6-dec-2026)). |
| Wi-Fi and Bluetooth | AIC8800D80 recipes copied from Seeed's layer. `aic8800-bt.service` attaches Bluetooth. |
| GPS | A udev rule makes `/dev/gnss-i2c` for the receiver on I2C3. |
| CAN | On the RK3576, the chip's own CAN controllers, named for Settings › CAN Buses by `can-ports-rk3576`. The chip can do CAN FD, but the driver in this kernel version cannot. |
| Language models | `rkllm-runtime` (Rockchip's `librkllmrt.so`), `godwit-llm-model` (the converted models: the command model, and the question model when the build has one, with `models.env` naming them; chosen by `GODWIT_RKLLM_MODEL` and `GODWIT_RKLLM_CONVERSE_MODEL`, see [Choosing the models](#choosing-the-models-and-how-much-memory-to-buy)) and `godwit-llm` (the service, with `GODWIT_LLM_BACKEND=rkllm` and `GODWIT_LLM_TEMPLATE=qwen3`, reading `models.env` and then `/data/llm/models.env`). Rockchip's runtime finds the NPU through its `/dev/dri/card*` node, which belongs to `video`; `60-godwit-rknpu.rules` hands just the NPU's card node to `render`, so the service doesn't get the display's node too. |
| perf | Left out: the profiler from this Yocto release does not build against a 6.1 kernel. |

## Not done yet

- **CAN on the RK3588.** Its 40-pin header has no CAN pins. The plan is the
  Waveshare 2-CH CAN FD HAT on SPI. Its device tree waits until the header's
  pins are checked on the box.
- **Screen brightness.** The DSI screen's driver turns the backlight fully on
  and offers no way to dim it yet.
- **Mic level on the jack.** Every board turns the mic down in software to
  0.178 (`60-godwit-volume.conf`), a value set for the C920 webcam, whose own
  gain is so high it clipped. The ES8311 jack may need its own level, measured
  with a correctly wired mic.
- **Why the RK3576's jack heard a 3-pole mic and the RK3588's did not.**
- **Whisper on the NPU,** mostly for the RK3576 (see
  [Whisper on the processor](#whisper-on-the-processor)).
- **Hardware video decoding** for the HMI's video player.
- **The real-time clock** on the RK3588 (unreadable after a cold start).
- **The RK3576's missing seconds.** With Godwit's U-Boot it shows the notice
  at 10.4 s, but its logs account for only about 7 s; the rest is before
  U-Boot or before the first frame reaches the screen
  ([boot-time.md](../../docs/boot-time.md#the-rk3576-6-dec-2026)).
- **A more accurate model for answers on the RK3576,** if wanted, kept off the
  command path ([llm/README.md](../../../llm/README.md#the-two-rockchip-npus)).
