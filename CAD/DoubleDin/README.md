# Godwit double-DIN enclosure

A generic ISO 7736 double-DIN head-unit enclosure. It is built around the
UC-595 7" HDMI panel, the Godwit 4-channel amplifier board and a single-board
computer. It carries a Radxa Dragon Q6A, and a Raspberry Pi 5 fits the same
rails.

`GodwitDoubleDin.FCStd` is the source of truth. `build_double_din.py` generated the
first version, but it does not contain `LowerHalf`, the `Upper` halves or later
edits, so don't rebuild from it. Every main dimension
is a cell in the `Design` spreadsheet. Change a cell, recompute, and the model
follows. Exports are in `../exports/Godwit_DD_*.step` / `.stl`.

## Coordinates

- X runs across the unit, centred on the DIN axis. +X is the panel's connector side.
- Z is up, centred on the DIN axis.
- Y runs into the dash. Y = 0 is the bezel front face. The chassis rear is at Y = 172.

## Parts

| Part | Size | Notes |
|---|---|---|
| Bezel | 196 × 122 × 12 | Overhangs the DIN opening like a trim ring. The panel glass sits on the face, and the four ears screw to bosses. |
| Chassis | 178 × 100 × 160 behind a 3 mm flange | Fits a standard double-DIN cage. It has two tray channels, M5 side-bracket pads, top and bottom vents, and posts for the rear plate. |
| TrayLower | 172 × 110 | Slides in from the rear. The amplifier mounts on it. |
| TrayUpper | 172 × 152 | Slides in from the rear. The SBC and a buck converter mount on it. |
| Rail | 12 × 6 × 110 | Slotted standoff carrier. Use two per board. |
| RearPlate | 172 × 94 | Carries the Deutsch housings on a shelf and the panel-mount I/O. |
| RearPlateAviation | 172 × 94 | Concept variant. Round aviation connectors replace the Deutsch shelf. Hidden in the model. |
| BezelDSI | 196 × 122 × 16.3 | Variant bezel for the Elecrow 7" 800×480 DSI panel (DSI07419T). Same outline and chassis screws as the Bezel, but 4.3 mm deeper, growing forward. The picture is centred on the DIN axis. Hidden in the model. |
| ClampDSI | 181 × 112 × 4.3 | Clamp ring that holds the DSI panel in BezelDSI from behind. Hidden with it. |
| RearPlateRK3588 | 172 × 94 | Rear plate for the Seeed reComputer RK3588. The board's own ports come through it, so there are no USB-A mounts or mic jack; three SMAs sit beside the board. Its Deutsch shelf is 130 mm wide and adds a DTM04-2P. Hidden in `Variant_ReComputer`. |
| TrayUpperRK | 172 × 152 | Upper tray for the reComputer (the RK platform). Printed standoff bosses hold the board flush against RearPlateRK3588, and a lip on its rear edge screws to the plate. Hidden in `Variant_ReComputer`. |
| LowerHalf | 172 × 155 × 47 | Lower half of the rear panel with the Deutsch connectors, joined to a floor tray that carries the amplifier. The same part for every SBC. See [Two-half layout](#two-half-layout). |
| UpperRK3588 | 172 × 155 × 60 | Upper half of the rear panel with the reComputer RK3588's ports, joined to a deck that carries the board and the small modules. One of these per SBC. |
| UpperRK3576 | 172 × 155 × 60 | The same upper half with the reComputer RK3576's ports. Built on `UpperRK3588`, so a change to that deck carries over. |

Every printed part is black ABS. The trays are meant to be milled
from aluminium later, from the same geometry.

## Elecrow 7" DSI variant

`BezelDSI` and `ClampDSI` replace `Bezel` when the unit uses the Elecrow
7" 800×480 DSI touch panel instead of the UC-595. They are built hidden, in
the `Variant_DSI` group, with an envelope of the panel (`Ref_DSI7`) and its
active area (`Ref_DSI7_Active`) for fit checks. The chassis does not change.

- **The picture is centred.** The panel's black border is wider on the right
  and at the bottom, so the panel sits 1.5 mm right and 2.3 mm low
  (`dsi_x`, `dsi_z`), which puts the 153.84 × 85.63 active area on the DIN
  axis. The window is the active area plus 1 mm per side (`dsi_win_m`).
- **The panel sits wholly in the bezel.** It is 102 mm tall, more than the
  100 mm DIN opening (the chassis bore is 95 mm), so no part of its edge can
  pass into the chassis. The bezel is therefore deeper than the UC-595 one:
  `dsi_bez_d` = face 3 + panel 9 + clamp 4.3 = 16.3 mm. It grows forward, so
  its face stands 4.3 mm proud of the UC-595 bezel's (`dsi_fwd`) and the
  chassis, trays and everything behind them stay put. Parts on the panel
  back inside the clamp opening (the tallest is 5.28 mm) reach about 1 mm
  into the chassis bore, 2.7 mm clear of the chassis and 4 mm of the trays.
  The first print assumed a 6 mm panel and left a gap to the chassis.
- **The panel is clamped from behind.** The glass covers the four brass
  corner nuts, so nothing can screw in from the front. A 4.3 mm ring presses on
  the PCB's edge and ends flush with the bezel back, clear of the chassis
  flange. The corner nuts sit in holes in the ring, which locates the panel.
  Six ST2.2 × 6.5 pan heads, in counterbores, fix the ring to bosses on the
  bezel.
- The ring has a notch for the backlight button on the top edge, and a 1.5 mm
  relief along the bottom edge where the LCD and touch flex cables wrap round.
  The locating rib has a gap there for the same reason.
- The panel sits over the bottom centre chassis screw, so this bezel uses the
  other five.

## Two-half layout

The rear panel is split across the middle into two assemblies. Each is built
and wired on the bench, then slides in from the rear. Together `LowerHalf` and
`UpperRK3588` replace the rear plate, both trays and the rails. The chassis and
the bezels do not change. Both halves are based on `RearPlateRK3588`, so a
change to that plate carries over.

| Item | Where | Fixing |
|---|---|---|
| Amplifier | `LowerHalf`, heatsink up, 6 mm standoffs | 4 × M3 × 16 countersunk from below, nuts on top |
| Deutsch connectors | `LowerHalf` | Housings are part of the panel |
| reComputer RK3588 | `UpperRK3588`, ports flush in the panel | 4 × M3 × 18, nuts |
| Power board (`EDA/ignition-power`) | On the deck, +X front, connector edge facing forward | 4 × M2.5 × 12, nuts under the deck |
| GPIO board | Plugs onto the SBC's 40-pin header, overhangs forward | None |
| XH-M372 audio isolator | On the deck, -X front, inside four corner ribs | Double-sided tape |
| SparkFun NEO-M9N (u.FL) | Under the deck, -X rear | 4 × M3 × 12, nuts |
| Adafruit BNO055 | Under the deck, +X rear | 4 × M2 × 10, nuts |

**RK3576.** `UpperRK3576` replaces `UpperRK3588`; everything else in the table
stays the same. The two boards share their outline, mounting holes and heights,
so only the port openings differ: `sk_R6Fill` closes the RK3588's and
`sk_R6Ports` cuts the RK3576's. Seen from behind, from left to right: DC jack,
RJ45 block, USB-C (on edge), HDMI (on edge), two USB-A stacks. The positions
come from Seeed's `recomputer_rk3576_top_cover_abs.stp` and are the `r6_`
cells in the `Design` sheet. The GPIO board is
`EDA/rk3576-can-i2c-breakout`.

**SMA holes.** GNSS uses the one on the -X side. Its pigtail comes up from the
module through the 10 × 10 mm slot next to it. On the +X side, the recessed
upper hole is the FM tuner and the lower one is Wi-Fi.

**Assembly**

1. Bolt the amplifier to `LowerHalf`. Wire the speaker connector to the
   terminals on its rear edge and the power connector to the terminals on its
   front edge. Everything is open from above. Tie the power wires along the +X
   edge.
2. Fit the SBC, boards and modules to `UpperRK3588` and wire them.
3. Slide `UpperRK3588` into the upper channels and fit its two corner screws.
4. Slide `LowerHalf` in under it. Fit its two corner screws and the two
   ST2.9 × 9.5 screws at the outer ends of the vent row, which join the halves.
5. Join the cables that cross between the halves through the open front, then
   fit the screen. Give each one a plug near the front: battery / ground / ACC,
   CAN, audio, and amp REM.

`LowerHalf` comes out on its own for work on the amplifier. `UpperRK3588` can
only come out after `LowerHalf`.

- **Front posts.** Two posts on the floor tray stop 0.3 mm under the deck, so
  the tray can't lift.
- **Heat.** The heatsink has 10.3 mm of air above it, in line with the rear
  vents. The floor tray is slotted over the chassis's bottom vents, and eight
  slots in the deck let warm air rise. This has not been tested under load.
- **Printing.** Print `LowerHalf` flat on its floor tray. Print `UpperRK3588`
  standing on the outside face of its panel, 155 mm tall.
- **Not checked.** The isolator is modelled as 53 × 32 × 18 mm from seller
  listings, and the GPIO board's position is an estimate. The power board's
  layout is not finished; if its size or holes change, move `sk_UpPwrBoss` and
  `sk_UpHoles`. Wire routes are not modelled.

## Mounting system

Each tray has rows of X-running M3 slots every 10 mm along Y. Two cases:

- **Hole spacing along Y is a multiple of 10 mm.** Standoffs go straight into
  the slots. The amplifier's 80 mm spacing works this way, at X ±61.3 and
  Y 31 / 111.
- **Any other board.** Put it on two Rails. A rail bolts across two rows
  100 mm apart with M3 socket heads into nuts under the tray, so it slides
  along X. An M2.5 female-female standoff sits anywhere along the rail's
  90 mm slot, held by a screw coming up from the rail's underside channel.
  Two rails take any rectangular four-hole pattern up to about 100 × 90 mm.
  The Dragon Q6A and the Pi 5 share a 58 × 49 pattern, so the rails sit at
  X = −76.5 and −18.5 for either.

### Seeed reComputer RK3588 / RK3576

Both run as bare boards, out of Seeed's 122 × 92 × 54.6 case. The two boards
share a 115 × 85 outline, a 108.8 × 62.4 hole pattern and the same heights;
only their I/O differs. Board models and sources are in
`TrailCurrentCommonCADFiles/SeeedReComputerRK/`.

The RK3588 sits **flush against the back wall** with its own ports through
the rear plate, so the USB-A panel mounts are not used. The variant is three
parts, built hidden in the `Variant_ReComputer` group with the board model and
its hardware. To use it, swap `RearPlateRK3588` in for `RearPlate` and
`TrayUpperRK` in for `TrayUpper`. Leave out the rails and the USB-A mounts.
`RearPlate` stays as it is for other boards.

- **Port openings come from Seeed's own case.** Seeed publishes STEP files
  of the RK3588 case covers
  (`recomputer_rk3588_top_cover_abs.stp` on files.seeedstudio.com), and the
  top cover carries the I/O cutouts. Each opening in `RearPlateRK3588` is
  Seeed's, plus `rc_cut_clr` (0.25 mm) a side because FDM holes print small.
  Each one starts `rc_cut_b` (0.25 mm) below the PCB top, so the plate covers
  the board's edge. (Seeed's case starts them 1.4 mm below, where it splits,
  and hides the gap with its lower half.) Seen from behind, from left to right: DC jack, dual RJ45, three
  HDMI (one in, two out), two USB-A stacks. The HDMI ports stand on edge,
  so their openings are HDMI-shaped: a 45° bevel (`rc_hdmi_bev`, 1.15 mm) at
  both ends of the narrow side, which faces the DC jack. The bevel clears
  the modelled connector.
