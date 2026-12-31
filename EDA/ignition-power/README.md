# Godwit Ignition Power

Vehicle power board for the Godwit head unit. It takes battery, ground and
ignition (ACC), protects everything behind it from automotive transients, makes
a regulated 12 V rail, and switches that rail to the SBC. A small ESP32-C3
supervisor boots the SBC when the ignition comes on and, when ACC is lost,
asks it to shut down, waits, and then cuts its power so it cannot drain the
battery.

It works with every Godwit SBC (Radxa Dragon Q6A, Raspberry Pi 5 / CM5,
reComputer RK3588 / RK3576). It does not plug onto the 40-pin header: the SBC
gets 12 V by cable, and the few signals go over one connector to that SBC's
header board (see [SBC link](#sbc-link)).

Status: schematic complete, ERC clean. PCB routed as Rev A, DRC clean (no
errors, nothing unconnected). Not ordered or built yet. Every part has an LCSC
number for JLCPCB assembly. Firmware not written yet.

## Sheets

| Sheet | File | Contents |
|---|---|---|
| Input Protection | `input.kicad_sch` | J1, 10 A fuse, SMDJ33CA TVS, LM74700-Q1 ideal diode with a 60 V N-FET (reverse battery) |
| Buck-Boost 12V | `buckboost.kicad_sch` | LM5176 four-switch buck-boost, 12 V out, 6 A with 10 V or more at the input |
| Supervisor | `supervisor.kicad_sch` | ESP32-C3-WROOM-02, AP7387 LDO (60 V), USB-C for flashing, input level shifters |
| Outputs | `outputs.kicad_sch` | SBC current sense, 12 V outputs, amplifier REM switch, SBC link connector |

## Connectors

| Ref | Type | Pin 1 | Pin 2 | Pin 3 | Pin 4 | Pin 5 |
|---|---|---|---|---|---|---|
| J1 Power in | JST VH 3-pin | BATT (constant 12 V) | GND | ACC (ignition) | | |
| J2 12V SBC | JST VH 2-pin | 12 V switched, measured | GND | | | |
| J3 12V AUX | JST VH 2-pin | 12 V switched | GND | | | |
| J4 Amp REM | JST VH 2-pin | REM out (12 V, 0.5 A PTC) | GND | | | |
| J5 SBC link | JST XH 5-pin | SHDN_BTN_OUT | SHDN_REQ_OUT | SBC_ON_IN | AMP_EN_IN | GND |
| J6 USB-C | USB4105 | ESP32-C3 USB (flashing, logs) | | | | |

J1 is fed inside the enclosure by a short harness from the rear DTP04-4P
(BATT, GND, ACC, spare). The amplifier keeps its own 12 AWG feed from that
connector; only this board's supply (10 A fuse) runs through J1.

## Wiring

One diagram per computer. Each shows everything needed for that computer: the
vehicle's battery, ground and accessory wires, this board, the computer and
the amplifier.

- [Raspberry Pi 5](../../DOCS/ignition-power/wiring-raspberry-pi-5.png)
- [Raspberry Pi CM5](../../DOCS/ignition-power/wiring-raspberry-pi-cm5.png)
- [reComputer RK3588](../../DOCS/ignition-power/wiring-recomputer-rk3588.png)
- [reComputer RK3576](../../DOCS/ignition-power/wiring-recomputer-rk3576.png)
- [Radxa Dragon Q6A](../../DOCS/ignition-power/wiring-radxa-dragon-q6a.png)

The SVG beside each PNG is the source.

In an enclosure with the rear DTP04-4P connector, the vehicle wires pass
through it on the way to J1:
[vehicle wiring through the rear connector](../../DOCS/ignition-power/vehicle-wiring.png).

Where the 12 V goes on each SBC:

| SBC | J2 cable goes to |
|---|---|
| reComputer RK3588 / RK3576 | Rear barrel jack |
| Raspberry Pi 5 / CM5 | VIN of the Waveshare CAN FD HAT |
| Radxa Dragon Q6A | 3-pin 12 V power header: 1 12V, 2 GND, 3 PWR (power button) |

## SBC link

J5 is the only signal connection between this board and the SBC. It is the
same on every SBC. Each SBC's header board (the board that sits on the 40-pin
header and carries CAN, I2C and the rest) has a matching XH-5 and maps these
lines to its own header pins.

| J5 pin | Signal | Direction | Electrical |
|---|---|---|---|
| 1 | SHDN_BTN_OUT | to SBC | Open drain (2N7002 + 100 Ω), pulse like a power-button press. Required on the Dragon Q6A (12 V header pin 3, PWR), unconnected on the others. |
| 2 | SHDN_REQ_OUT | to SBC | Open drain (2N7002 + 100 Ω), held low to request shutdown |
| 3 | SBC_ON_IN | from SBC | High = SBC running. Accepts 1.8 to 15 V. |
| 4 | AMP_EN_IN | from SBC | High = amplifier wanted. Accepts 1.8 to 15 V. |
| 5 | GND | | |

Header pins on each SBC:

| SBC | SHDN_REQ_OUT | SBC_ON_IN | AMP_EN_IN | GND |
|---|---|---|---|---|
| Raspberry Pi 5 / CM5 | 29 (GPIO5) | 17 (3V3) | 32 (GPIO12) | 30 |
| reComputer RK3576 | 29 (GPIO3_C1) | 17 (3V3) | 32 (GPIO0_D3) | 30 |
| reComputer RK3588 | 29 (GPIO0_C5) | 17 (3V3) | 31 (GPIO4_B0) | 30 |
| Radxa Dragon Q6A | 29 (GPIO31) | 17 (3V3) | 32 (GPIO30) | 30 |

The AMP_EN pins were picked to start low, so the amplifier stays off while the
SBC boots. On the RK3576, do not move AMP_EN to a level-shifted pin such as 29
or 31: the shifter pulls it high. None of these pins is set up in the OS images
yet.

- The outputs are open drain, so the pull-up is on the SBC side at its own
  logic voltage. Nothing on this board drives an SBC pin high.
- None of the SBCs has its power button on the 40-pin header, so the shutdown
  request uses SHDN_REQ on an ordinary header GPIO. The OS image sets that
  GPIO up as a power key (`gpio-keys` with `KEY_POWER`, or `gpio-shutdown` on
  the Pi). SHDN_BTN is for the Dragon Q6A, whose power
  button line is on pin 3 of its 12 V header. Some Q6A boards do not start when
  12 V arrives, so the firmware must pulse it if SBC_ON stays low. Leave it
  unconnected on the others.
- SBC_ON_IN can come from a header 3V3 pin. It drops when the SBC has powered
  off. The supervisor also watches the SBC's current, so a board whose 3V3
  stays up after halt still gets cut.

## Shutdown sequence (firmware)

1. ACC on: the supervisor wakes from deep sleep, enables the buck-boost
   (REG_OFF low), and the SBC boots on power. A Dragon Q6A that does not is
   started with a SHDN_BTN pulse.
2. AMP_EN from the SBC turns REM on. The SBC raises it once audio is ready and
   drops it before shutdown, so the amplifier never pops.
3. ACC off (debounced): REM off, then SHDN_REQ asserted.
4. Power is cut when SBC_ON drops, or the SBC current falls to its halted
   level, or a timeout passes (120 s default).
5. If ACC comes back during a shutdown, the cycle finishes and the SBC is
   booted again.

GPIO hold keeps REG_OFF and REM_EN in place across deep sleep. A Raspberry Pi
needs `POWER_OFF_ON_HALT=1` in its EEPROM config for its current to drop at
halt. The CM5 image currently sets it to 0, so power is cut there by the timeout.

## Flashing

Flash the ESP32-C3 first, before any other wiring. A USB-C cable is all it
needs: nothing has to be connected to J1.

1. Connect USB-C to the computer.
2. Hold **BOOT**, tap **RESET**, then let go of BOOT. The ESP32-C3 is now in
   flashing mode.
3. Flash.
4. Tap **RESET**. The new firmware starts.

The 12 V outputs stay off while the chip is blank or being flashed. After that
the firmware controls them, so bench tests of the 12 V converter come after
flashing.

## Supervisor GPIO map

| GPIO | Function |
|---|---|
| IO0 | VBAT_ADC (1 M / 68 k divider, 53 V reads 3.37 V) |
| IO1 | ACC_N, active low (about 7 V threshold), deep-sleep wake |
| IO2 | Strap, 10 k pull-up, unused |
| IO3 | SHDN_REQ |
| IO4 | IOUT_ADC, SBC current (0.2 V/A) |
| IO5 | REM_EN |
| IO6 | REG_OFF (100 k pull-up: converter off while the ESP is in reset) |
| IO7 | INA_PWR, powers the current-sense amplifier only when needed |
| IO8 | Status LED, active low (strap, 10 k pull-up) |
| IO9 | BOOT button to GND (strap, 10 k pull-up) |
| IO10 | SHDN_BTN |
| IO18 / IO19 | USB D- / D+ |
| IO20 | AMP_EN_N, active low |
| IO21 | SBC_ON_N, active low. Input only: the boot ROM drives this pin as UART TX for a few ms after reset, so firmware must set it to input and keep the console on USB |

## Design notes

- **Transients.** The SMDJ33CA clamps ISO 7637 pulses at about 53 V.
  Everything after it (LM74700, FETs, LM5176, AP7387, 100 V input capacitors,
  BAT46W and BAT46WS diodes) is rated 60 V or more. It is sized for a vehicle
  whose alternator clamps load dump, as modern alternators do. It cannot absorb
  an unsuppressed load dump.
- **Cranking.** The UVLO divider (249 k / 93.1 k) turns the LM5176 on at about
  4 V and off at about 3.2 V, and the converter boosts, so the SBC rides
  through a cold crank. Firmware should only start the converter with about
  6 V or more on the battery: below that the gate-drive supply is too low for a
  clean start. Once the 12 V rail is up it feeds the gate drive through the
  BIAS pin and the input can dip.
- **Output current.** 6 A continuous with 10 V or more at the input (the 10 A
  input fuse sets this). During a crank dip the LM5176's boost current limit
  caps the output at about 4 A with 4.5 V in and 5 A with 6 V in.
- **Buck-boost values** follow TI's LM5176 datasheet section 8.2 design
  (300 kHz, 8 mΩ sense resistor, 4.7 µH), including the diodes of its
  Figure 8-1: D10 and D11 charge the bootstrap capacitors from VCC, and D12 in
  series with the VIN pin stops the gate-drive supply feeding back into the
  input when the battery dips below it. All three are BAT46WS. Changes from
  TI's values: lower UVLO, 2 k in series with VISNS (required above 40 V in),
  and 220 µF polymer output capacitors in place of the 180 µF parts.
- **Supervisor supply.** The AP7387 is fed from the battery, the 12 V rail or
  USB through BAT46W diodes, so the ESP32-C3 runs with the converter off. It
  is a 150 mA regulator in a SOT-23. That covers the ESP32-C3 with the radio
  off (about 25 mA) and nothing more: firmware must not start Wi-Fi or
  Bluetooth, and should run at 80 MHz or use light sleep so the regulator
  stays cool in a hot cabin. On USB alone the
  regulator sees about 4.4 V. That is under its 5 V recommended minimum, but
  above the 4.15 V it needs to hold 3.3 V at 100 mA (0.85 V maximum dropout),
  so it is enough for flashing with the radio off.
- **Converter enable.** REG_OFF is pulled high, so the converter is off
  whenever the ESP32-C3 is blank, in reset or being flashed, and the 12 V
  outputs are off with it.
- **Off-state current** is about 0.15 mA: LM74700 80 µA, UVLO divider 35 µA,
  VBAT divider 11 µA, ESP32-C3 deep sleep about 5 µA, LDO 2 µA.

## PCB layout

70 x 60 mm, 1.6 mm, four copper layers, parts on both sides, four 2.7 mm
mounting holes 2.9 mm in from each corner. Design rules are JLCPCB's four-layer
set: 0.2 mm track and clearance, 0.6 / 0.3 mm vias, vias tented.

| Layer | Use |
|---|---|
| F.Cu | Power stage: battery, protected rail, both switch nodes and the 12 V output as copper pours. Connectors, FETs, inductor, LM5176. Ground pour everywhere else. |
| In1.Cu | Solid ground plane. A rule area keeps tracks off it so nothing cuts the return path. |
| In2.Cu | Long supervisor signal runs, kept out from under the switching stage. Ground pour everywhere else. |
| B.Cu | ESP32-C3 module, small-signal parts, current-sense resistor. Ground pour everywhere else. |

- **Ground.** The outer pours and the In2 pour are tied to the plane by about
  130 vias. Parts that carry pulse current have their own: ten under the LM5176
  thermal pad, four at the sense resistor R12, three at the TVS D1, three at
  each output capacitor, five along the input capacitors.
- **Power pads are solid, not thermal-relieved.** R12, the LM5176 ground pins
  and its VCC capacitor sit in small solid ground zones so the full copper width
  carries the current.
- **Corners.** Every bend is 45 degrees, on a layer and where a track changes
  layer at a via. No right-angle or acute joints.
- **Current sense.** The sense return leaves R12 through net tie NT1, so the
  LM5176 measures at the resistor pad and not somewhere along the ground pour.
- **Silkscreen.** TrailCurrent mark, board name, revision and date on both
  sides. The bottom also has the JLCPCB logo and a `JLCJLCJLCJLC` marker: when
  ordering, pick "Specify a location" for the order number and JLCPCB prints
  it there.
- **Connector labels.** Each connector's function is printed under it on the
  top, with a `+` at pin 1 of the two 12 V outputs. The bottom names every
  power pin (`B+`, `GND`, `ACC`, `+12V`, `REM`) beside its solder joint and
  numbers pins 1 and 5 of J5. The fuse rating is printed next to F1.
- **Designators.** A few are left off where there is no room: J2, Q10, Q11
  and C19 to C21 (the row between C18 and C22).
- **USB-C** faces the board edge so a cable reaches it with the board mounted.
  The ESP32-C3 can also be flashed before the board goes in.

Change the board revision in three places: the title block, and the revision
text on the front and back silkscreen.

## Manufacturing files

`manufacturing/jlcpcb-4l/` holds the JLCPCB order files for the current
revision. Rebuild them after any board change.

| File | Use |
|---|---|
| `ignition-power-gerbers.zip` | Gerbers and drill files. Upload this as the PCB. |
| `ignition-power-bom-jlcpcb.csv` | Bill of materials. Every line has an LCSC part number. |
| `ignition-power-cpl-jlcpcb.csv` | Pick-and-place positions for both sides. |

Order it as four layers, 1.6 mm, with assembly on both sides. Check each
part's rotation in JLCPCB's placement preview before paying: zero orientation
differs between KiCad footprints and JLCPCB's part database. The mounting
holes and the net tie are not in the BOM.

## ERC

0 errors. The remaining warnings are expected:

- `pin_to_pin` on parts imported from LCSC/EasyEDA, whose pins all come in as
  "unspecified".
- `lib_symbol_mismatch` on the three MMBT3904s.
