# Ambient Lighting art

| File | What it is | Made with |
|---|---|---|
| `colour_wheel.png` | The colour wheel the user picks from: hue clockwise from red at the top, white at the centre, full colour at the edge, at full brightness. One picture serves both themes, because it shows the colours that are sent | `hmi/tools/art/colour_wheel.py` |

The wheel uses the same hue and saturation mapping as `hmi/src/tributary.h`
and `qml/apps/AmbientApp.qml`, so wherever a finger lands, that is the colour
the strip is sent. Change one and the others must change with it. To make it
again:

```sh
python3 hmi/tools/art/colour_wheel.py hmi/assets/ambient/colour_wheel.png
```

It is 760 px across, twice what the 1024×600 layout shows, so it stays sharp
on a larger display.
