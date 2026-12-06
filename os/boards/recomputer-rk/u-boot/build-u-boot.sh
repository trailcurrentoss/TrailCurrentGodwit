#!/usr/bin/env bash
# Build Godwit's faster U-Boot for the Seeed reComputer RK3588 and package it
# for the box's SPI flash. See README.md in this folder for what it changes,
# how to test it from a microSD card and how to write it to the flash.
#
#   boards/recomputer-rk/u-boot/build-u-boot.sh --atf-from spi-backup.bin
#
# Options:
#   --atf-from FILE  a dump of the box's 16 MB SPI flash (cat /dev/mtd0ro), or
#                    a U-Boot FIT image (u-boot.itb). The ARM Trusted Firmware
#                    blobs are reused from it unchanged, checked against the
#                    SHA-256 sums stored in the FIT. Required.
#   --out DIR        where to write the results
#                    (default: agl/firmware/recomputer-rk3588)
#   --work DIR       where to fetch and build the sources
#                    (default: agl/u-boot-recomputer-rk3588)
#   --stock          build Seeed's U-Boot unchanged (no Godwit patch), to
#                    compare against the box's flash
#
# Needs git, make, gcc, bison, flex, python3, dtc/fdtget (device-tree-compiler),
# mkimage (u-boot-tools) and an aarch64 cross compiler (CROSS_COMPILE, default
# aarch64-linux-gnu-). Fetches two pinned commits from GitHub.
set -euo pipefail

HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
TOP=$(cd "$HERE/../../.." && pwd)

# Radxa's U-Boot, the commit Seeed's firmware was built from (its version
# string reads 2017.09_armbian-2017.09-S39cd-...).
RADXA_URL=https://github.com/radxa/u-boot.git
RADXA_REV=39cd993e5d6296635438e84f4576b3a9bf76f86e
# Armbian's build tree with Seeed's reComputer patches, the revision whose
# U-Boot device tree is byte-identical to the one in the box's flash
# (fix adc-keys threshold, SD card probe, and PCIe clock polarity, 23 Jun 2026).
ARMBIAN_URL=https://github.com/armbian/build.git
ARMBIAN_REV=b5f8dae9587a1d5aa10656cd5d8a737e55014a25
PATCH_DIR=patch/u-boot/legacy/u-boot-radxa-rk35xx
BOARD=recomputer-rk3588-devkit
# Host-tool patch for RK3566 naming: already upstream at RADXA_REV, and not
# needed for an RK3588.
SKIP_PATCHES="rk3566-Add-rk3566-to-soc-name.patch"

ATF_FROM=
OUT=$TOP/agl/firmware/recomputer-rk3588
WORK=$TOP/agl/u-boot-recomputer-rk3588
STOCK=0
export CROSS_COMPILE=${CROSS_COMPILE:-aarch64-linux-gnu-}
export ARCH=arm

die() { echo "error: $*" >&2; exit 1; }
usage() { sed -n '2,24p' "$0" | sed 's/^# \{0,1\}//'; exit "${1:-0}"; }

while [ $# -gt 0 ]; do
    case "$1" in
        --atf-from) ATF_FROM=${2:-}; shift 2 ;;
        --out)      OUT=${2:-};      shift 2 ;;
        --work)     WORK=${2:-};     shift 2 ;;
        --stock)    STOCK=1; shift ;;
        -h|--help)  usage 0 ;;
        *)          echo "unknown option: $1" >&2; usage 1 ;;
    esac
done

[ -n "$ATF_FROM" ] || die "--atf-from is required (a dump of the box's SPI flash, or a u-boot.itb)"
[ -f "$ATF_FROM" ] || die "not found: $ATF_FROM"
ATF_FROM=$(cd "$(dirname "$ATF_FROM")" && pwd)/$(basename "$ATF_FROM")
for t in git make python3 dtc fdtget mkimage "${CROSS_COMPILE}gcc"; do
    command -v "$t" >/dev/null || die "missing tool: $t"
