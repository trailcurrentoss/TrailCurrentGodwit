#!/usr/bin/env bash
# Build Godwit's faster U-Boot for a Seeed reComputer RK3588 or RK3576 and
# package it for the box's SPI flash. See README.md in this folder for what it
# changes, how to test it from a microSD card and how to write it to the flash.
#
#   boards/recomputer-rk/u-boot/build-u-boot.sh --board recomputer-rk3588 \
#       --atf-from agl/firmware/recomputer-rk3588/spi-backup.bin
#
# Options:
#   --board BOARD    recomputer-rk3588 or recomputer-rk3576. Required.
#   --atf-from FILE  a dump of the box's 16 MB SPI flash (cat /dev/mtd0ro), or
#                    a U-Boot FIT image (u-boot.itb). Its layout and its ARM
#                    Trusted Firmware parts are reused unchanged, each checked
#                    against the SHA-256 stored in the FIT. Without it, U-Boot
#                    is built but not packaged.
#   --out DIR        where to write the results (default: agl/firmware/BOARD)
#   --work DIR       where to fetch and build the sources
#                    (default: agl/u-boot-BOARD)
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
# U-Boot device tree is byte-identical to the one in the RK3588's flash
# (fix adc-keys threshold, SD card probe, and PCIe clock polarity, 23 Jun 2026).
ARMBIAN_URL=https://github.com/armbian/build.git
ARMBIAN_REV=b5f8dae9587a1d5aa10656cd5d8a737e55014a25
PATCH_DIR=patch/u-boot/legacy/u-boot-radxa-rk35xx
# Host-tool patch for RK3566 naming: already upstream at RADXA_REV, and not
# needed for these boards.
SKIP_PATCHES="rk3566-Add-rk3566-to-soc-name.patch"

BOARD=
ATF_FROM=
OUT=
WORK=
STOCK=0
export CROSS_COMPILE=${CROSS_COMPILE:-aarch64-linux-gnu-}
export ARCH=arm

die() { echo "error: $*" >&2; exit 1; }
usage() { sed -n '2,26p' "$0" | sed 's/^# \{0,1\}//'; exit "${1:-0}"; }

while [ $# -gt 0 ]; do
    case "$1" in
        --board)    BOARD=${2:-};    shift 2 ;;
        --atf-from) ATF_FROM=${2:-}; shift 2 ;;
        --out)      OUT=${2:-};      shift 2 ;;
        --work)     WORK=${2:-};     shift 2 ;;
        --stock)    STOCK=1; shift ;;
        -h|--help)  usage 0 ;;
        *)          echo "unknown option: $1" >&2; usage 1 ;;
    esac
done

case "$BOARD" in
    recomputer-rk3588|recomputer-rk3576) ;;
    "") die "--board is required (recomputer-rk3588 or recomputer-rk3576)" ;;
    *)  die "unknown board: $BOARD" ;;
esac
SOC=${BOARD#recomputer-}
ABOARD=$BOARD-devkit                 # Armbian's and Seeed's name for it
GODWIT_PATCH=$HERE/0001-godwit-boot-speed-$SOC.patch
OUT=${OUT:-$TOP/agl/firmware/$BOARD}
WORK=${WORK:-$TOP/agl/u-boot-$BOARD}

if [ -n "$ATF_FROM" ]; then
    [ -f "$ATF_FROM" ] || die "not found: $ATF_FROM"
    ATF_FROM=$(cd "$(dirname "$ATF_FROM")" && pwd)/$(basename "$ATF_FROM")
fi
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
PATCHES=$(git -C "$WORK/armbian" ls-tree --name-only "$ARMBIAN_REV" "$PATCH_DIR/" "$PATCH_DIR/board_$ABOARD/" \
    | grep '\.patch$' | sed "s|^$PATCH_DIR/||" | sort -t/ -k2)
for p in $PATCHES; do
    case " $SKIP_PATCHES " in *" $(basename "$p") "*) echo "   skip  $p"; continue ;; esac
    armbian_show "$p" | git -C "$WORK/u-boot" apply --whitespace=nowarn -
    echo "   apply $p"
done
armbian_show "defconfig/${ABOARD}_defconfig" > "$WORK/u-boot/configs/${ABOARD}_defconfig"
armbian_show "dt/$SOC-$ABOARD.dts" > "$WORK/u-boot/arch/arm/dts/$SOC-$ABOARD.dts"

if [ "$STOCK" = 0 ]; then
    echo "== 3. Godwit boot-speed patch ($(basename "$GODWIT_PATCH"))"
    git -C "$WORK/u-boot" apply "$GODWIT_PATCH"
    NAME=godwit
else
    echo "== 3. (stock build, no Godwit patch)"
    NAME=stock
fi

echo "== 4. Build"
make -C "$WORK/u-boot" -s "${ABOARD}_defconfig"
make -C "$WORK/u-boot" -s -j"$(nproc)" u-boot-nodtb.bin u-boot.dtb
cp "$WORK/u-boot/u-boot.dtb" "$OUT/u-boot-$NAME.dtb"