- **The connectors finish flush with the outside, which stays flat.** Any
  change in the plate's thickness is on the inside. A 1.2 mm pocket in the
  inside face (`rc_recess`), the board's length plus 0.5 mm each end wide
  and spanning the port openings, takes the board's edge. The edge sits
  0.2 mm off the pocket floor (`rc_wall_gap`; Seeed's case leaves 0.1).
  The connectors stand 2 mm past the edge (`rc_io_over`), so their faces
  end flush with the plain outside face, and the plate is 1.8 mm thick
  round them so plugs seat fully.
- **The platform locates the board.** `TrayUpperRK` slides in the upper
  channels like `TrayUpper`, but reaches the plate. The bosses follow the
  board's position (`rc_y`), so they move with the pocket depth. Four printed bosses,
  6.5 mm across and 10 mm tall (`rc_so`), sit under the board's holes and put
  the board bottom at Z 13. That leaves 2.25 mm under the underside parts and
  4.65 mm between the fan and the lid. The board screws down with
  ST2.9 × 9.5 pan-head self-tappers into Ø2.5 pilots. The screw fills the
  3.25 mm board hole, so the board can't shift. Two lip blocks on the rear
  edge (X ±30, 20 × 8 × 6 mm) take ST2.2 × 9.5 self-tappers through the
  plate. The plate then sets the board's X position against the openings,
  and pushing a plug in can't drive the board forward. The lip stays 4 mm
  under the PCB, clear of the connectors' through-hole pins.
- **Slot rows only in front of the board.** The platform keeps the tray's
  slot rows up to 3 mm in front of the board (`rc_rows_y1`), so the buck
  converter still zip-ties at its Q6A position (Y 52 to 70). The board itself
  takes 9 to 19 V directly. All four wire slots stay open.
- **Three SMAs, no mic jack.** The SMAs sit beside the board, in columns
  at X ±68 (`rc_io_x`). On the +X side: GNSS at Z 14, its pigtail dropping
  through the rear wire slot, and the FM tuner at Z 28. On the -X side:
  Wi-Fi at Z 28. The board's 3.5 mm jack is an output only, so it feeds the
  amplifier instead, and the cabin mic is a USB microphone in one of the
  board's USB ports.
- **The FM tuner threads through its own hole.** The Nooelec NESDR SMArt v5
  (59.1 × 16.9 × 14.2 mm, Nooelec's datasheet) passes its own SMA out through
  the +X upper hole, with the panel nut outside. Its end cap sits in a
  1.5 mm pocket in the plate's inside face (`fm_pocket`, 0.3 mm clearance a
  side). The pocket keeps the body lying flat (16.9 mm across X), and it
  leaves more SMA thread outside for the antenna. The body runs forward
  beside the board. It clears the nearest part of the board (the DC jack)
  by 3.5 mm, the GNSS bulkhead by 2.3 mm and the chassis by 2.4 mm. A USB-A
  extension on its plug carries it to a USB port.
- **A fourth Deutsch connector.** This plate adds a DTM04-2P (`Aux`, two
  20 AWG wires) at the +X end of the bottom row, directly under the board's
  DC barrel jack, the closest spot to it. To make room, the row is
  re-centred: from the -X end it runs CAN DTM6, speakers DTM8, power DTP4,
  DTM2 (`rc_dtm6_x` .. `rc_dtm2_x`), still with 6 mm finger gaps, and the
  shelf widens to 130 mm (`rc_shelf_w`). The housings therefore sit about
  13 mm from where they are on `RearPlate`, so the two plates' Deutsch
  positions differ. The variant has its own receptacles, mated plugs and wire
  tails (`Hw_DeutschRK`).
- **Inside wiring is modelled for clearance** (`Hw_WiringRK` and the
  pigtails and cables in `Hw_ReComputer`), each bundle at its real size:
  - Speakers: 8 × 20 AWG straight forward from the DTM8 into the
    amplifier's speaker terminals on its rear edge, 17 mm away.
  - Power: 4 × 12 AWG across behind the amplifier, then forward in the
    +X channel beside it toward its power block on the front edge.
  - Aux (DTM2): up over the power bundle, then alongside it in the +X channel.
  - CAN: across behind the amplifier (-X), up through the -X rear wire
    slot, then forward beside the board to its header.
  - GNSS: forward under the FM tuner and out beside it to the receiver in
    front of the board (wired to header pins 1, 3, 5 and 6).
  - Wi-Fi: forward beside the board (the AIC8800 is on the board).
  - Audio: a 3.5 mm TRS plug in the board's jack on its front edge, the
    lead forward across the upper tray, down through the front +X wire
    slot, then a Y to the amplifier's two JST-XH line inputs (INPUT2 and
    INPUT1), so one stereo source drives all four channels.
  - FM tuner: its USB extension runs forward beside the board.
