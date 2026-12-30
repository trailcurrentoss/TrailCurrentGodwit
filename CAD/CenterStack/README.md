# Godwit centre-stack stand

A free-standing bench stand shaped like a car's centre stack. The Godwit
double-DIN unit ([`../DoubleDin`](../DoubleDin/README.md)) slides into the
upper opening. The two dials sit in the climate-control opening below it,
where a car's heater controls would be. The face leans back 15° like a dash.

![The stand with the double-DIN enclosure fitted](images/stand_iso.png)

Every part is cut from **one ProWood ¼ in × 2 ft × 4 ft sande plywood
panel** (sold as 5.2 mm thick). It uses a ⅛ in single-flute O-flute (Makera
tool 4, 3.175 × 25 mm) on a LowRider V4, with a Makita RT0701C as the spindle. The parts fit together
with tabs and slots and are glued.

There is also a **variant for the Waveshare 10.1" DSI panel**, which screws
straight onto the fascia instead of a double-DIN unit. See
[Variant: Waveshare 10.1" panel](#variant-waveshare-101-panel).

## Files

| Path | What it is |
|---|---|
| `GodwitCenterStack.FCStd` | The model, the assembly with the enclosure fitted for checking, and the CAM job |
| `build_center_stack.py` | Builds the parts and the assembly from the `Design` spreadsheet, and checks the fit |
| `build_cam.py` | Builds the CAM job and the nest from the `CAM` spreadsheet, checks the toolpath and writes the G-code |
| [`cam/CenterStack_sheet1__1of1_T4-Makera-1-8in-O-flute-25mm__MAKITA-dial2.nc`](cam/) | **The G-code.** GRBL, metric, the whole sheet in one file |
| `cam/CenterStack_sheet1_nest.dxf` | The same nest as a 1:1 DXF, for other CAM software such as Estlcam. Layers: `CUT`, `RECESS`, `SHEET` |
| `cam/nest.svg` | Where each part lies on the sheet |
| `../exports/Godwit_CenterStack.step` | The assembled stand, without the enclosure |
| `GodwitDialHousing.FCStd` | A 3D-printed alternative to the CrowPanel dial plate, with the cradles from the printed desk enclosure. See [Printed dial housing](#printed-dial-housing) |
| `../exports/Godwit_DialHousing.step`, `.stl` | The printed dial housing, ready to slice |
| `GodwitCenterStackDSI.FCStd` | The Waveshare 10.1" panel variant: model, assembly with the panel and a Pi 5 envelope fitted, and its CAM job |
| [`cam/CenterStackDSI_sheet1__1of1_T4-Makera-1-8in-O-flute-25mm__MAKITA-dial2.nc`](cam/) | **Panel variant:** the whole sheet with the same ⅛ in O-flute, screw holes included |
| `cam/CenterStackDSI_sheet1_nest.dxf`, `cam/nest_dsi.svg` | Its nest, as for the double-DIN stand |
| `../exports/Godwit_CenterStack_DSI.step` | The panel variant assembled, without the panel |
| `GodwitCenterStackCase.FCStd` | A 3D-printed two-tier case for the panel variant: RK3576 on top, amplifier below. See [Printed case](#printed-case-for-the-rk3576-and-the-amplifier) |
| `../exports/Godwit_CenterStackCase_*.step`, `.stl` | Its three parts (Lower, Upper, Lid), ready to slice |

## Sizes

| | |
|---|---|
| Overall | 250 mm wide × 295 mm deep × 290 mm tall |
| Double-DIN opening | 182 × 104 mm. An ISO 7736 double-DIN unit is 180 × 100 mm. |
| Climate opening | 182 × 78 mm. This is 1.5-DIN (75 mm) plus clearance. It clears both dial boards: the Elecrow CrowPanel 1.28" (Ø48 mm) and the Waveshare 1.8" knob (Ø66 mm). |
| Face lean | 15° back from vertical |

The back is open above a 90 mm rear brace. That leaves room to reach the
Deutsch plugs and the dial cables at the back of the enclosure.

## Parts

| Part | Qty | Flat size (mm) | Joins |
|---|---|---|---|
| Fascia | 1 | 250 × 293 | Box joints to both sides and the top. It carries both openings and the dial-plate bolt holes. |
| Side | 2 | 275 × 289 | Box joints to the fascia, top, base and rear. Slots take the cage decks. Access slots reach the chassis screws. |
| Base | 1 | 250 × 295 | Box joints to both sides and the rear. It has a 15 mm plinth in front of the fascia. |
| Top | 1 | 250 × 211 | Box joints to the fascia and both sides |
| Rear brace | 1 | 250 × 90 | Box joints to both sides and the base |
| Cage deck | 2 | 250 × 140 | Tabs into the sides. Slots take the cheeks. One deck sits under the chassis and one above it. |
| Cage cheek | 2 | 140 × 111 | Tabs into both decks. Slots line up with the chassis's M5 bracket holes. |
| Dial plate, CrowPanel | 1 | 218 × 114 | Bolts on behind the climate opening. Two Ø48.4 push-fit holes. |
| Dial plate, Waveshare | 1 | 218 × 114 | Bolts on behind the climate opening. Two Ø66.6 × 2 mm recesses, each with a 40 × 30 cable hole. |

The decks and cheeks form a plywood double-DIN cage. It holds the chassis
with 0.5 mm clearance all round. The chassis is held the way it would be in
a car: by screws through the cage into its side bracket holes.

## How the joints work

The joints were drawn for a ¼ in cutter, which can't make a slot narrower
than 6.35 mm in a sheet about 5.2 mm thick. So no slot is cut to the sheet
thickness. The ⅛ in bit both stands are now cut with makes the same joints:

- **Corners are box joints.** The notches open onto the panel edge and are
  much wider than the cutter. The CAM adds a dogbone at every inside corner,
  so the fingers seat fully. There is 0.2 mm of clearance between fingers
  (`Design.fit`).
- **The cage uses offset slots.** Each slot is 7 mm wide. Each joint has two
  tabs, and their slots are offset to opposite sides. The first tab bears
  on one wall and the second on the other, so the panel is held with no play
  even though each slot is wider than the sheet. The slots run 3.5 mm past
  each end of their tab, to clear the cutter's corner radius. The fascia
  sets the depth: the cage butts against its back face.

The joints fit sheets from 5.0 to 5.4 mm thick as they are. **Measure your
sheet with calipers before you cut.** If it is outside that range, set
`Design.thk` and regenerate (see below). At 5.4 mm the box-joint fingers
finish 0.2 mm below the surface, and at 5.0 mm the cage slots have
0.4 mm of play.

## Cutting it

| Setting | Value |
|---|---|
| Tool | Makera ⅛ in single-flute O-flute **3.175 × 25 mm** (Essential Milling Bit Set) |
| FreeCAD tool | Tool 4 in the `Makera Essential Milling Bit Set` library: 25 mm cutting edge, carbide. Its 50 mm overall length is the library's assumption; Makera publishes none. |
| Collet | ⅛ in, gripping the **shank only**: about **27 mm** of bit showing. Never grip the flutes. |
| Makita RT0701C dial | **2** (12,000 rpm, tachometer-measured) |
| Cutting feed | 900 mm/min |
| Plunge feed | 300 mm/min |
| Chip load | 0.075 mm (0.003 in) per flute |
| Depth | 6.2 mm through: the sheet, plus 0.5 mm into the spoilboard, plus 0.5 mm for bed variation. Six passes of 1.03 mm. |
| Cutting time | About 110 minutes, plus rapids |

These are the settings this bit cut ½ in ply with on the LowRider. At
27 mm stick-out a ⅛ in bit bends easily (bending grows with the cube of
the overhang), so the passes stay light. If it chatters, lower
`CAM.feed_xy` rather than changing the dial: a higher dial speed with the
same feed makes smaller chips and more heat. Makera's 3.175 × 12 mm bit
(tool 1) sticks out only about 14 mm and clears a 6.2 mm cut too; to use
it, change `TOOLS` in `build_cam.py` and re-post.

**Setting up:**

1. **Sheet position.** Lay the sheet with its long side along machine Y and
   its corner at X0 Y0, as in `cam/nest.svg`. The parts start 10 mm in
   from the edges.
2. **Hold-down.** The parts have **no holding tabs**, so tape the whole
   sheet down: use painter's tape and CA glue, or double-sided tape under
   every part. The 10 mm margin round the edge is too narrow for screws.
   Small parts (the cheeks, the rear brace and the dial plates) come free
   on the last pass.
3. **Z0** is the top of the sheet at its highest point.
4. **Bed flatness.** The file cuts 0.5 mm below the lowest spot it expects,
   which is set by `CAM.surf_var` = 0.5 mm. If any spot of your bed is lower
   than that below Z0, raise `CAM.surf_var` and re-post. If it isn't,
   parts will stay attached there.
5. **Spindle.** Set the Makita dial to **2** and switch it on before you
   start the file. The file sends `M3 S12000`, which the Makita ignores.
   Switch it off when the file ends.

The file cuts in this order. First it pockets the two Waveshare knob
recesses (2 mm deep). Then it cuts every hole, slot and opening while the
parts are still held by the sheet around them. Last, it cuts the outlines.

**The files run on FluidNC as posted.** FluidNC rejects any line longer
than 127 characters, comments included, and a `(` inside a comment, and
either stops the job at once with ALARM:17. `bc.post()` wraps the header
comments at 120 characters and turns parentheses inside them into square
brackets, then scans every line of the written file and refuses to finish
if one breaks either rule. Post with `bc.post()`, and if you add header
text, add it through `_comment()`.

## Assembly

1. **Dry-fit everything first.** Sand off any fuzz the O-flute leaves on the
   top face before you test the joints.
2. **Cage.** Stand the two cheeks in the lower deck's slots, then put the
   upper deck on top. In each pair, one tab bears on one slot wall and the
   other on the opposite wall. The decks and cheeks are symmetric, so any
   way round fits.
3. **Lay one side flat** with its inside face up. Fit the cage deck tabs,
   the fascia's edge fingers, the top, the base and the rear brace into
   it. Push the cage forward until it touches the back of the fascia.
4. **Drop the second side on** and work it down over every tab and finger.
5. **Glue.** Once it all goes together, take it apart and glue it back
   together in the same order. Clamp the sides together and check that the
   fascia is square to the base before the glue sets.

**Fitting the Godwit enclosure.** Use two of the chassis's side bracket
pads per side, top and bottom rows (Z ±35 mm), in any of the six columns.
Slide the enclosure in through the double-DIN opening until its flange sits
on the fascia. Then reach through each side's access slots and drive an
**ST4.8 × 13 pan-head self-tapping screw with a washer** through the cheek
slot into each pad's Ø4.0 pilot.

**Dials.** Put the plate for your dial boards behind the climate opening.
Bolt it on with **4 × M5 × 20** (or M6) bolts, 8 washers and 4 nyloc nuts.
The holes are 8 mm, so the cutter can profile them; use the washers on both
faces.

- **CrowPanel:** push each dial through its Ø48.4 hole from the front until
  its knob ring stands proud of the fascia. The body is 48 mm across its
  whole length, so the plate holds it by friction. If it is loose, wrap a
  turn of tape round the body. The cable leaves from the back of the body.
- **Waveshare:** seat each knob in its 2 mm recess, fix it with
  double-sided foam tape, and run the cable through the 40 × 30 mm hole
  under it. The position of the knob's USB-C port wasn't known when this
  was drawn. Check that your cable can turn into that hole before you cut
  this plate. The hole size is set by `Design.ws_cw` and `Design.ws_ch`.

Route both dial cables back through the open back to the enclosure's dial
USB-A mount (a USB-A to USB-C cable for each dial).

### Printed dial housing

`GodwitDialHousing.FCStd` is a printed plate that takes the place of the
CrowPanel dial plate. It is the same 218 × 114 mm outline, with the same
four bolt holes at ±100 × ±48 mm from the centre of the climate opening.
The dials sit at ±52 mm, centred in the opening as on the plywood plate.

Each dial sits in a cradle copied from the printed desk enclosure
(`../TrailCurrentGodwitEnclosure.FCStd`, features `Enc_Cradle*`,
`Enc_Bore*` and `EncPlate_Holes`), which has been printed and fitted:

| | |
|---|---|
| Bore | Ø47, from the front face back to the lip, 12.9 mm deep |
| Cradle tube | Ø54 outside, ending 14.9 mm behind the front face |
| Back lip | 2 mm. It stops the dial and leaves the back open: three 4.5 × 7.84 windows for the MX1.25 sockets (USB, UART, I2C), a 2.65 × 12.4 slot for the FPC connector, two Ø3.35 holes over RESET and BOOT, and two Ø2.5 holes for the back screws |
| Plate | 4 mm. The desk enclosure's face was 3 mm; the bore and lip are measured from the front face, so the dial sits exactly as it did there |
| Bolt holes | Ø6.5, which takes M5 or M6 |

A 2 mm, 45° foot joins each tube to the plate.

**Printing.** Print it face down: the plate on the bed, the cradles
upward. The lips bridge the 47 mm bores, as they did on the desk
enclosure.

**Fitting.** Bolt the housing behind the climate opening with the same
4 × M5 × 20 bolts, washers and nyloc nuts as the plywood plate. Push each
dial into its bore from the front until it stops on the lip. Then plug
the cables in through the lip windows.

Every size is in the housing's own `Design` sheet. The stand values
(`cl_ap_w`, `cl_ap_h`, `pl_lip`, `dial_x`) are copied from this stand's
sheet, and the cradle values (`enc_*`, `lip_t`) from the desk enclosure's.
If either source changes, change them here too.

## Changing it

Every size is in the **Design** spreadsheet, and every feed, depth and nest
position is in the **CAM** spreadsheet. Each sketch vertex is bound to the
sheet, so changing the thickness, width, tilt or opening sizes moves the
joints with them. After a change, rebuild the parts, the CAM job and the
files:

```python
import sys; sys.path.insert(0, "/path/to/TrailCurrentGodwit/CAD/CenterStack")
import build_center_stack as cs, build_cam as bc
cs.use("din")                 # "din" = double-DIN stand, "dsi" = Waveshare 10.1" panel
doc = cs.start()
for p in cs.PARTS: cs.build_part(doc, p)
cs.build_assembly(doc); cs.add_refs(doc); cs.tidy(doc)
print(cs.check_fit(doc))      # no overlaps, every joint touching; din: 0.5 mm round the chassis, dsi: every clearance positive
bc.build_sheet()              # the CHECKS rows must all read True
bc.build_job()
print(bc.check_all(), bc.check_edges())   # check_all includes the pocket and part-spacing checks
print(bc.post())              # writes the G-code, one file per sheet, with the Makita dial in its name and header
bc.nest_dxf(); bc.nest_svg(); cs.export_step(doc)
```

Run them in that order. Each step is short, so FreeCAD stays responsive.
**Caliper the sheet first** and set `Design.thk` from the reading: every
joint and the cut depth follow it. For a one-off build from other stock,
put the values in `OVERRIDES` in `build_center_stack.py`, not in the
shared rows.
Use `bc.post()` rather than the Post Process button. The button writes
the same toolpath, but without the setup notes in the header.

**Adding or removing a row of the Design sheet** (a new parameter in the
script) moves the rows below it. FreeCAD rewrites every expression that
uses a moved alias, so `start()` wipes and re-lays the sheet when its
layout changes, and warns. After that warning, run the whole sequence
above. Rebuilding every part, the assembly and the CAM job regenerates
every expression from the script.

The number of fingers in each box joint is set in `JOINTS` at the top of
`build_center_stack.py`. Change those counts only with a rebuild.

## What has been checked

In the model:
- No two parts overlap.
- Every joint face touches its mate.
- The chassis has 0.5 mm clearance in the cage, and its flange sits on the
  fascia.
- All 12 of the chassis's M5 bracket holes line up with the cheek slots and
  the side access slots.
- Every sketch is fully constrained.

In the toolpath:
- The cutter centre passes within one radius of all 14,880 points sampled
  1 mm apart along every part edge, and nowhere else cuts into a part
  except the dogbones.
- All 232 inside corners are cleared.
- Every part is at least 8 mm from its neighbours, measured between the
  real outlines, and every cut stays on the sheet.
- The CAM tool carries the bit's real geometry (25 mm cutting edge), and
  the cut depth is less than the cutting edge.
- The G-code is metric. Every plunge runs at 300 mm/min, no rapid goes below
  the sheet surface, and the deepest cut is −6.2 mm. No line is longer than
  120 characters and no comment holds a parenthesis.

**Not yet done:** none of this has been cut. Simulate the file first. Then
cut one box-joint corner from scrap to check `fit` before you cut the
sheet.

## Variant: Waveshare 10.1" panel

The same stand, built for the Raspberry Pi 5 head unit with a Waveshare
[10.1-DSI-TOUCH-B](https://www.waveshare.com/10.1-dsi-touch-b.htm) panel.
The panel screws straight onto the front of the fascia, and the Pi rides
on the back of the panel. The climate opening and the dial plates are the
same as on the double-DIN stand.

![The panel stand](images/stand_dsi_iso.png)

![The fascia with the panel window and the four stud seats](images/fascia_dsi.png)

What changes from the double-DIN stand:

| Part | Change |
|---|---|
| Fascia | The double-DIN opening becomes a 200 × 115 mm window inside the panel's screw pattern. At each of the four screw positions there is a Ø8 × 1 mm stud seat in the front face, with a 3.4 mm hole through its centre. |
| Side | No deck slots and no screwdriver access slots |
| Cage decks, cage cheeks | Not used |
| Base, top, rear brace, dial plates | Same as the double-DIN stand |

### Cutting it

The whole stand is 8 parts from one 2 × 4 ft sheet, cut in **one file with
one bit**: the same ⅛ in bit as the double-DIN stand. A ¼ in cutter can't
make an M2.5 hole.

| | |
|---|---|
| Tool | Makera ⅛ in single-flute O-flute **3.175 × 25 mm**, tool 4, as in [Cutting it](#cutting-it) |
| Collet | ⅛ in, gripping the **shank only**: about **27 mm** of bit showing |
| Makita dial | **2** (12,000 rpm) |
| Feed | 900 mm/min, 300 mm/min plunge (0.075 mm chip load) |
| Depth | 6.2 mm, as above, in six 1.03 mm passes. The 1 mm stud seats take one pass and the 2 mm knob recesses two. |
| Screw holes | 3.4 mm, just bigger than the bit. The hole-and-slot pass cuts them, like any other hole. |
| Time | about 71 minutes of cutting |

Set up the sheet as above (long side along Y, corner at X0 Y0, taped down,
Z0 on the top of the sheet at its highest point), set dial 2, switch the
router on and run the file. It cuts the stud seats and the knob recesses
first, then the holes and openings, then the outlines.

**First time with this bit:** run the file once in the air (Z0 set about
10 mm above the sheet) and watch the path. Then cut a dial plate from
scrap at 70–80 % feed override and listen for chatter before you cut the
sheet. A proper ⅛ in collet runs truer than a sleeve in the ¼ in collet,
and runout loads a single-flute bit unevenly. The same goes for the
double-DIN file.

### The panel

All sizes come from Waveshare's outline drawing on the product page. They
are in the **Design** sheet as the `dsp_*` rows.

| | |
|---|---|
| Glass | 245.8 × 153.58 mm. The fascia face is 250 mm wide, so the glass covers it with 2.1 mm to spare each side. |
| Glass centre | 214 mm up the face (`Design.v_dsp`). This leaves 4.2 mm of fascia above the glass and 5.2 mm between the glass and the dial-plate bolt washers. |
| Screws | Four M2.5, on a 218 × 133 mm pattern. The pattern is centred in the panel's metal back frame, not on the glass: it sits 2.6 mm right of the glass centre (seen from the front) and 0.29 mm above it. |
| Window | 200 × 115 mm, 9 mm in from each screw. It clears the connector board, the DSI cable and the Pi's standoffs. A Pi 5 (85 × 56 mm) passes through it, so the panel and the Pi lift off together. |

**Before you cut, check two things on your panel:**

1. **The screw positions.** The 2.6 mm offset was read off a picture, not a
   CAD file. Measure from the glass edges to the four screws with calipers.
   If your panel differs, change the `dsp_*` rows and regenerate.
2. **Which way up it goes.** The screw pattern assumes the panel's connector
   board (where the DSI ribbon plugs in) is **left of centre, seen from the
   front**. Turned the other way up, the screws move 5.2 mm sideways. If the
   picture comes out upside down this way round, build the image with
   `GODWIT_DISPLAY_ROTATION = "270"`
   ([Settings you may need](../../os/docs/displays.md#settings-you-may-need))
   and flash it, rather than re-cutting the fascia.

### Fitting the panel

1. **Seat the panel.** The panel goes glass-out against the front of the
   fascia. The side view in the drawing shows the M2.5 studs
   standing about 4.2 mm off the panel's back. If yours do, they drop into
   the seats and locate the panel. If anything on the back stands taller
   than the studs, put a washer on each stud as a spacer so the panel does
   not rock.
2. **Screw it on from behind** with four **M2.5 × 8** screws and washers,
   through the 3.4 mm holes into the panel's studs. The fascia is clamped
   between the screw heads behind it and the panel in front. Check that a
   screw doesn't bottom out in its stud before you tighten it against the
   glass. The top two screws are 9 mm below the top panel, so reach them
   through the open back with a long, thin screwdriver (about 250 mm).
3. **Mount the Pi** on the panel's back with the four M2.5 × 25 pillars that
   come with it. Connect the DSI cable as in
   [`os/boards/rpi5/README.md`](../../os/boards/rpi5/README.md).
   Route power, the dial cables and the CAN cables in through the open back.

### Printed case for the RK3576 and the amplifier

`GodwitCenterStackCase.FCStd` is a 3D-printed, two-tier case that stands on
the base inside the panel variant. The reComputer RK3576 rides on top, high
enough for a 150 mm ribbon to reach the panel. The lower tier has mounts for
the amplifier, which can be fitted later. The case doesn't touch the stand's
sides, so it fits stands cut from 5.2 mm and 12.2 mm sheet.

![The case with the RK3576 and the amplifier fitted, and the sensor boards on the lid](images/stand_case_iso.png)

| Part | Size (mm) | What it does |
|---|---|---|
| Lower | 180 × 124 × 182 | Screws to the plywood base and holds the amplifier. Openings on all four sides let in air and cables. |
| Upper | 148 × 132 × 54 | Drops onto two front pins on the lower tier. Two rear screws hold it down. It carries the RK3576, ports facing the open back. |
| Lid | 170 × 103 × 8 | Carries the GNSS receiver, the IMU and the antenna connector, with slots over the heatsink fan |

**Check the ribbon before you print.** Hold the board with its underside
185 mm above the plywood base, ports to the back, and plug the ribbon into
the connector marked `J7 DSI` and into the panel. It needs one 45° fold. The
route is about 125 mm, worked out from photographs and drawings, so it is
an estimate. If the ribbon is tight or slack, change `Design.brd_z` and both
tiers follow. Raising it brings the lid closer to the panel. Check which
side the ribbon's contacts face at both ends too.

**Sensors on the lid.** The larger set of standoffs takes a SparkFun NEO-M9N
(u.FL version, holes 35.6 × 27.9 mm apart). The smaller set takes an Adafruit
BNO055: two of its pilots are slots, so both the original board (holes
21.6 × 15.2 mm) and the STEMMA QT one (20.3 × 15.2 mm) fit. The opening between
the boards is for their wires.

The u.FL to SMA adapter goes through the Ø6.5 hole in the tongue on the right
edge, threaded end down, held by its own washer and nut. It points down because
the stand's top slopes too low behind the case for a plug that points back.

**Printing.** Print every part as exported: the lower tier on its floor,
the upper tier on the underside of its deck, and the lid flat. None of them
is designed to need supports. The lower tier needs 182 mm of build height.

**Screws.** The case takes self-tapping screws straight into the plastic,
with no inserts:

| Where | Qty | Screw |
|---|---|---|
| Amplifier to the lower tier | 4 | ST2.9 × 8 |
| RK3576 to the upper tier | 4 | ST2.9 × 9.5 |
| Upper tier to the lower tier, from the back | 2 | ST2.9 × 9.5 |
| Lid | 4 | ST2.9 × 9.5 |
| NEO-M9N to the lid | 4 | ST2.9 × 6.5 |
| BNO055 to the lid | 4 | ST2.2 × 6.5 |
| Case to the base | 4 | 12.2 mm base: #8 × ½ in wood screws. 5.2 mm base: M4 bolts from underneath, with washers and nuts. |

**Fitting it:**

1. Bring the lower tier in through the back, lying down, and stand it up.
   Centre it side to side, with its back face 84 mm in from the back edge of
   the base.
2. Mark the base through the four Ø4.5 holes in the side feet. They are at
   164 × 88 mm centres. Take the case out, drill, and screw it down.
3. Fit the amplifier now, or later from above with the upper tier off. Its
   speaker terminals face the back.
4. Fit the sensor boards and the SMA adapter to the lid, and plug the adapter
   into the NEO-M9N.
5. Fit the RK3576 and the lid to the upper tier. Plug in the ribbon, lower
   the tier onto the pins and drive the two rear screws.

The ribbon doesn't power the panel. Its 5 V and ground come from the 40-pin
header, which faces the panel. The headphone jack faces the panel too, with
about 17 mm of room, so use a right-angle plug.

In the model, no two parts overlap and the case clears both stands. In the
12.2 mm stand the lid is 5.2 mm from the panel, and the printed dial housing
is 18 mm from the lower tier. **Not yet done:** the case hasn't been
assembled, and the screw lengths, ribbon route and sensor boards haven't been
tried on real parts.

### What has been checked

In the model:
- No two parts overlap, and nothing overlaps the panel or the Pi envelope.
  Moving the panel 0.5 mm into the fascia, or 60 mm down so the connector
  board lands on solid fascia, makes the check fail, so it works.
- Every joint face touches its mate, and the panel's studs touch the floors
  of their seats.
- The clearances listed above, and 4.2 mm of fascia between each stud seat
  and the side panel.
- Every sketch is fully constrained.

In the toolpath:
- All 9,274 edge points sampled are cut, nothing is gouged, and all 104
  inside corners are cleared. That includes the four screw holes, which
  are cut to the full 6.2 mm.
- The 1 mm stud seats and the 2 mm knob recesses each run as their own
  pocket operation at their own depth. Every point of each pocket floor is
  within the cutter's radius of the toolpath, and the toolpath never runs
  past a pocket's rim. A seat's floor is a ring round its screw hole,
  narrower than the bit, so the seat pass clears the whole Ø8 disc and the
  hole pass then cuts through the middle.
- The parts are at least 8 mm apart, measured between their real
  outlines, and every cut stays on the sheet.
- The G-code is metric and names only tool 4. Every downward move runs at
  300 mm/min, no rapid goes below the sheet surface, and the cuts reach
  −1, −2 and −6.2 mm. No line is longer than 120 characters and no comment
  holds a parenthesis.

**Not finished:** the Waveshare dial plate has no screw holes for the
knob yet, and its cable hole sits under the knob although the knob's USB-C
comes out of its side. The connector board's position and the Pi envelope
are approximate (read off the drawing). This 5.2 mm design has not been
cut yet.
