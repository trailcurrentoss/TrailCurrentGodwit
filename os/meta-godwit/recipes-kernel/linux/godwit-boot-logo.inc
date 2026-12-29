# The TrailCurrent logo as the kernel's boot logo, for a board's kernel recipe
# to require. The command line needs: quiet loglevel=3
# fbcon=logo-pos:center,logo-count:1 vt.global_cursor_default=0
FILESEXTRAPATHS:prepend := "${GODWIT_TOPDIR}/os/boot-logo:${GODWIT_TOPDIR}/os/meta-godwit/recipes-kernel/linux/files:"
SRC_URI += "file://boot-logo.ppm \
            file://boot-logo.cfg \
            file://0001-video-logo-keep-the-boot-logo-after-init.patch"

do_configure:prepend() {
    # In place of the kernel's penguin
    install -m 0644 ${UNPACKDIR}/boot-logo.ppm ${S}/drivers/video/logo/logo_linux_clut224.ppm
}

# The generated logo source names the build directory in a comment, which
# fails the buildpaths QA check on the kernel source package
do_compile:append() {
    sed -i "s#${TMPDIR}#<yocto-tmpdir>#g" ${B}/drivers/video/logo/logo_linux_clut224.c
}