done

mkdir -p "$WORK" "$OUT"

echo "== 1. Radxa U-Boot at $RADXA_REV"
rm -rf "$WORK/u-boot"
git init -q "$WORK/u-boot"
git -C "$WORK/u-boot" fetch -q --depth 1 "$RADXA_URL" "$RADXA_REV"
git -C "$WORK/u-boot" checkout -q FETCH_HEAD

echo "== 2. Seeed's patches from Armbian at $ARMBIAN_REV"
if ! git -C "$WORK/armbian" cat-file -e "$ARMBIAN_REV^{commit}" 2>/dev/null; then
    rm -rf "$WORK/armbian"
    git init -q "$WORK/armbian"
    git -C "$WORK/armbian" fetch -q --depth 1 --filter=blob:none "$ARMBIAN_URL" "$ARMBIAN_REV"
fi
armbian_show() { git -C "$WORK/armbian" show "$ARMBIAN_REV:$PATCH_DIR/$1"; }
PATCHES=$(git -C "$WORK/armbian" ls-tree --name-only "$ARMBIAN_REV" "$PATCH_DIR/" "$PATCH_DIR/board_$BOARD/" \
    | grep '\.patch$' | sed "s|^$PATCH_DIR/||" | sort -t/ -k2)
for p in $PATCHES; do
    case " $SKIP_PATCHES " in *" $(basename "$p") "*) echo "   skip  $p"; continue ;; esac
    armbian_show "$p" | git -C "$WORK/u-boot" apply --whitespace=nowarn -
    echo "   apply $p"
done
armbian_show "defconfig/${BOARD}_defconfig" > "$WORK/u-boot/configs/${BOARD}_defconfig"
armbian_show "dt/rk3588-$BOARD.dts" > "$WORK/u-boot/arch/arm/dts/rk3588-$BOARD.dts"

if [ "$STOCK" = 0 ]; then
    echo "== 3. Godwit boot-speed patch"
    git -C "$WORK/u-boot" apply "$HERE/0001-godwit-boot-speed-rk3588.patch"
    NAME=godwit
else
    echo "== 3. (stock build, no Godwit patch)"
    NAME=stock
fi

echo "== 4. Build"
make -C "$WORK/u-boot" -s "${BOARD}_defconfig"
make -C "$WORK/u-boot" -s -j"$(nproc)" u-boot-nodtb.bin u-boot.dtb

echo "== 5. Package with the box's ARM Trusted Firmware"
PKG=$WORK/fit-$NAME
rm -rf "$PKG"; mkdir -p "$PKG"
cp "$WORK/u-boot/u-boot-nodtb.bin" "$WORK/u-boot/u-boot.dtb" "$PKG/"
python3 - "$ATF_FROM" "$PKG" <<'PY'
import hashlib, struct, subprocess, sys
src, pkg = sys.argv[1], sys.argv[2]
data = open(src, 'rb').read()
# A 16 MB SPI dump holds the FIT at 0x800000 (sector 0x4000); a bare FIT starts at 0.
base = 0x800000 if len(data) == 16 * 1024 * 1024 else 0
fit = data[base:]
assert fit[:4] == b'\xd0\x0d\xfe\xed', 'no FIT found in %s' % src
open(pkg + '/source.itb', 'wb').write(fit[:struct.unpack('>I', fit[4:8])[0]])
# External data starts after the FIT header, aligned to 512 bytes.
ext = (struct.unpack('>I', fit[4:8])[0] + 0x1ff) & ~0x1ff
def get(node, prop, fmt='x'):
    return subprocess.check_output(['fdtget', '-t', fmt, pkg + '/source.itb', node, prop], text=True).split()
