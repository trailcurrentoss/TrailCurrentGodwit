# Mounting the computer board in the double-DIN enclosure

The double-DIN enclosure (`CAD/DoubleDin/`) takes any of four computer boards
on its upper tray:

| Board | Hole pattern | How it mounts |
|---|---|---|
| Radxa Dragon Q6A | 58 × 49 mm (Pi pattern) | on two rails, 6 mm standoffs |
| Raspberry Pi 5 | 58 × 49 mm | the same as the Q6A |
| Seeed reComputer RK3588 | 108.8 × 62.4 mm | bare board on two rails, 4 mm standoffs |
| Seeed reComputer RK3576 | 108.8 × 62.4 mm | the same as the RK3588 |

The tray, rails and chassis are the same for every board. Only where the
rails sit and how tall the standoffs are change.

Directions on this page are as seen from the front of the unit, looking at
the screen: **front** is the bezel, **rear** is the rear plate with the
connectors, and **left** and **right** are your left and right.

## How the mounting system works

The upper tray has rows of slots running left to right, one row every 10 mm
from front to rear. A board doesn't screw to the tray directly; it sits on
two **rails**:

- A rail is a printed bar, 12 mm wide and 6 mm tall, running front to rear.
  It bolts to the tray with an M3 × 10 socket head at each end, into an M3
  nut under the tray. The bolts sit in tray slots, so the rail slides left
  and right before you tighten it.
- Each rail has its own slot running front to rear. A brass M2.5
  female-to-female standoff stands anywhere along that slot, held by an M2.5
  pan-head screw coming up from the rail's underside channel.
- The board's own screws go down through its mounting holes into the tops of
  the standoffs.

Bolt every rail with its front bolt in the **1st slot row** (nearest the
front) and its rear bolt in the **11th row**. The standoff slot then runs
from 10 mm to 100 mm along the rail.

## Hardware per board

| | Dragon Q6A / Pi 5 | reComputer RK3588 / RK3576 |
|---|---|---|
| Rails | 2 | 2 |
| Rail bolts | 4 × M3 × 10 socket head + 4 × M3 nut | 4 × M3 × 10 socket head + 4 × M3 nut |
| Standoffs | 4 × M2.5 × 6 F–F | 4 × M2.5 × 4 F–F |
| Screws up from the rail | 4 × M2.5 × 6 pan head | 4 × M2.5 × **5** pan head |
| Screws down through the board | 4 × M2.5 × 4 pan head | 4 × M2.5 × 4 pan head |

On the reComputer, use M2.5 × 5 screws from below, not × 6. A × 6 screw
reaches 2.5 mm into the 4 mm standoff, and the board screw from above would
meet it. The × 5 leaves 0.1 mm between them.

The reComputer's mounting holes are 3.25 mm, so M2.5 screws pass with room
to spare.

## Dragon Q6A or Raspberry Pi 5

1. Fit the four 6 mm standoffs to the board with the M2.5 × 4 screws.
2. Place the two rails on the tray, roughly 58 mm apart, both on the left
   half: one about 76.5 mm left of centre, the other about 18.5 mm left of
   centre. Bolt them loosely in rows 1 and 11.
3. Lower the board onto the rails with its **HDMI edge to the front** and its
   USB and Ethernet ports toward the centre of the unit. The board's front
   edge sits about 9 mm behind the tray's front edge.
4. Slide the rails left or right and the standoffs along the rail slots until
   all four line up, then screw them from below with the M2.5 × 6 screws.
5. Tighten the rail bolts.

The board's tallest port tops out about 15 mm below the lid.

With this layout the left rail runs over the upper tray's front-left wire
notch, so three of the four notches are usable (see
[Wiring between the decks](#wiring-between-the-decks)).

## Seeed reComputer RK3588 or RK3576

Both reComputers are mounted **as bare boards**. Seeed's case
(122 × 92 × 54.6 mm) is too tall for either deck, so the board comes out of
it.

1. **Take the board out of its case.** Keep the stock heatsink and fan on the
   board and the SSD in its slot. The two boards share the same outline
   (115 × 85 mm), holes and heights, so everything below applies to both.
2. **Fit the four 4 mm standoffs** to the board with the M2.5 × 4 screws.
3. **Place the two rails** 108.8 mm apart, one on each side of the centre
   line (54.4 mm left and 54.4 mm right). Bolt them loosely in rows 1 and 11.
4. **Turn the board so its I/O edge faces the rear**: the RJ45, HDMI and
   USB-A ports point at the rear plate, and the 40-pin header is at the front.
   The two USB-A stacks end up on the left and the DC jack on the right. The
   board's front edge sits about 8 mm behind the tray's front edge.
5. **Line up and screw from below** with the M2.5 × 5 screws, then tighten the
   rail bolts. The front standoffs sit 2 mm inside the front end of the rail
   slots, and the rear ones about 62 mm behind them.

Facing the I/O to the rear leaves room for plugs. The extension cables from
the rear-plate USB-A mounts plug straight into the board's USB-A ports.

### The buck converter

In the Q6A layout the buck converter is zip-tied to the upper tray at about
30–60 mm right of centre, 52–70 mm behind the bezel's front face. With a
reComputer, that spot is under the board and its right-hand rail. The
reComputer runs from 9–19 V directly through its DC jack. Either leave the
buck converter out, or zip-tie it somewhere clear of the board and rails if
you still need 5 V for something else.

### Clearances (reComputer)

| Measurement | Value |
|---|---|
| Board bottom above the upper tray's top | 10 mm (6 mm rail + 4 mm standoff) |
| Lowest part under the board above the tray | 2.25 mm |
| Fan top below the lid | 4.65 mm |
| Board edges inside the wire notches | about 14.5 mm each side |

These come from calipered heights: 28.25 mm from the top of the board to the
top of the fan, 7.75 mm of parts underneath, and 16.52 mm to the top of the
tallest I/O connector.

## Wiring between the decks

Wires pass between the upper and lower decks through four notches in the
upper tray's long edges, one near the front and one near the rear on each
side. Each notch is 14 × 28 mm, leaving about 10 × 28 mm clear beside the
tray's support strips on the chassis wall, enough for a JST plug or a small
bundle.

- The **front pair** is centred about 27 mm behind the inside front of the
  chassis.
- The **rear pair** starts just behind the ends of the rails and stops at the
  rear plate's corner posts.

Typical runs: power and CAN from the Deutsch connectors on the lower deck up
to the computer, and line-level audio from the computer down to the
amplifier.

| Board | Usable notches |
|---|---|
| Dragon Q6A / Pi 5 | 3 (the left rail covers the front-left one) |
| reComputer RK3588 / RK3576 | all 4 |

## Where the details live

- `CAD/DoubleDin/README.md`: the enclosure, its parts, hardware and
  print checks.
- `CAD/DoubleDin/build_double_din.py`: the `Design` sheet values behind every
  number here. `pi_x0`, `pi_y0` and `pi_so` set the Q6A/Pi position;
  `rc_y`, `rc_so` and `rc_hpx` the reComputer's; `wire_*` the notches.
- In the FreeCAD model (`GodwitDoubleDin.FCStd`) the Q6A is shown by
  default. The reComputer layout is in the hidden group `Variant_ReComputer`.
- The reComputer board models (measured envelopes for fit checks) are in the
  shared TrailCurrent CAD files, `SeeedReComputerRK`, with a note of where
  each dimension came from.
