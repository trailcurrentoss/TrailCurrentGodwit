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
# boot-logo.ppm, shared by every board
FILESEXTRAPATHS:prepend := "${GODWIT_TOPDIR}/os/boot-logo:"
SRC_URI = " \
    git://github.com/armbian/linux-rockchip.git;protocol=https;branch=${KBRANCH};name=machine \
    file://seeed/recomputer-hardware.cfg \
    file://recomputer-yocto.cfg \
    file://boot-logo.ppm \
    file://recomputer-${RECOMPUTER_SOC}.cfg \
    file://seeed/0001-fiq-debugger-keep-console-on-break.patch \
    file://seeed/0002-fiq-debugger-console-thread-lost-wakeup.patch \
    file://seeed/0003-fiq-debugger-lossless-tty-wake.patch \
    file://seeed/0005-drm-getunique-guard-against-null-master.patch \
    file://0001-input-edt-ft5x06-poll-without-an-interrupt.patch \
    file://0002-drm-rockchip-vop2-align-rk3588-mipi-htimings-to-4-pixels.patch \
    file://0003-drm-panel-add-waveshare-dsi-touch-panels.patch \
    file://seeed/${RECOMPUTER_SOC}-${RECOMPUTER_BOARD}.dts \
    file://seeed/${RECOMPUTER_BOARD}-cam.dtsi \
    file://${RECOMPUTER_SOC}-recomputer-${RECOMPUTER_SOC}-godwit.dts \
    file://${RECOMPUTER_SOC}-recomputer-dsi-10inch.dtsi \
    file://${RECOMPUTER_SOC}-recomputer-dsi-7inch.dtsi \
"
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
    # The boot logo, in place of the kernel's penguin
    install -m 0644 ${UNPACKDIR}/boot-logo.ppm ${S}/drivers/video/logo/logo_linux_clut224.ppm

    dts=${S}/arch/arm64/boot/dts/rockchip
    install -m 0644 ${UNPACKDIR}/seeed/${RECOMPUTER_SOC}-${RECOMPUTER_BOARD}.dts $dts/
    install -m 0644 ${UNPACKDIR}/seeed/${RECOMPUTER_BOARD}-cam.dtsi $dts/
    install -m 0644 ${UNPACKDIR}/${RECOMPUTER_SOC}-recomputer-${RECOMPUTER_SOC}-godwit.dts $dts/

    # One device tree per display: the box's own for HDMI, and the same tree
    # with each DSI panel added. With a panel in the tree and none connected,
    # the display driver waits for it and HDMI stays dark, so the panels are
    # not simply always there.
    godwit=${RECOMPUTER_SOC}-recomputer-${RECOMPUTER_SOC}-godwit
    for panel in dsi-7inch dsi-10inch; do
        install -m 0644 ${UNPACKDIR}/${RECOMPUTER_SOC}-recomputer-$panel.dtsi $dts/
        cp $dts/$godwit.dts $dts/$godwit-$panel.dts
        printf '\n#include "%s"\n' ${RECOMPUTER_SOC}-recomputer-$panel.dtsi >> $dts/$godwit-$panel.dts
    done
    for tree in $godwit $godwit-dsi-7inch $godwit-dsi-10inch; do
        if ! grep -q " $tree.dtb" $dts/Makefile; then
            echo "dtb-\$(CONFIG_ARCH_ROCKCHIP) += $tree.dtb" >> $dts/Makefile
        fi
    done
}

# kernel-yocto's scc writes into these without creating them (Seeed's layer
# found the same with this tree)
do_kernel_metadata:prepend() {
    mkdir -p ${S}/.kernel-meta/cfg
}
do_kernel_configme:prepend() {
    mkdir -p ${S}/.kernel-meta/cfg
}

# Three generated sources embed the build path in a comment, which fails the
# buildpaths QA check on the kernel source package
recomputer_rk_strip_buildpaths() {
    for generated in ${B}/drivers/tty/vt/consolemap_deftbl.c ${B}/lib/oid_registry_data.c \
            ${B}/drivers/video/logo/logo_linux_clut224.c; do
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
