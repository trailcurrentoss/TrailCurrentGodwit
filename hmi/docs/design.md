# HMI design targets

The rules a screen change in the head unit UI is checked against. They come
from the discussion in issue #11, which compares the UI with published driving
standards (NHTSA, ISO 15008, Euro NCAP, FMVSS and Google's car app rules).

Only what has been agreed is listed as a rule. Everything else is under
[Not decided yet](#not-decided-yet) and should not be built ahead of a decision.

## Every screen change

- Comes as its own pull request with mockups at the layout's real size,
  1024×600, in both the day and the night theme.
- Keeps the rules below. A change that needs to break one says so in the pull
  request, so the rule can be revisited rather than quietly worked around.

## Already in place

- Nothing on screen scrolls by itself. A station is named by a steady name or
  its call sign, never by scrolling RDS text.
- Typing, long lists and video are available in Park only.
- Volume and mute are on one physical knob, so they work without looking.

## Agreed

### Day and night follow the vehicle

Switching between the light and dark themes, and dimming at night, is driven by
a signal from the vehicle, such as the headlamp state on the CAN bus. That way
Godwit switches at the same moment as every other screen in the vehicle. A
light sensor of Godwit's own is not the preferred trigger, because it would not
stay in step with the vehicle's other displays.

The clock-based switch in Appearance › Auto stays until the vehicle signal is
available. How the transition itself looks (a cut or a fade) is decided once
the trigger is settled and compared with how factory screens behave, so Godwit
matches them.

### No automatic screen-off

The screen is never turned off automatically or by the system. A manual
screen-off toggle is acceptable. It sits on the left side of the main screen,
reachable without opening any submenu.

### Voice starts from a physical button

The voice assistant is started by a physical button: an existing steering wheel
button, or a button wired to a GPIO. There is no on-screen voice button. A
physical button works from any app and does not need the driver to look at the
screen. The wake word stays as well.

## Not decided yet

- **Panel sizes.** The smallest supported panel is provisionally 7 inches, not
  final until the enclosure has been fitted in a vehicle. Text sizes and touch
  target sizes are set once the supported panels are known, since panel size,
  resolution and quality drive them.
- **Viewing distance.** To be set as a typical eye-to-screen distance taken from
  published figures.
- **Seek buttons.** Moving them out of the ends of the drag-to-tune strip is
  acceptable in principle. The placement is decided from a mockup.
- **The Auto Dim at Night setting.** It depends on the vehicle signal above.
