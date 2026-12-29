#!/usr/bin/env bash
# Write the Godwit image to an NVMe drive for a Seeed reComputer RK3588 or
# RK3576.
#
#   sudo boards/recomputer-rk/flash-recomputer.sh --board recomputer-rk3588 --device /dev/sdX
#   sudo boards/recomputer-rk/flash-recomputer.sh --board recomputer-rk3576 --check
#
# The drive is written in a USB NVMe enclosure on this computer, then fitted
# to the reComputer's M.2 slot. The reComputer boots it through Seeed's
# firmware, which this does not touch. Take the box's microSD card out first:
# the firmware starts from it when one is in.
#
# Options:
#   --board BOARD   recomputer-rk3588 or recomputer-rk3576 (FLASH_BOARD);
#                   takes the newest image from that board's build
#   --display NAME  take the newest build for this display: hdmi, dsi-7inch or
#                   dsi-10inch (default: the newest build of any)
#   --image FILE    .wic, .wic.bz2, .wic.xz or .wic.zst instead (FLASH_IMAGE)
#   --device DEV    the drive to write, a USB disk (FLASH_DEVICE). Without
#                   it, the USB disks are listed and you are asked for one.
#   --check         list the USB disks and stop
#   --yes           do not ask before writing
set -euo pipefail

TOP=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)

BOARD=${FLASH_BOARD:-}
DISPLAY_NAME=""
IMAGE=${FLASH_IMAGE:-}
DEVICE=${FLASH_DEVICE:-}
CHECK=0
ASSUME_YES=0

die() { echo "error: $*" >&2; exit 1; }

usage() { sed -n '2,23p' "$0" | sed 's/^# \{0,1\}//'; exit "${1:-0}"; }

while [ $# -gt 0 ]; do
    case "$1" in
        --board)   BOARD=${2:-};  shift 2 ;;
        --display) DISPLAY_NAME=${2:-}; shift 2 ;;
        --image)   IMAGE=${2:-};  shift 2 ;;
        --device)  DEVICE=${2:-}; shift 2 ;;
        --check)   CHECK=1; shift ;;
        --yes)     ASSUME_YES=1; shift ;;
        -h|--help) usage ;;
        *) echo "unknown option: $1" >&2; usage 1 ;;
    esac
done

[ "$(id -u)" -eq 0 ] || die "run with sudo (block device access)"

usb_disks() {
    lsblk -dnpo NAME,TRAN,TYPE | awk '$2=="usb" && $3=="disk" {print $1}'
}

if [ "$CHECK" -eq 1 ]; then
    disks=$(usb_disks)
    [ -n "$disks" ] || die "no USB disks attached"
    # shellcheck disable=SC2086
    lsblk -o NAME,SIZE,TRAN,MODEL,FSTYPE,LABEL $disks
    exit 0
fi

if [ -z "$IMAGE" ]; then
    case "$BOARD" in
        recomputer-rk3588|recomputer-rk3576) ;;
        "") die "choose the board: --board recomputer-rk3588 or --board recomputer-rk3576 (or FLASH_BOARD=...)" ;;
        *)  die "unknown board '$BOARD': recomputer-rk3588 or recomputer-rk3576" ;;
    esac
    DEPLOY=$TOP/agl/build-$BOARD/tmp/deploy/images/$BOARD
    IMAGE=$(ls -t "$DEPLOY"/godwit-image-"$BOARD"*"${DISPLAY_NAME:+-$DISPLAY_NAME}".rootfs*.wic* 2>/dev/null \
            | grep -Ev '\.(bmap|sha256sum)$' | head -1 || true)
    [ -n "$IMAGE" ] || die "no godwit-image${DISPLAY_NAME:+ for $DISPLAY_NAME} in $DEPLOY; build it, or pass --image"
fi
[ -f "$IMAGE" ] || die "image not found at $IMAGE"
# The deploy directory's unversioned names are symlinks, which zstd and xz
# refuse to read
IMAGE=$(readlink -f "$IMAGE")

if [ -z "$DEVICE" ]; then
    disks=$(usb_disks)
    [ -n "$disks" ] || die "no USB disks attached. Put the NVMe drive in a USB enclosure, or pass --device / FLASH_DEVICE"
    [ -t 0 ] || die "no --device given and no terminal to ask on; pass --device or FLASH_DEVICE"
    echo "USB disks:"
    # shellcheck disable=SC2086
    lsblk -o NAME,SIZE,TRAN,MODEL,FSTYPE,LABEL $disks
    echo
    read -rp "Drive to write (for example /dev/sdb): " DEVICE
fi

[ -b "$DEVICE" ] || die "$DEVICE is not a block device"
[ "$(lsblk -dno TYPE "$DEVICE")" = "disk" ] || die "$DEVICE is a partition; give the whole drive"
[ "$(lsblk -dno TRAN "$DEVICE")" = "usb" ] || die "$DEVICE is not a USB disk; refusing"

echo
lsblk -o NAME,SIZE,MODEL,FSTYPE,LABEL,MOUNTPOINTS "$DEVICE"
echo
echo "Image:  $IMAGE"
echo "Target: $DEVICE ($(lsblk -dno SIZE "$DEVICE"), $(lsblk -dno MODEL "$DEVICE"))"
if [ "$ASSUME_YES" -eq 0 ]; then
    read -rp "Erase everything on $DEVICE and write the image? [y/N] " ans
    [ "${ans,,}" = "y" ] || die "aborted"
fi

for part in $(lsblk -lnpo NAME "$DEVICE" | tail -n +2); do
    umount "$part" 2>/dev/null || true
done
[ -z "$(lsblk -lnpo MOUNTPOINTS "$DEVICE" | tr -d '[:space:]')" ] || die "$DEVICE is still mounted"

# Old partition tables and file system signatures go first, including a
# backup GPT at the end of the drive that the image would not overwrite
wipefs -a -q "$DEVICE"

case "$IMAGE" in
    *.wic.bz2) DECOMP=(bzip2 -dc) ;;
    *.wic.xz)  DECOMP=(xz -dc) ;;
    *.wic.zst) DECOMP=(zstd -dc) ;;
    *.wic)     DECOMP=(cat) ;;
    *) die "unknown image type: $IMAGE" ;;
esac

if command -v bmaptool >/dev/null && [ -f "${IMAGE%.*}.bmap" -o -f "$IMAGE.bmap" ]; then
    bmaptool copy "$IMAGE" "$DEVICE" || die "bmaptool failed; the drive may be partly written"
else
    # fullblock: reads from the pipe come back short, and with direct I/O
    # every short read would otherwise become its own small write
    "${DECOMP[@]}" "$IMAGE" | dd of="$DEVICE" bs=4M iflag=fullblock conv=fsync oflag=direct status=progress \
        || die "writing failed; the drive may be partly written"
fi
sync
partprobe "$DEVICE" 2>/dev/null || true
echo
lsblk -o NAME,SIZE,FSTYPE,LABEL,PARTLABEL "$DEVICE"
echo
echo "Done. Fit the drive to the reComputer's M.2 slot and power it on."
echo "First boot adds the data and maps partitions, then starts the HMI."
