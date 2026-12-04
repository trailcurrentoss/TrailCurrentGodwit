# reComputer RK3576 CAN + I2C Breakout

A 68.1 x 33.5 mm board that plugs onto the 40-pin header of a Seeed reComputer
RK3576 and provides:

- two CAN buses, CAN0 and CAN1, each with its own SN65HVD230 3.3 V transceiver
  wired to the RK3576's own CAN controllers;
- two JST-XH 4-pin I2C connectors on I2C3, one for the GNSS receiver and one
  for an Adafruit BNO055 IMU.

The board overhangs outward, past the edge of the reComputer: the heatsink and
fan are inboard of the header and block the other direction. Every connector
opening faces away from the reComputer.

It is designed to be **milled on a CNC as a double-sided board**, and it can
also be ordered from a fab:

- All signals are on the top layer. The bottom layer has only two power
  traces, one GND and one 3V3.
- The two layers are joined by 8 vias. Each is a 1.0 mm hole: push a header
  pin through it and solder it on both sides.
- Every trace is 0.3 mm wide, with at least 0.4 mm isolation and 0.5 mm from
  the board edge. There is no copper pour.

## Fitting

- J1, the 2x20 socket, mounts on the **bottom** side. Its pins pass up through
  the board and are soldered on the top. The socket's plastic covers the bottom
  pads, so all connections to it are on the top layer.
- Only eight header pins have copper: 1, 3, 5, 11, 13, 38, 39 and 40 (see the
  table below). Solder those eight. The other 32 pins go through bare 1.0 mm
  holes, which just hold the socket.
- Pin 1 is the square pad, marked `1` on the top silkscreen. On the
  reComputer, pin 1 is in the corner of the header next to the mounting hole,
  and the odd-numbered pins are the row along the board edge.
- The vias sit clear of the socket and of every part body, because the pins
  stick out of both faces.

| Header pin | Signal | Used for |
|---|---|---|
| 1 | 3V3 | Transceivers, both I2C connectors |
| 3 | I2C3_SDA | J2, J3 |
| 5 | I2C3_SCL | J2, J3 |
| 11 | CAN0_RX (GPIO4_A6, `can0m2`) | U1 R |
| 13 | CAN0_TX (GPIO4_A4, `can0m2`) | U1 D |
| 38 | CAN1_RX (GPIO3_A3, `can1m3`) | U2 R |
| 39 | GND | Ground |
| 40 | CAN1_TX (GPIO3_A2, `can1m3`) | U2 D |

