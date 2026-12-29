#!/bin/sh
# Makes the kernel's boot logo from a master SVG: ./build.sh [colour|white]
#
# The kernel takes a plain (ASCII) PPM of at most 224 colours. It is on black,
# like the console and the HMI's dark theme, and 600 pixels wide, which suits
# screens from 800x480 up. It is the right way up for landscape: fbcon=rotate:
# on the kernel command line, or the panel's rotation in the device tree, turns
# it for a panel mounted sideways.
#
# Needs Inkscape, ImageMagick and netpbm.
set -eu
cd "$(dirname "$0")"
style=${1:-colour}
out=boot-logo.ppm
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
# Through pipes: a sandboxed Inkscape cannot open files everywhere
inkscape --pipe --export-type=png --export-width=600 \
    --export-background=black --export-background-opacity=1 \
    --export-filename=- < "source/boot-logo-$style.svg" > "$tmp/logo.png" 2>/dev/null
convert "$tmp/logo.png" -alpha off +dither -colors 64 -depth 8 "ppm:$tmp/logo.raw"
pnmtoplainpnm "$tmp/logo.raw" > "$out"
identify -format '%f: %wx%h, %k colours\n' "$out"