- The fit check in the model shows no overlap between the board, the plate,
  the platform, the chassis and the variant hardware.

The RK3576 has the same holes and heights but different ports. Its version is
`UpperRK3576`, in the [two-half layout](#two-half-layout).

Modules without holes, such as the buck converter, zip-tie through two slot
rows.

Wires pass between the decks through four closed slots along the upper
tray's long edges, 10 × 28 mm, from 4 to 14 mm in from the tray edge
(`wire_bar`, `wire_nd`, `wire_nl`). The 4 mm bar left along the edge keeps
the tray in one piece instead of leaving loose fingers that could snap, and
it rides in the channel strip, so the edge is supported along its full
length. A 2.5 mm solid frame (`wire_frame`) surrounds each opening: the
slot rows run into the openings, so without it the strips between those
rows would end loose; with it they join the frame, and the mounting slots in
those rows stop 16.5 mm from the tray edge instead of 6 mm. Wires and
connectors thread down through the opening rather than dropping in from the
side. The front pair is centred at Y 42; the rear pair
starts where the SBC rails end (Y 126) so the rails' rear bolts keep full
bearing, and ends at the rear-plate posts. With the Q6A or Pi 5, the
front-left slot sits under the left rail, so three are usable; the
reComputer layout leaves all four open.

## Rear connectors

| Connector | Use |
|---|---|
| DTP04-4P | Power: BATT, GND, ACC, spare. Size-12 contacts rated 25 A each, for 10 to 12 AWG wire, so the amplifier's feed needs no doubled pins. |
| DTM04-08PA | Four speakers, + and − each. |
| DTM04-6P | CAN: H, L and signal GND for each of the two buses, so isolated transceivers keep their own reference. |
| 2 × dual USB-A 3.0 flush mount | One carries the two dials (USB HID). The other is general USB outside the case: cameras, drives, or a USB-A to USB-C adapter for media. Each is a 1-1/4 in (31.75 mm) round flange with two ports on a 26 mm thread (26.5 mm hole), 42 mm deep behind the flange, and two extension cables inside that plug into the computer's USB-A ports. |
| 3.5 mm panel jack (M6) | Cabin mic in (`RearPlate` only; `RearPlateRK3588` has no jack and uses a USB mic). A TRS panel-mount extension cable: its threaded socket goes through the plate (8 mm knurled nut outside), its body takes 12.4 × 34.5 mm behind it, and its plug goes into the mic socket of the sound card, or of a headset splitter on a board with a combined headphone and mic jack. Use a TRS (3-pole) PC-style electret mic. The Pi 5 has no audio input. |
| 3 × SMA bulkhead | GNSS, Wi-Fi/BT, FM/SDR. |

The aviation variant keeps the same USB-A, jack and SMA row. It puts a GX20
(power), a GX16-8 (speakers) and a GX16-6 (CAN) on the `av_z` row, at the
Deutsch housings' X positions. It is a concept: contact ratings are not
checked against the 25 A power feed.

The housings come from the TrailCurrent FreeCAD Tools workbench. Each one is
a feature you can edit by double-clicking it, and its X position is bound to
the sheet. Glue the receptacle into its housing; the plug's latch does the
locking. Line-level audio to the amplifier stays inside the case, wired to its
JST-XH inputs.

## Printed bosses

Every printed boss and standoff that stands up from a flat face has a 45°
chamfer foot, 1.5 mm (`boss_ch`), round its base:

- the bezel's ear and chassis screw bosses
- the DSI bezel's clamp and chassis screw bosses
- TrayUpperRK's four board standoffs

Layer lines make a plain printed cylinder weak where it leaves the face it
stands on, and the foot spreads that joint. It is a tapered pad (taper -45°)
placed straight after each boss and before its pilot, so the pilot still runs
the full depth. The ear and clamp bosses stand beside the display panel, so
a pocket of the panel's outline (`PanelClear`, `PanelClearDSI`) trims their
feet back out of the panel's space. The chassis's rear-plate posts sit in
the corners against two walls and need no foot.

## Hardware

- Bezel to chassis: 6 × ST2.9 × 9.5 pan-head self-tapping screws (ISO 7049), through
  the flange into Ø2.5 × 8 pilots in the bezel bosses. No inserts.
- Panel ears: 4 × ST2.2 × 6.5 pan-head self-tapping screws (ISO 7049) into Ø1.8 pilots.
- DSI variant: 6 × ST2.2 × 6.5 pan-head self-tappers (ISO 7049) through the clamp ring into Ø1.8 pilots. It uses five of the six bezel-to-chassis screws.
- Side brackets: ST4.8 self-tapping screws into Ø4.0 pilots, through the wall and
  whichever of the 24 pads your bracket uses (7.5 mm of plastic to bite into).
- Rear plate: 4 × M3 self-tapping screws into the corner posts.
- Boards sit on brass female-female standoffs. A screw goes up through the tray
  slot into the standoff, and the board's screw goes down into its top.
- Amplifier: 4 × M3 × 6 F-F standoffs (5.5 mm hex), M3 × 6 button heads up through
  the lower tray, M3 × 4 button heads down through the board.
- SBC: 4 × M2.5 × 6 F-F standoffs on the rails. M2.5 × 6 pan heads go up from the
  rail's underside channel, and M2.5 × 4 pan heads go down through the board.
- Buck converter: one cable tie over the module and through the slot rows either side.
- Each rail: 2 × M3 × 10 socket heads in the counterbores, with nuts under the tray.
- reComputer variant: 4 × ST2.9 × 9.5 pan-head self-tappers (ISO 7049) down through
  the board into the platform bosses, and 2 × ST2.2 × 9.5 through RearPlateRK3588
  into the platform lip.

The model carries all of this hardware, grouped under `Hardware`:

- the Fasteners-workbench screws, standoffs and nuts
- the TE Deutsch receptacles and their mated plugs, grey with orange
  wedgelocks, with one wire per cavity (12 AWG on the DTP, 20 AWG on the
  DTMs) gathered into a heat-shrink boot and sleeve
- the dual USB-A mounts, SMA and 3.5 mm bulkheads, and stub antennas on SMA 2 and 3
- the aviation connectors and plugs for the variant plate (`Variant_Aviation`)

The Dragon Q6A (`Ref_DragonQ6A`) and the buck converter (`Ref_Buck`) are
vendor models reduced to one object per colour. Radxa's model has no colours,
so its parts are coloured by name to match the board.

It is for fit checks and renders. The `add_*` stages in `build_double_din.py`
rebuild it from the sheet.

## Check before printing

- **reComputer RK3588 variant.** The port openings come from Seeed's case
  file, but these come from estimates or the video:
  - The 2 mm the connectors stand past the board edge (`rc_io_over`) sets
    the recess depth. If they stand further out, the board can't sit flush;
    if less, the faces sit a little inside the recess. Caliper it.
  - The PCB thickness (1.6 mm, `rc_pcb_t`). Every opening is measured from
    the PCB top.
  - The FM tuner: whether Nooelec's 59.1 mm includes the SMA or the USB plug
    (`fm_l`, `fm_usb_l`), whether its SMA is centred on the end cap, and how
    much SMA thread stands out of the end cap (`fm_sma_l`, taken as 8 mm).
    With the 1.5 mm plate left at the pocket and a 2 mm nut, about 4.5 mm
    of thread is left for the antenna.
  - The inside port pocket is 116 mm wide; the FM tuner's pocket sits beside
    it with a 1.25 mm wall between them.
  - Wiring behind the amplifier is tight. The amplifier's rear edge spans
    the whole Deutsch row, and the receptacles' rear faces are only 13.5 mm
    (DTP4 power) to 20 mm (DTM2) from it. The 12 AWG power bundle has to turn
    within about 6 mm of the receptacle. The power block on the amplifier's
    front edge has 12 mm in front of it, to the back of the display, for its
    wires to enter. Both are the same on the standard plate.
  - Nothing has checked whether the underside is clear round each mounting
    hole for a 6.5 mm boss (`rc_boss_d`). Seeed's case only presses on the
    board at its holes. Look under the board before printing.

- **DSI panel numbers to caliper.** Elecrow's drawing gives the outline, the
  corner-nut and Pi-mount patterns, and the active-area size. It does not give
  these, so they are estimates in the `Design` sheet. Measure them on a real
  panel:
  - Calipered (5 Dec 2026): `dsi_t`, glass front to PCB back, 9 mm;
    `dsi_nut_h`, corner post height, 4 mm (13 mm from the glass); the
    tallest component on the back, 5.28 mm (`dsi_comp_h`). The clamp is
    `dsi_nut_h + dsi_post_clr` thick, so the posts stop 0.3 mm inside its
    back face, clear of the chassis flange, and the bezel depth follows.
  - `dsi_act_dx`, `dsi_act_dz`: the active-area offset (−1.5, +2.3), taken
    from the product photo. Half the difference between the right and left
    borders, and between the bottom and top borders. The 1 mm window margin
    hides small errors.
  - The backlight button's position along the top edge (`dsi_btn_x`).

  Measured on a print (4 Dec 2026): the corner standoffs are 5.5 mm across
  (`dsi_nut_od`), so the clamp's holes are 6 mm (`dsi_nut_d`).

  The four corner posts are **not** the 154.89 × 91.92 mm rectangle on
  Elecrow's drawing; a clamp built to it did not fit. Each post's centre was
  measured from its two nearest board edges, from a slow-motion video of a
  real panel with the camera's angle and the posts' height taken out.
  A clamp printed to that measurement was then filmed on the panel: the
  top-left, top-right and bottom-left posts came through their holes, so
  those three are right to within the hole clearance (±0.25 mm). The
  bottom-right post did not; the clamp rode on it. It sits 1.1 mm further
  out and 0.75 mm lower than first measured (±0.25 mm), and the value below
  is the corrected one. That makes the bottom pair about 0.2 mm wider than
  the top pair. Seen from the back with the backlight switch top-left:

  | Post (back view) | From its side edge | From its top or bottom edge | Sheet |
  |---|---|---|---|
  | Top left | 4.97 mm | 5.04 mm | `dsi_pTL_s`, `dsi_pTL_e` |
  | Top right | 4.90 mm | 5.47 mm | `dsi_pTR_s`, `dsi_pTR_e` |
  | Bottom left | 5.59 mm | 4.21 mm | `dsi_pBL_s`, `dsi_pBL_e` |
  | Bottom right | 4.09 mm | 3.88 mm | `dsi_pBR_s`, `dsi_pBR_e` |

  The clamp's holes and the panel envelope use these. `dsi_nut_px` and
  `dsi_nut_pz` keep the drawing's figures for reference only.

  The backlight
  switch sits on the panel's top edge: the clamp's notch and the bezel's
  locating rib are open right through the top over it (`dsi_btn_w` wide).
  The notch reaches `dsi_btn_d` (7.5 mm) below the PCB edge; the first print,
  at 8 mm, left at least 1 mm under the switch.

- **USB-A mount nut.** Set from the real part: a 26 mm thread in a 26.5 mm
  hole (`usba_d`), 42 mm deep behind the flange ridge, and a hex nut 32 mm
  across the flats (37 mm across the corners). A hex nut can stop at any
  angle, so clearances are checked against its corners: the mounts are 40 mm
  apart (3 mm between nuts), the dial mount's nut clears the rear-plate post
  by 2.5 mm, and the general mount's nut clears the mic jack by 3.3 mm. The
  nut thickness (4 mm) and flange (31.75 mm) are still estimates. The row
  sits at `io_z` = 26 mm, so the nuts clear the lid by about 3.5 mm.
- **Panel connector clearance.** The UC-595's USB-C/HDMI connectors face +X.
  A right-angle adapter has to turn its cable rearward inside the chassis
  wall, 6 mm past the panel edge. `disp_dx` moves the panel.
- **Upper deck height.** The SBC's board bottom is at Z = 15. The Dragon Q6A's
  tallest port tops out at Z 32.4, and a Pi 5's at Z 32.5. The inside of the lid is at Z 47.5. A standard HAT
  on a 2×20 stacking header, with screw terminals, reaches about Z 40. Check
  that budget against any HAT you use.
- **Amplifier heights.** These carry the photogrammetry uncertainty in
  `../AmplifierBoard/MEASUREMENTS.md`. There is 7 mm between the heatsink top
  and the upper tray.