end = 0
for name in ('atf-1', 'atf-2', 'atf-3'):
    off = int(get('/images/' + name, 'data-offset')[0], 16)
    size = int(get('/images/' + name, 'data-size')[0], 16)
    want = bytes(int(b, 16) for b in get('/images/%s/hash' % name, 'value', 'bx'))
    blob = fit[ext + off: ext + off + size]
    assert hashlib.sha256(blob).digest() == want, name + ': SHA-256 does not match the FIT'
    open('%s/%s.bin' % (pkg, name), 'wb').write(blob)
    print('   %s  %d bytes  sha256 %s' % (name, size, want.hex()[:16]))
# The old image's extent, so the new one can be padded over all of it.
for n in subprocess.check_output(['fdtget', '-l', pkg + '/source.itb', '/images'], text=True).split():
    end = max(end, ext + int(get('/images/' + n, 'data-offset')[0], 16) + int(get('/images/' + n, 'data-size')[0], 16))
open(pkg + '/old-extent', 'w').write(str(end))
PY
cat > "$PKG/u-boot.its" <<'ITS'
/dts-v1/;
/ {
	description = "FIT Image with ATF/U-Boot";
	#address-cells = <1>;
	images {
		uboot {
			description = "U-Boot"; data = /incbin/("u-boot-nodtb.bin");
			type = "standalone"; arch = "arm64"; os = "U-Boot"; compression = "none";
			load = <0x00200000>;
			hash { algo = "sha256"; };
		};
		atf-1 {
			description = "ARM Trusted Firmware"; data = /incbin/("atf-1.bin");
			type = "firmware"; arch = "arm64"; os = "arm-trusted-firmware"; compression = "none";
			load = <0x00040000>;
			hash { algo = "sha256"; };
		};
		atf-2 {
			description = "ARM Trusted Firmware"; data = /incbin/("atf-2.bin");
			type = "firmware"; arch = "arm64"; os = "arm-trusted-firmware"; compression = "none";
			load = <0xff100000>;
			hash { algo = "sha256"; };
		};
		atf-3 {
			description = "ARM Trusted Firmware"; data = /incbin/("atf-3.bin");
			type = "firmware"; arch = "arm64"; os = "arm-trusted-firmware"; compression = "none";
			load = <0x000f0000>;
			hash { algo = "sha256"; };
		};
		fdt {
			description = "U-Boot dtb"; data = /incbin/("u-boot.dtb");
			type = "flat_dt"; arch = "arm64"; compression = "none";
			hash { algo = "sha256"; };
		};
	};
	configurations {
		default = "conf";
		conf {
			description = "rk3588-recomputer-rk3588-devkit";
			rollback-index = <0x0>;
			firmware = "atf-1";
			loadables = "uboot", "atf-2", "atf-3";
			fdt = "fdt";
		};
	};
};
ITS
(cd "$PKG" && mkimage -f u-boot.its -E -B 0x200 u-boot.itb >/dev/null)

# The SPI flash area from 0x800000: the new image, padded with 0xff (erased
# flash) to cover the old one too, rounded up to the 4 KB erase block.
python3 - "$PKG" <<'PY'
import sys
pkg = sys.argv[1]
itb = open(pkg + '/u-boot.itb', 'rb').read()
n = max(len(itb), int(open(pkg + '/old-extent').read()))
n = (n + 0xfff) & ~0xfff
open(pkg + '/spi-region.bin', 'wb').write(itb + b'\xff' * (n - len(itb)))
print('   region %d bytes (%d blocks of 4 KB)' % (n, n // 4096))
PY

cp "$PKG/u-boot.itb" "$OUT/u-boot-$NAME.itb"
cp "$PKG/spi-region.bin" "$OUT/u-boot-$NAME-spi-region.bin"
cp "$WORK/u-boot/u-boot.dtb" "$OUT/u-boot-$NAME.dtb"
echo "== Done"
(cd "$OUT" && sha256sum "u-boot-$NAME.itb" "u-boot-$NAME-spi-region.bin" "u-boot-$NAME.dtb")
echo "Next: README.md, 'Test from a microSD card' and 'Write it to the SPI flash'."
