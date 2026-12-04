#!/usr/bin/env python3
"""Draws the Ambient Lighting screen's colour wheel.

Hue runs clockwise from red at the top and saturation from white at the centre
to full colour at the edge, at full value: the same mapping as
hmi/src/tributary.h and AmbientApp.qml, so a point on the picture is the colour
that is sent. The edge is anti-aliased and the rest is transparent.

    python3 hmi/tools/art/colour_wheel.py hmi/assets/ambient/colour_wheel.png [size]

Needs numpy and Pillow. The default size, 760 px, is twice what the 1024x600
layout shows, so it stays sharp on a larger display.
"""
import sys

import numpy as np
from PIL import Image


def wheel(size):
    r = size / 2
    y, x = np.mgrid[0:size, 0:size].astype(np.float64) + 0.5
    dx, dy = x - r, y - r
    dist = np.hypot(dx, dy)
    hue = (np.degrees(np.arctan2(dx, -dy)) + 360) % 360 / 60
    sat = np.clip(dist / r, 0, 1)
    # hsv(h, s, 1), as Tributary::hsv does it
    c = sat
    xx = c * (1 - np.abs(hue % 2 - 1))
    m = 1 - c
    sector = np.floor(hue).astype(int) % 6
    zero = np.zeros_like(c)
    rgb = np.select(
        [sector[..., None] == k for k in range(6)],
        [np.stack(t, -1) for t in ((c, xx, zero), (xx, c, zero), (zero, c, xx),
                                   (zero, xx, c), (xx, zero, c), (c, zero, xx))])
    rgb = (rgb + m[..., None]) * 255
    alpha = np.clip(r - dist, 0, 1) * 255
    out = np.dstack([rgb, alpha]).round().astype(np.uint8)
    return Image.fromarray(out, "RGBA")


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    size = int(sys.argv[2]) if len(sys.argv) > 2 else 760
    wheel(size).save(sys.argv[1], optimize=True)
