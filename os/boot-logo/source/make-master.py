#!/usr/bin/env python3
"""Draws the boot logo masters, boot-logo-white.svg and boot-logo-colour.svg.

The TrailCurrent lockup in its outline form (the one on the shirts). The words
are Inter Bold turned into outlines, so the SVGs need no font. Needs fonttools:
    ./make-master.py path/to/Inter-Bold.otf
"""
import sys
from pathlib import Path

from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.transformPen import TransformPen
from fontTools.ttLib import TTFont

font = TTFont(sys.argv[1])
glyphs, cmap = font.getGlyphSet(), font.getBestCmap()
SIZE, BASE, X = 25.0, 27.6, 48.0
scale = SIZE / font["head"].unitsPerEm


def word(text, x):
    pen = SVGPathPen(glyphs, ntos=lambda v: f"{v:.3f}".rstrip("0").rstrip("."))
    for ch in text:
        g = glyphs[cmap[ord(ch)]]
        g.draw(TransformPen(pen, (scale, 0, 0, -scale, x, BASE)))
        x += g.width * scale
    return pen.getCommands(), x


trail, x = word("Trail", X)
current, x = word("Current", x)
top, bottom, pad = 2.0, 30.0, 1.6
view = f"{-pad} {top} {x + pad:.2f} {bottom - top}"


def svg(mountain, path, bolt, first, second):
    return f'''<svg xmlns="http://www.w3.org/2000/svg" viewBox="{view}">
  <g fill="none" stroke-linecap="round" stroke-linejoin="round">
    <path d="M0 28 L12 8 L18 16 L28 4 L38 28 Z" stroke="{mountain}" stroke-width="1.8"/>
    <path d="M4 26 Q10 22 14 24 Q20 27 24 22 Q28 17 34 20" stroke="{path}" stroke-width="2.5"/>
    <path d="M27 10 L30 16 L26 16 L29 24" stroke="{bolt}" stroke-width="1.8"/>
  </g>
  <path fill="{first}" d="{trail}"/>
  <path fill="{second}" d="{current}"/>
</svg>
'''


here = Path(__file__).parent
W = "#ffffff"
(here / "boot-logo-white.svg").write_text(svg(W, W, W, W, W))
(here / "boot-logo-colour.svg").write_text(svg("#52a441", "#52a441", "#74fe00", W, "#52a441"))
