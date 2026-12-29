#!/usr/bin/env bash
# Fetch AGL and create a build directory for one board.
#
#   scripts/setup.sh --board BOARD --display DISPLAY [AGL features...]
#
# BOARD is a folder in boards/ with a board.env (dragon-q6a, rpi-cm5, rpi5,
# recomputer-rk3588, recomputer-rk3576). Its board.env names the Yocto
# machine, the board's layer and the default AGL features. Boards can share
# one layer (both reComputers use boards/recomputer-rk).
#
# DISPLAY is the screen the image is for:
#   hdmi        an HDMI screen
#   dsi-7inch   a 7" 800x480 DSI touch panel like the original Raspberry Pi
#               Touch Display (Elecrow and others)
#   dsi-10inch  Waveshare's 10.1-DSI-TOUCH-B
# docs/displays.md has the parts, the wiring and what has been tested for
# every board and display. To build for another display, run this again with
# the same board and the new display: it changes that one setting, and the
# image for each display keeps its own name.
#
# Every board shares one AGL checkout (agl/) and gets its own build directory,
# agl/build-<machine>, or agl/build-<BUILD_NAME> when board.env sets one
# (two boards on the same machine, such as rpi-cm5 and rpi5).
#
# Then:  source agl/build-<machine or BUILD_NAME>/agl-init-build-env
#        bitbake godwit-image
#
# An existing build directory keeps its configuration; set AGL_SETUP_FORCE=1
# to regenerate it (this overwrites conf/local.conf and conf/site.conf).
#
# Settings come from scripts/dev.env (see dev.env.example), the environment,
# or a prompt on first run. All are optional; without them each build
# fetches and builds everything itself.
#   AGL_REPO_SEED       existing AGL checkout whose .repo is copied instead of
#                       cloning every layer again (same branch/manifest)
#   AGL_DL_DIR          shared BitBake download directory
#   AGL_SSTATE_DIR      shared BitBake shared-state cache
#   AGL_SSTATE_MIRROR   another build's sstate-cache, read only
set -euo pipefail

TOP=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
ENV_FILE=$TOP/scripts/dev.env
DISPLAYS="hdmi dsi-7inch dsi-10inch"

boards() { (cd "$TOP/boards" && for b in */board.env; do echo "${b%/board.env}"; done); }
usage() {
    sed -n '2,/^set -euo/p' "$0" | sed '$d; s/^# \{0,1\}//'
    echo
    echo "Boards:   $(boards | tr '\n' ' ')"
    echo "Displays: $DISPLAYS"
    exit "${1:-0}"
}

BOARD=""
DISPLAY_NAME=""
while [ $# -gt 0 ]; do
    case "$1" in
        --board)   [ $# -ge 2 ] || usage 1; BOARD=$2; shift 2 ;;
        --display) [ $# -ge 2 ] || usage 1; DISPLAY_NAME=$2; shift 2 ;;
        -h|--help) usage ;;
        -*)        echo "unknown option: $1" >&2; usage 1 ;;
        *)         break ;;
    esac
done
[ -n "$BOARD" ] || { echo "error: choose a board with --board" >&2; usage 1; }
BOARD_DIR=$TOP/boards/$BOARD
[ -f "$BOARD_DIR/board.env" ] || {
    echo "error: no board '$BOARD'. Boards: $(boards | tr '\n' ' ')" >&2; exit 1; }
if [ -n "$DISPLAY_NAME" ] && [[ " $DISPLAYS " != *" $DISPLAY_NAME "* ]]; then
    echo "error: no display '$DISPLAY_NAME'. Displays: $DISPLAYS" >&2; exit 1
fi
# shellcheck disable=SC1091
source "$BOARD_DIR/board.env"

# shellcheck disable=SC1090
[ -f "$ENV_FILE" ] && source "$ENV_FILE"

AGL_BRANCH=${AGL_BRANCH:-vimba}
AGL_MANIFEST=${AGL_MANIFEST:-vimba_22.0.0.xml}
AGL_DIR=${AGL_DIR:-$TOP/agl}
BUILD_DIR=build-${BUILD_NAME:-$MACHINE}
FEATURES=${*:-$FEATURES}
CONF=$AGL_DIR/$BUILD_DIR/conf

# conf/auto.conf holds the display (and the board's name, for the image's file
# name). BitBake reads it before local.conf.
write_display() {
    printf '%s\n' '# Written by scripts/setup.sh --display' \
        "GODWIT_BOARD = \"$BOARD\"" "GODWIT_DISPLAY = \"$DISPLAY_NAME\"" > "$CONF/auto.conf"
}
finish() {
    echo
    echo "Build directory ready for the $BOARD_NAME with the $DISPLAY_NAME display:"
    echo "  source $AGL_DIR/$BUILD_DIR/agl-init-build-env"
    echo "  bitbake godwit-image"
    echo "The image will be, in $AGL_DIR/$BUILD_DIR/tmp/deploy/images/$MACHINE:"
    echo "  godwit-image-$BOARD-$DISPLAY_NAME.rootfs.wic.zst"
    if [ "$DISPLAY_NAME" != hdmi ] && [ -n "${DISPLAY_NOTE:-}" ]; then
        printf '\nNOTE: %s\n' "$DISPLAY_NOTE"
    fi
}

