SUMMARY = "Rockchip's 6.1 kernel for the Seeed reComputer RK3588-40 and RK3576-40"
DESCRIPTION = "Armbian's linux-rockchip (Rockchip's rk-6.1-rkr7.2 release), \
at the commit Seeed's meta-seeed-rockchip layer pins, with Seeed's board \
device trees and console fixes and Godwit's device tree on top. It carries \
the rknpu driver that the RKLLM runtime needs."

inherit kernel
require recipes-kernel/linux/linux-yocto.inc
require ${@bb.utils.contains('AGL_FEATURES', 'aglcore', 'recipes-kernel/linux/linux-yocto-agl.inc', '', d)}

LIC_FILES_CHKSUM = "file://COPYING;md5=6bc538ed5bd9a7fc9398086aedcd7e46"

KBRANCH = "rk-6.1-rkr7.2"
SRC_URI = " \
    git://github.com/armbian/linux-rockchip.git;protocol=https;branch=${KBRANCH};name=machine \
    file://seeed/recomputer-hardware.cfg \
    file://recomputer-yocto.cfg \
    file://recomputer-${RECOMPUTER_SOC}.cfg \
    file://seeed/0001-fiq-debugger-keep-console-on-break.patch \
    file://seeed/0002-fiq-debugger-console-thread-lost-wakeup.patch \
    file://seeed/0003-fiq-debugger-lossless-tty-wake.patch \
    file://seeed/0005-drm-getunique-guard-against-null-master.patch \
    file://0001-input-edt-ft5x06-poll-without-an-interrupt.patch \
    file://0002-drm-rockchip-vop2-align-rk3588-mipi-htimings-to-4-pixels.patch \
    file://seeed/${RECOMPUTER_SOC}-${RECOMPUTER_BOARD}.dts \
    file://seeed/${RECOMPUTER_BOARD}-cam.dtsi \
    file://${RECOMPUTER_SOC}-recomputer-${RECOMPUTER_SOC}-godwit.dts \
    ${@'file://${RECOMPUTER_SOC}-recomputer-${RECOMPUTER_DSI_PANEL}.dtsi' if d.getVar('RECOMPUTER_DSI_PANEL') else ''} \
"

# A DSI panel on the box's DSI connector, added to Godwit's device tree:
# dsi-7inch for a 7" 800x480 panel like the original Raspberry Pi Touch
# Display. Set by the recomputer-dsi-7inch feature; empty for HDMI only.
RECOMPUTER_DSI_PANEL ??= ""
# The commit meta-seeed-rockchip pins (README "Source pins")
SRCREV_machine = "5ef479b1070b9d74dcefce859826176ce0eb5fe1"

# Seeed's board device tree, as named in their layer and the vendor tree
RECOMPUTER_BOARD = "recomputer-${RECOMPUTER_SOC}-devkit"

# The repository carries many full kernel branches; fetch only this one
BB_GIT_SHALLOW = "1"
BB_GIT_SHALLOW_DEPTH = "1"

LINUX_VERSION = "6.1"
PV = "${LINUX_VERSION}+rkr7.2+git"
KERNEL_VERSION_SANITY_SKIP = "1"

# Rockchip's defconfig; alldefconfig keeps defaults for symbols it doesn't
# list (allnoconfig would turn off CONFIG_TTY, and the console with it)
KBUILD_DEFCONFIG = "rockchip_linux_defconfig"
KCONFIG_MODE = "--alldefconfig"

# These live in the linux-yocto kernel-cache, which this tree doesn't use
KERNEL_FEATURES:remove = "cfg/efi.scc cfg/fs/vfat.scc"

COMPATIBLE_MACHINE = "recomputer-rk"

# Seeed's board device trees replace the vendor tree's copies (theirs carry
# the RK3576 panfrost fixes and the RK3588 Bluetooth pin fix); Godwit's tree
# includes the board's and is added to the dtb list.
do_configure:prepend() {
    dts=${S}/arch/arm64/boot/dts/rockchip
    install -m 0644 ${UNPACKDIR}/seeed/${RECOMPUTER_SOC}-${RECOMPUTER_BOARD}.dts $dts/
    install -m 0644 ${UNPACKDIR}/seeed/${RECOMPUTER_BOARD}-cam.dtsi $dts/
    install -m 0644 ${UNPACKDIR}/${RECOMPUTER_SOC}-recomputer-${RECOMPUTER_SOC}-godwit.dts $dts/
    if [ -n "${RECOMPUTER_DSI_PANEL}" ]; then
        install -m 0644 ${UNPACKDIR}/${RECOMPUTER_SOC}-recomputer-${RECOMPUTER_DSI_PANEL}.dtsi $dts/
        printf '\n#include "%s"\n' ${RECOMPUTER_SOC}-recomputer-${RECOMPUTER_DSI_PANEL}.dtsi \
            >> $dts/${RECOMPUTER_SOC}-recomputer-${RECOMPUTER_SOC}-godwit.dts
    fi
    if ! grep -q '${RECOMPUTER_SOC}-recomputer-${RECOMPUTER_SOC}-godwit.dtb' $dts/Makefile; then
        echo 'dtb-$(CONFIG_ARCH_ROCKCHIP) += ${RECOMPUTER_SOC}-recomputer-${RECOMPUTER_SOC}-godwit.dtb' >> $dts/Makefile
    fi
}

# kernel-yocto's scc writes into these without creating them (Seeed's layer
# found the same with this tree)
do_kernel_metadata:prepend() {
    mkdir -p ${S}/.kernel-meta/cfg
}
do_kernel_configme:prepend() {
    mkdir -p ${S}/.kernel-meta/cfg
}

# Two generated sources embed the build path in a comment, which fails the
# buildpaths QA check on the kernel source package
recomputer_rk_strip_buildpaths() {
    for generated in ${B}/drivers/tty/vt/consolemap_deftbl.c ${B}/lib/oid_registry_data.c; do
        [ -f "$generated" ] && sed -i "s#${TMPDIR}#<yocto-tmpdir>#g" "$generated"
    done
    true
}
do_compile:append() {
    recomputer_rk_strip_buildpaths
}
do_compile_kernelmodules:append() {
    recomputer_rk_strip_buildpaths
}
