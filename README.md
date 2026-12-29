# The code here was written by AI, intended for demonstration purposes only DO NOT USE IN A VEHICLE!

# WIP: This repo is very much in early stage development
It is a reference application of Automotive Grade Linux applied to a RV, Campervan, Overland Rig use case.

# TrailCurrent Godwit

Dual-encoder infotainment head unit: a touchscreen and two rotary encoders,
each with a round display and an RGB LED ring, running Automotive Grade Linux
on a Radxa Dragon Q6A, a Raspberry Pi CM5, a Raspberry Pi 5 or a Seeed
reComputer RK3588 / RK3576. Part of the
[TrailCurrent](https://trailcurrent.com) open-source vehicle platform.

The UI is a Qt 6 / Qt Quick app drawn straight to the display, with no
compositor in between, so the head unit boots fast. Navigation (map,
destination search and turn-by-turn routing) is fully offline, using the same
map bundles as
[TrailCurrent Headwaters](https://github.com/trailcurrentoss/TrailCurrentHeadwaters).
A "Hey Peregrine" voice assistant (directions, calls, texts, music and the
radio) also runs entirely on the head unit, with its language model on the
board's NPU where it has one (the Dragon Q6A and the reComputers). So do FM
radio, weather radio and a scope of the aircraft and ships nearby, from an
RTL-SDR USB dongle.

## Supported boards

Godwit builds the same head unit image for five boards. Each board has a
folder under [`os/boards/`](os/boards) and a step-by-step guide that takes you
from a blank drive to a running head unit. Before your first build, prepare
the build computer as [os/README.md](os/README.md) describes, then follow your
board's guide.

| Board | Screen | Voice assistant's language model | Board folder | Guide | Maker's page |
|---|---|---|---|---|---|
| Radxa Dragon Q6A (Qualcomm QCS6490) | HDMI | Llama 3.2 1B on the NPU | [`os/boards/dragon-q6a`](os/boards/dragon-q6a) | [Dragon Q6A guide](os/boards/dragon-q6a/README.md) | [Radxa Dragon Q6A](https://radxa.com/products/dragon/q6a/) |
| Raspberry Pi Compute Module 5, on a base board with an M.2 NVMe slot | HDMI, 7" DSI or 10.1" DSI | None (no NPU) | [`os/boards/rpi-cm5`](os/boards/rpi-cm5) | [CM5 guide](os/boards/rpi-cm5/README.md) | [Raspberry Pi CM5](https://www.raspberrypi.com/products/compute-module-5/) |
| Raspberry Pi 5, with an NVMe HAT and a 2-CH CAN FD HAT | HDMI, 7" DSI or 10.1" DSI | None (no NPU) | [`os/boards/rpi5`](os/boards/rpi5) | [Pi 5 guide](os/boards/rpi5/README.md) | [Raspberry Pi 5](https://www.raspberrypi.com/products/raspberry-pi-5/) |
| Seeed reComputer RK3588 | HDMI, 7" DSI or 10.1" DSI | Qwen3 1.7B on the NPU | [`os/boards/recomputer-rk3588`](os/boards/recomputer-rk3588), with the shared [`os/boards/recomputer-rk`](os/boards/recomputer-rk) | [reComputer guide](os/boards/recomputer-rk/README.md) | [reComputer RK3588-40](https://www.seeedstudio.com/reComputer-RK3588-40-p-6818.html?sensecap_affiliate=VV2uC3c&referring_service=link) (affiliate link) |
| Seeed reComputer RK3576 | HDMI, 7" DSI or 10.1" DSI | Qwen3 1.7B on the NPU | [`os/boards/recomputer-rk3576`](os/boards/recomputer-rk3576), with the shared [`os/boards/recomputer-rk`](os/boards/recomputer-rk) | [reComputer guide](os/boards/recomputer-rk/README.md) | [reComputer RK3576-40](https://www.seeedstudio.com/reComputer-RK3576-40-p-6954.html?sensecap_affiliate=VV2uC3c&referring_service=link) (affiliate link) |

You choose the screen when you set up the build.
[Choosing a display](os/docs/displays.md) shows which board and screen
combinations have been tested, what to buy and how to connect it.

The two Seeed Studio links are affiliate links: if you buy through them,
TrailCurrent earns a small commission, at no extra cost to you. It helps fund
this open-source work. The other links are plain links.

The two reComputers share one guide and one board layer; each has its own
build. The Raspberry Pi boards have no NPU, so their image leaves the language
model out and the voice assistant understands only the HMI's own phrases.
The rest of the head unit is the same on every board. Where the hardware
differs (CAN ports, sound, screens), the board's guide says so.

## Quick Navigation

| I want to... | Go here |
|---|---|
| Try the UI on a PC, without building an image | [hmi/docs/simulator.md](hmi/docs/simulator.md) |
| Understand or change the UI code | [hmi/README.md](hmi/README.md) |
| Build and flash the image for a board | [Supported boards](#supported-boards) |
| Choose and connect a screen (HDMI, 7" or 10.1" DSI) | [os/docs/displays.md](os/docs/displays.md) |
| Prepare a build machine, or see how the boards share one image | [os/README.md](os/README.md) |
| Build or install the offline maps, search and routing data | [os/docs/maps.md](os/docs/maps.md) |
| How long each board takes to start | [os/docs/boot-time.md](os/docs/boot-time.md) |
| Build and flash the encoder dials (Elecrow CrowPanel or Waveshare knob) | [dial-common/README.md](dial-common/README.md) |
| Use or change the voice assistant | [hmi/README.md#voice-assistant](hmi/README.md#voice-assistant), [wake/README.md](wake/README.md), [llm/README.md](llm/README.md) |
| Wire peripherals to the Dragon Q6A 40-pin header | [DOCS/boards/dragon-q6a/godwit-header-pinout.png](DOCS/boards/dragon-q6a/godwit-header-pinout.png) |
| Mount the computer board (Q6A, Pi 5, reComputer RK3588/RK3576) in the double-DIN enclosure | [DOCS/sbc-mounting.md](DOCS/sbc-mounting.md) |

## Repository layout

| Path | What it holds |
|---|---|
| `hmi/` | The head unit UI (Qt 6 / QML and C++), plus its desktop simulator |
| `dial-left/`, `dial-right/` | ESP-IDF projects for the two encoder modules when they are Elecrow CrowPanel 1.28" rotary displays (one per side) |
| `dial-waveshare-left/`, `dial-waveshare-right/` | The same, for Waveshare ESP32-S3-Knob-Touch-LCD-1.8 knobs, whose touch screen is the select button. Either kind works, and one of each |
| `dial-common/` | The firmware every dial shares, its board layers, and the USB protocol they speak with the HMI |
| `radio/` | What the RTL-SDR USB dongle receives: stereo FM with RDS, aircraft by ADS-B, ships by AIS and weather radio |
| `wake/` | The "Hey Peregrine" wake word detector, its model, and a tool for recording training samples on the head unit |
| `llm/` | The voice assistant's language model service on the board's NPU: Genie on the Dragon Q6A, RKLLM on the reComputers (`llm/rkllm/` converts their model) |
| `os/` | The AGL build: `meta-godwit` (the head unit image, shared by every board) and `boards/` (one folder per board: its layer, flash script and guide) |
| `CAD/` | Enclosure design (FreeCAD) with STEP/STL exports. The manufacturers' models of the board, display and encoders are downloaded separately; see [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md). [`CAD/CenterStack/`](CAD/CenterStack/README.md) is a plywood bench stand shaped like a car's centre stack, for the double-DIN unit and the dials, with ready-to-run CNC G-code. |
| `DOCS/` | The UI design mockups the HMI is built from, each board's header wiring diagram in `DOCS/boards/`, and how to mount the computer board in the enclosure ([`DOCS/sbc-mounting.md`](DOCS/sbc-mounting.md)) |

## License

MIT, see [LICENSE](LICENSE). Some files are under other licenses (patches to
upstream projects, fonts and icons), and
the head unit image and dials ship third-party software and OpenStreetMap
data under their own licenses. All of it is listed in
[THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md), and the head unit shows
it under Settings › System › About & Legal.