if [ -z "$DISPLAY_NAME" ]; then
    # Keep the one this build directory has
    DISPLAY_NAME=$(sed -n 's/^GODWIT_DISPLAY = "\(.*\)"$/\1/p' "$CONF/auto.conf" 2>/dev/null || true)
    [ -n "$DISPLAY_NAME" ] || { echo "error: choose a display with --display: $DISPLAYS" >&2; exit 1; }
elif [ -f "$CONF/local.conf" ] && [ "${AGL_SETUP_FORCE:-0}" != 1 ]; then
    # Already set up: only the display changes
    write_display
    finish
    exit 0
fi

# First interactive run: ask for shared locations and offer to save them
if [ ! -f "$ENV_FILE" ] && [ -t 0 ] && [ -z "${AGL_DL_DIR+x}${AGL_SSTATE_DIR+x}${AGL_REPO_SEED+x}" ]; then
    echo "Reuse files from another AGL build? Leave blank to fetch everything."
    read -rp "  Existing AGL checkout to seed .repo from: " AGL_REPO_SEED
    read -rp "  Shared downloads directory (DL_DIR):       " AGL_DL_DIR
    read -rp "  Shared sstate-cache directory:             " AGL_SSTATE_DIR
    read -rp "  Read-only sstate-cache of another build:   " AGL_SSTATE_MIRROR
    read -rp "Save these to scripts/dev.env? [Y/n] " ans
    if [ "${ans,,}" != "n" ]; then
        (umask 077
         printf 'AGL_REPO_SEED=%q\nAGL_DL_DIR=%q\nAGL_SSTATE_DIR=%q\nAGL_SSTATE_MIRROR=%q\n' \
             "$AGL_REPO_SEED" "$AGL_DL_DIR" "$AGL_SSTATE_DIR" "$AGL_SSTATE_MIRROR" > "$ENV_FILE")
    fi
fi

REPO=$TOP/tools/repo
if [ ! -x "$REPO" ]; then
    mkdir -p "$TOP/tools"
    curl -fsSL https://storage.googleapis.com/git-repo-downloads/repo -o "$REPO"
    chmod +x "$REPO"
fi

mkdir -p "$AGL_DIR"
cd "$AGL_DIR"
if [ ! -d .repo ]; then
    if [ -n "${AGL_REPO_SEED:-}" ] && [ -d "$AGL_REPO_SEED/.repo" ]; then
        echo "Seeding .repo from $AGL_REPO_SEED"
        cp -a "$AGL_REPO_SEED/.repo" .repo
        "$REPO" init -b "$AGL_BRANCH" -m "$AGL_MANIFEST"
        # Check out from the copied objects first; the network sync below
        # then only fetches what changed.
        "$REPO" sync -l -j"$(nproc)"
    else
        "$REPO" init -u https://gerrit.automotivelinux.org/gerrit/AGL/AGL-repo \
            -b "$AGL_BRANCH" -m "$AGL_MANIFEST"
    fi
fi
"$REPO" sync -j"$(nproc)" --no-clone-bundle

# Every board's layer is linked, so their build directories can sit side by
# side in one checkout. meta-godwit finds the HMI source through its link.
# The link is named after the layer folder, so a shared layer
# (BSP_LAYER=../recomputer-rk/meta-recomputer-rk) is linked once.
for env in "$TOP"/boards/*/board.env; do
    layer=$(sed -n 's/^BSP_LAYER=//p' "$env")
    ln -sfn "$(cd "$(dirname "$env")/$layer" && pwd)" "$AGL_DIR/$(basename "$layer")"
done
ln -sfn "$TOP/meta-godwit" "$AGL_DIR/meta-godwit"

FORCE=()
[ "${AGL_SETUP_FORCE:-0}" = "1" ] && FORCE=(-f)
NEW=0
[ -f "$BUILD_DIR/conf/local.conf" ] || NEW=1

# aglsetup.sh is meant to be sourced and reads unset variables
set +eu
# shellcheck disable=SC1091
source meta-agl/scripts/aglsetup.sh "${FORCE[@]}" -m "$MACHINE" -b "$BUILD_DIR" $FEATURES
set -eu

# site.conf is generated per build directory and stays out of git. It is
# written for a new build directory or with AGL_SETUP_FORCE=1, so lines added
# to an existing one by hand are kept.
if [ "$NEW" = 1 ] || [ "${#FORCE[@]}" -gt 0 ] || [ ! -f conf/site.conf ]; then
    {
        echo "# Generated by scripts/setup.sh"
        [ -n "${AGL_DL_DIR:-}" ] && echo "DL_DIR = \"$AGL_DL_DIR\""
        [ -n "${AGL_SSTATE_DIR:-}" ] && echo "SSTATE_DIR = \"$AGL_SSTATE_DIR\""
        [ -n "${AGL_SSTATE_MIRROR:-}" ] && echo "SSTATE_MIRRORS += \"file://.* file://$AGL_SSTATE_MIRROR/PATH\""
        echo '# Delete each recipe'"'"'s work directory once it is packaged.'
        echo '# Cuts tmp/ from ~250 GB to well under 100 GB.'
        echo 'INHERIT += "rm_work"'
    } > conf/site.conf
fi

write_display
finish