The pin assignments come from Seeed's
[reComputer RK3576 V1.0 schematic](https://files.seeedstudio.com/wiki/reComputer_RK/Documents/recomputer_rk3576/RECOMPUTER%20RK3576_V1.0_SCH_2026.pdf),
sheet 35 ("IIC TO IO/40PIN-CM5"). On that sheet, CAN1 reaches pins 38 and 40
through 100 Ω series resistors on the carrier. All header signals use 3.3 V logic.

## CAN

| Connector | Bus | Header pins | Kernel device | Godwit port |
|---|---|---|---|---|
| J4 | CAN0 | 11 RX, 13 TX | `2ac00000.can` | 1, `CAN_0` |
| J5 | CAN1 | 38 RX, 40 TX | `2ac10000.can` | 2, `CAN_1` |

Both connectors are JST-XH 3-pin, side entry:

| JST pin | Signal |
|---|---|
| 1 | CANH |
| 2 | CANL |
| 3 | GND |

The top silkscreen marks the pads `G L H`, and the bottom silkscreen lists the pinouts.

- **Termination.** The board has no 120 Ω terminators. Terminate each bus at
  its two physical ends in the wiring, as on a vehicle bus.
- **Speed.** The SN65HVD230 is a classic CAN transceiver, rated to 1 Mbit/s. It
  is not specified for CAN FD data rates.
- **Mode.** Each transceiver's RS pin is tied to GND, which selects high-speed
  mode. VREF is not connected.
- **Bus voltage.** There is no protection on the bus lines beyond the
  transceiver's own. Check the SN65HVD230 datasheet's bus-voltage limits
  before connecting to a system with higher voltages.
- **Software.** The Godwit device tree (`rk3576-recomputer-rk3576-godwit.dts`)
  already enables `can0` with `can0m2_pins` and `can1` with `can1m3_pins`. The
  port map `can-ports-rk3576` names them `CAN_0` and `CAN_1`, as in the table
  above.

## I2C

J2 (GNSS) and J3 (IMU) share I2C3, which the reComputer exposes as
`/dev/gnss-i2c`.

| JST pin | Signal |
|---|---|
| 1 | 3V3 |
| 2 | GND |
| 3 | SDA |
| 4 | SCL |

- This pin order is **not** the same as the Pi I2C Breakout's
  (`3 SCL, 4 SDA`), so cables made for that board need pins 3 and 4 swapped.
- No pull-up resistors are fitted. The reComputer already has 2.2 kΩ pull-ups
  to 3V3 on I2C3 (R21 and R22).
- The BNO055 uses address 0x28 (0x29 with its ADR pin high). It does not clash
  with the GNSS receiver: the DFRobot module is at 0x20 and u-blox receivers
  are at 0x42.
- Everything on the bus must use **3.3 V logic**.

## Milling files

`manufacturing/cnc/` has what an isolation-milling tool needs:

| File | Content |
|---|---|
| `rk3576-can-i2c-breakout-F_Cu.gbr` | Top copper, viewed from the top |
| `rk3576-can-i2c-breakout-B_Cu.gbr` | Bottom copper, also viewed from the top (not mirrored). Flip it in CAM for the second side. |
| `rk3576-can-i2c-breakout-Edge_Cuts.gbr` | Board outline, for the cut-out |
| `rk3576-can-i2c-breakout.drl` | All 48 holes, 1.0 mm: 40 for the socket and 8 vias. Excellon in mm. |

- All four files share the same origin: the board's lower-left corner.
- The tightest gap between copper features is 0.4 mm, so the isolation tool
  must cut no wider than 0.4 mm at milling depth.
- The vias are bare copper (not tented) so they can be soldered.
- Two traces run under the JST housings: CANH, which crosses to its own pad,
  and the SDA link from J3 to J2. Mill and inspect them before fitting the
  connectors.

`manufacturing/nextpcb-standard/` has the same board packaged for fab ordering
(Gerbers, BOM and placement in NextPCB's format, and a STEP file).

## Parts

| Ref | Part | Manufacturer |
|---|---|---|
| J1 | PPTC202LFBN-RC, 2x20 2.54 mm female socket, through-hole | Sullins |
| J2, J3 | S4B-XH-SM4-TB(LF)(SN), JST-XH 4-pin SMD side entry | JST |
| J4, J5 | S3B-XH-SM4-TB(LF)(SN), JST-XH 3-pin SMD side entry | JST |
| U1, U2 | SN65HVD230DR, 3.3 V CAN transceiver, SOIC-8 | Texas Instruments |
| C1, C2 | 12065C104MAT2A, 100 nF 50 V X7R, 1206 | Kyocera AVX |

- The mating housings are the XHP-3 and XHP-4, with SXH-001T-P0.6 crimp contacts.
- Every BOM line has a manufacturer part number in NextPCB's catalog.

J1 uses `TrailCurrentSymbolLibrary:reComputer_RK3576_GPIO_Socket_CAN_I2C` and
`TrailCurrentFootprints:reComputer_RK3576_GPIO_Socket_2x20_CAN_I2C`. They are a
socket symbol and footprint with only the eight pins above, and any other board
for the reComputer RK3576 that needs the same pins can reuse them.

## Documentation

![reComputer RK3576 CAN + I2C Breakout](../../DOCS/rk3576-can-i2c-breakout/rk3576-can-i2c-breakout-iso.png)

- [Schematic (PDF)](../../DOCS/rk3576-can-i2c-breakout/rk3576-can-i2c-breakout-schematic.pdf)
- [Layout, copper and silkscreen, both sides (PDF)](../../DOCS/rk3576-can-i2c-breakout/rk3576-can-i2c-breakout-layout.pdf)
- Renders: [top](../../DOCS/rk3576-can-i2c-breakout/rk3576-can-i2c-breakout-top.png),
  [bottom](../../DOCS/rk3576-can-i2c-breakout/rk3576-can-i2c-breakout-bottom.png)
- 3D model for enclosure fitting: [`CAD/exports/Godwit_RK3576CANI2CBreakout.step`](../../CAD/exports/Godwit_RK3576CANI2CBreakout.step)
- Check reports: [`erc_report.json`](erc_report.json), [`drc_report.json`](drc_report.json)
