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
| Power in | 9–19 V DC. A 12 V 3 A adapter is in the box. | 9–19 V DC. A 12 V 3 A adapter is in the box. |
| Working temperature | 0–55 °C | 0–60 °C |
| Size | 122 × 92 × 54 mm | 122 × 92 × 54 mm |
| Cooling | Heatsink and fan | Heatsink and fan |
| As shipped | Armbian on a 32 GB microSD card | Armbian on a 32 GB microSD card |

Things to know:

- **Memory size.** Godwit was brought up on the 16 GB models, the RK3588-40
  and RK3576-40. The image is the same whatever the memory size.
- **Both NPUs are rated at 6 TOPS.** What the RK3588 adds is faster processor
  cores, 2.5 Gb Ethernet and a faster drive slot.
- **Power.** 9–19 V is not a vehicle supply. A 12 V system reaches 14.4 V while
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
| Screen | A 7" 800 × 480 DSI touch screen (Elecrow), or HDMI. See [The DSI touch screen](#the-dsi-touch-screen). | A 7" 800 × 480 DSI touch screen (Elecrow), or HDMI. See [The DSI touch screen](#the-dsi-touch-screen). |
| Graphics driver | panthor, with Mesa's panfrost driver | panfrost |
| Language model | Qwen3 1.7B on the NPU, all 3 NPU cores | Qwen3 1.7B on the NPU, both NPU cores |
| CAN bus | None yet. The 40-pin header has no CAN pins; a CAN HAT is planned. | Two CAN FD ports on the 40-pin header (pins 11/13 and 38/40). Each needs a 3.3 V CAN transceiver; [`EDA/rk3576-can-i2c-breakout`](../../../EDA/rk3576-can-i2c-breakout/) has both, plus I2C connectors for the GPS and IMU. |
| GPS (GNSS) | I2C3 on header pins 3 and 5, as `/dev/gnss-i2c` | I2C3 on header pins 3 and 5, as `/dev/gnss-i2c` |
| Wi-Fi and Bluetooth | AIC8800D80. Bluetooth is on serial port `ttyS6`. | AIC8800D80. Bluetooth is on serial port `ttyS4`. |
| Debug console | Header pins 8 (TX) and 10 (RX) at 1,500,000 baud, as `ttyFIQ0` | `ttyFIQ0` at 1,500,000 baud; the header pins are still to be confirmed |

## Setting one up

### What you need

- The reComputer, with Seeed's firmware as shipped. It starts the system from
  an NVMe drive.
- An M.2 2280 NVMe drive (not SATA) and a USB NVMe enclosure, to write the
  drive from the build computer.
- A 9–19 V DC supply. The 12 V adapter in the box is fine on the bench.
- A screen: HDMI, or the 7" DSI touch screen. Touch and the
  USB dials control the HMI, as on the other boards.
- An Ethernet cable to the network, for SSH.

### 1. Build the image

Prepare the build computer once, as [the OS guide](../../README.md) describes.
Then:

```sh
scripts/setup.sh --board recomputer-rk3588      # or recomputer-rk3576
source agl/build-recomputer-rk3588/agl-init-build-env
bitbake godwit-image
```

The image lands in
`agl/build-recomputer-rk3588/tmp/deploy/images/recomputer-rk3588/`.

Without a language model the image still builds and works. The voice assistant
then understands only the phrases the HMI knows itself. To include the model,
make it first ([How the model file is made](#how-the-model-file-is-made)) and
add this line to the build directory's `conf/site.conf`:

```
GODWIT_RKLLM_MODEL_DIR = "/path/to/the/folder/with/the/rkllm/files"
```

### 2. Write the drive

Put the NVMe drive in the USB enclosure and plug it into the build computer.
List the USB drives to find it:

```sh
sudo boards/recomputer-rk/flash-recomputer.sh --check
```

Then write it. **Everything on the drive is erased.**

```sh
sudo boards/recomputer-rk/flash-recomputer.sh --board recomputer-rk3588 --device /dev/sdX
```

The script shows the drive and the image file and asks before it writes. Check
the `Image:` line names the right board: an RK3588 image does not start on an
RK3576, and the other way round. Then eject the drive:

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
| Language model | `curl 127.0.0.1:11434/` answers with `"runtime": "rkllm"`. A spoken request gets an answer in a few seconds, and `cat /sys/kernel/debug/rknpu/load` shows the NPU busy while the processor stays mostly idle. | Works on the RK3576 (4 Dec 2026): the model loads onto the NPU in under 3 s, and a typed test question was answered in 2.5 s with both NPU cores busy. On the RK3588 (4 Dec 2026) it loads in under 5 s and answered a typed test question in 2.8 s, with all three NPU cores busy. A spoken request waits on the microphone (see Audio routing). |
| GPS | `i2cdetect -y 3` shows the receiver at 0x20, and `/dev/gnss-i2c` exists | To check |
| Audio | The ES8311 card appears in `wpctl status`; then a rule makes it the default speaker and mic | To check |
| Bluetooth | `aic8800-bt.service` is running and `hci0` exists | To check |
| Clock | `/dev/rtc0` is the PCF8563 and keeps time with the power off | To check |
| CAN (RK3576) | Both ports show in Settings › CAN with a transceiver fitted | To check |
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

The `recomputer-dsi-7inch` feature turns this on. It is in both boxes' default
features (`boards/recomputer-rk3588/board.env` and
`boards/recomputer-rk3576/board.env`).

**Use it only with the screen connected.** With the feature on and no screen
plugged in, the display system waits for the screen and HDMI does not come on
either. For a box that only uses HDMI, build without the feature:

```sh
scripts/setup.sh --board recomputer-rk3576 agl-demo agl-devel godwit   # or recomputer-rk3588
```

## The models on these boards

Four AI models run on the head unit, all of them offline. Only the language
model is different on these boxes. The other three are the same on every
Godwit board.

| Job | Model | Runs on | Licence |
|---|---|---|---|
| Hearing "Hey Peregrine" | openWakeWord, with the `hey_peregrine` model trained for TrailCurrent ([wake/README.md](../../../wake/README.md)) | The processor, with ONNX Runtime | Apache-2.0 (openWakeWord's parts) |
| Turning speech into text | Whisper `base.en`, through whisper.cpp | The processor | MIT |
| Understanding a request the HMI's own phrases miss | **Qwen3 1.7B**, through Rockchip's RKLLM 1.3.1 | **The NPU** | Apache-2.0 (model), BSD-3-Clause and MIT (runtime) |
| Speaking navigation prompts | Piper, with the LJSpeech English voice | The processor | MIT (Piper, voice), GPL-3.0-or-later (espeak-ng) |

The language model turns a spoken request into one of the HMI's commands
(directions, a call, a text, the radio, music) written as JSON. The HMI checks
every answer before acting on it. A request that is no command, such as a
question or "tell me a story", the model answers instead, spoken a sentence at
a time as it is written. How it does that is in
[llm/README.md](../../../llm/README.md).

Whisper is built for the plainer processor cores of the RK3576. Its usual build
needs instructions (dot product and half-precision maths) that the A72 and A53
cores lack, so `recomputer-rk3576.conf` sets `WHISPER_ARM_ARCH`. Without
half-precision maths the usual model, whose weights are half precision, is
slow there, so the RK3576 also takes the 8-bit copy of the same model
(`WHISPER_MODEL`) and transcribes on all eight cores (`WHISPER_THREADS`).
Measured on 5 Dec 2026, a sentence took 7.9 s instead of 15.4 s, with the
same words heard. The RK3588 keeps the usual model and four threads, at
about 3.7 s.

### Why Qwen3 1.7B

The Dragon Q6A runs Llama 3.2 1B, but in a form made for Qualcomm's NPU only.
Rockchip's NPU needs a model converted by Rockchip's own tool, so the model
could be chosen again. Qwen3 1.7B was picked because:

- RKLLM supports Qwen3, and the conversion works with RKLLM 1.3.1.
- It is a little larger than the Q6A's model, which should help it follow the
  HMI's examples and write clean JSON.
- It is small enough to answer in a few seconds on a 6 TOPS NPU.
- Its licence, Apache-2.0, allows shipping it in the image.

Rockchip publishes no speed figures for Qwen3 1.7B. Its
[benchmark for RKLLM 1.3.1](https://github.com/airockchip/rknn-llm/blob/release-v1.3.1/benchmark.md)
gives the nearest models:

| Model | Box | Format | Words out per second (tokens/s) | Memory |
|---|---|---|---|---|
| Qwen2.5 1.5B | RK3588 | w8a8 | 16.7 | 1.7 GB |
| Qwen3 0.6B | RK3588 | w8a8 | 32.9 | 0.8 GB |
| Qwen3 0.6B | RK3576 | w4a16 | 24.9 | 0.5 GB |

Expect Qwen3 1.7B to be a bit slower than Qwen2.5 1.5B. A Godwit answer is one
short line of JSON, a few dozen tokens at most. The real speed on each box is on the list in
[Check the hardware](#5-check-the-hardware).

### How the model file is made

RKLLM cannot load a model as Qwen publishes it. The model first has to be
converted on a desktop computer with Rockchip's `rkllm-toolkit`, and that
toolkit's version must match the runtime on the box (1.3.1). The converted
file is not something you can download, so it is made once and kept out of
git. The file for the RK3588 is 2.4 GB.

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
| File | `qwen3-1.7b-w8a8-rk3588.rkllm` | `qwen3-1.7b-w4a16-rk3576.rkllm` |
| Time to convert (20-core desktop, no GPU) | About 25 minutes | About 24 hours (23 h 41 min). Rockchip recommends an NVIDIA (CUDA) GPU for grq. |

The steps:

1. **Download the model.** Get
   [Qwen/Qwen3-1.7B](https://huggingface.co/Qwen/Qwen3-1.7B) from Hugging Face,
   about 4 GB. Its folder holds `config.json`, the tokenizer files and two
   `.safetensors` files.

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
   `--out-dir`. `--platform` picks one box. Do the RK3588 first, because it is
   quick:

   ```sh
   python3 llm/rkllm/convert_model.py --model-dir Qwen3-1.7B --out-dir rkllm --platform rk3588
   python3 llm/rkllm/convert_model.py --model-dir Qwen3-1.7B --out-dir rkllm --platform rk3576
   ```

   Each conversion uses all the processor's cores. It is best run with a
   memory cap, for example under `systemd-run --user --scope -p MemoryMax=40G`.
   The RK3576 conversion used about 7 GB.

4. **Point the build at it.** Add `GODWIT_RKLLM_MODEL_DIR` to the build
   directory's `conf/site.conf` (see [Build the image](#1-build-the-image))
   and run `bitbake godwit-image` again. Only the model packages are added, so
   it is quick.

On the box the file is `/usr/share/godwit/llm/model.rkllm`.

## What the layer changes

| Area | What and how |
|---|---|
| Kernel | `linux-recomputer-rk`, Linux 6.1 from Rockchip, through Armbian's `linux-rockchip` tree (branch `rk-6.1-rkr7.2`), at the commit Seeed's own Yocto layer uses. It has the NPU driver. Seeed's board device trees and console patches are in `files/seeed/` (MIT licence). |
| Device tree | `<soc>-recomputer-<soc>-godwit.dts` adds Godwit's changes to Seeed's tree: panthor on the RK3588, I2C3 for GPS, and the RK3576's two CAN ports on the header. |
| Drive layout | `recomputer-rk.wks.in`: a GPT disk with a FAT boot partition 1 (kernel, device tree, `extlinux.conf` from `files/wic`) and the system on partition 2. The first 16 MB stay empty. |
| Graphics | Mesa with panfrost (`mesa.bbappend`). Panthor's firmware comes from `linux-firmware-mali-csffw-arch108`. |
| Screen | `godwit-kms-config` (in meta-godwit) points the HMI at the card the screen is on. On these boxes the graphics chip is a separate card. |
| DSI screen | The `recomputer-dsi-7inch` feature adds `<soc>-recomputer-dsi-7inch.dtsi` to the box's device tree. The kernel has the screen's drivers, and `0001-input-edt-ft5x06-poll-without-an-interrupt.patch` (from Raspberry Pi's kernel) lets the touch driver work without an interrupt line. |
| Wi-Fi and Bluetooth | AIC8800D80 recipes copied from Seeed's layer. `aic8800-bt.service` attaches Bluetooth. |
| GPS | A udev rule makes `/dev/gnss-i2c` for the receiver on I2C3. |
| CAN | On the RK3576, the chip's own CAN FD controllers, named for Settings › CAN by `can-ports-rk3576`. |
| Language model | `rkllm-runtime` (Rockchip's `librkllmrt.so`), `godwit-llm-model` (the converted Qwen3 file) and `godwit-llm` (the service, with `GODWIT_LLM_BACKEND=rkllm` and `GODWIT_LLM_TEMPLATE=qwen3`). Rockchip's runtime finds the NPU through its `/dev/dri/card*` node, which belongs to `video`; `60-godwit-rknpu.rules` hands just the NPU's card node to `render`, so the service doesn't get the display's node too. |
| perf | Left out: the profiler from this Yocto release does not build against a 6.1 kernel. |

## Not done yet

- **CAN on the RK3588.** Its 40-pin header has no CAN pins. The plan is the
  Waveshare 2-CH CAN FD HAT on SPI. Its device tree waits until the header's
  pins are checked on the box.
- **Screen brightness.** The DSI screen's driver turns the backlight fully on
  and offers no way to dim it yet.
- **Audio routing.** The ES8311 sound card's names have to be read off a
  running box before a rule can make it the default speaker and mic.