if [ -z "$ATF_FROM" ]; then
    echo "== Done (built only; give --atf-from to package it for the flash)"
    exit 0
fi

echo "== 5. Package with the box's ARM Trusted Firmware"
PKG=$WORK/fit-$NAME
rm -rf "$PKG"; mkdir -p "$PKG"
cp "$WORK/u-boot/u-boot-nodtb.bin" "$WORK/u-boot/u-boot.dtb" "$PKG/"
# Rebuild the box's own FIT layout: every image and the default configuration
# are copied from it, with U-Boot and its device tree replaced by the new ones.
python3 - "$ATF_FROM" "$PKG" <<'PY'
import hashlib, struct, subprocess, sys
src, pkg = sys.argv[1], sys.argv[2]
data = open(src, 'rb').read()
# A 16 MB SPI dump holds the FIT at 0x800000 (sector 0x4000); a bare FIT starts at 0.
base = 0x800000 if len(data) == 16 * 1024 * 1024 else 0
fit = data[base:]
assert fit[:4] == b'\xd0\x0d\xfe\xed', 'no FIT found in %s' % src
size = struct.unpack('>I', fit[4:8])[0]
itb = pkg + '/source.itb'
open(itb, 'wb').write(fit[:size])
ext = (size + 0x1ff) & ~0x1ff          # external data starts 512-byte aligned

def get(node, prop, fmt='s'):
    r = subprocess.run(['fdtget', '-t', fmt, itb, node, prop], capture_output=True, text=True)
    return r.stdout.split() if r.returncode == 0 else None
def lst(node):
    return subprocess.check_output(['fdtget', '-l', itb, node], text=True).split()

images, end = [], 0
for name in lst('/images'):
    n = '/images/' + name
    off, sz = int(get(n, 'data-offset', 'x')[0], 16), int(get(n, 'data-size', 'x')[0], 16)
    end = max(end, ext + off + sz)
    props = {}
    for p in ('description', 'type', 'arch', 'os', 'compression'):
        v = subprocess.run(['fdtget', itb, n, p], capture_output=True, text=True)
        if v.returncode == 0:
            props[p] = v.stdout.strip()
    for p in ('load', 'entry'):
        v = get(n, p, 'x')
        if v:
            props[p] = '<%s>' % ' '.join('0x' + x for x in v)
    if name == 'uboot':
        f = 'u-boot-nodtb.bin'
    elif name == 'fdt':
        f = 'u-boot.dtb'
    else:
        blob = fit[ext + off: ext + off + sz]
        want = bytes(int(b, 16) for b in get(n + '/hash', 'value', 'bx'))
        assert hashlib.sha256(blob).digest() == want, name + ': SHA-256 does not match the FIT'
        f = name + '.bin'
        open(pkg + '/' + f, 'wb').write(blob)
        print('   %-8s %7d bytes  sha256 %s (reused)' % (name, sz, want.hex()[:16]))
    images.append((name, f, props))

conf = lst('/configurations')[0] if lst('/configurations') else 'conf'
default = subprocess.run(['fdtget', itb, '/configurations', 'default'], capture_output=True, text=True).stdout.strip() or conf
cn = '/configurations/' + default
cprops = []
for p in ('description', 'firmware', 'fdt'):
    v = subprocess.run(['fdtget', itb, cn, p], capture_output=True, text=True)
    if v.returncode == 0:
        cprops.append('%s = "%s";' % (p, v.stdout.strip()))
v = get(cn, 'loadables')
if v:
    cprops.append('loadables = %s;' % ', '.join('"%s"' % x for x in v))
v = get(cn, 'rollback-index', 'x')
if v:
    cprops.append('rollback-index = <0x%s>;' % v[0])

its = ['/dts-v1/;', '/ {', '\tdescription = "FIT Image with ATF/U-Boot";', '\t#address-cells = <1>;', '\timages {']
for name, f, props in images:
    its.append('\t\t%s {' % name)
    its.append('\t\t\tdata = /incbin/("%s");' % f)
    for k, v in props.items():
        its.append('\t\t\t%s = %s;' % (k, v if v.startswith('<') else '"%s"' % v))
    its.append('\t\t\thash { algo = "sha256"; };')
    its.append('\t\t};')
its += ['\t};', '\tconfigurations {', '\t\tdefault = "%s";' % default, '\t\t%s {' % default]
its += ['\t\t\t' + c for c in cprops]
its += ['\t\t};', '\t};', '};']
open(pkg + '/u-boot.its', 'w').write('\n'.join(its) + '\n')
open(pkg + '/old-extent', 'w').write(str(end))
PY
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
echo "== Done"
(cd "$OUT" && sha256sum "u-boot-$NAME.itb" "u-boot-$NAME-spi-region.bin" "u-boot-$NAME.dtb")
echo "Next: README.md, 'Test from a microSD card' and 'Write it to the SPI flash'."
