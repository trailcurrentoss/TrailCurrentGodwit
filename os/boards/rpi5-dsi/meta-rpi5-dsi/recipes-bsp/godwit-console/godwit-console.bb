SUMMARY = "Keep the Raspberry Pi's screen free of a login prompt"
DESCRIPTION = "The screen belongs to the HMI, so no getty runs on tty1 to \
print a login prompt before the HMI starts. The serial console keeps its own."
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"

inherit allarch

do_install() {
    install -d ${D}${sysconfdir}/systemd/system
    ln -sf /dev/null ${D}${sysconfdir}/systemd/system/getty@tty1.service
    # systemd's own 90-systemd.preset enables getty@.service (tty1). The image
    # build applies every preset and stops with "Unit ... is masked" when it
    # meets the mask above, so this preset, read first, leaves it disabled.
    install -d ${D}${systemd_unitdir}/system-preset
    echo "disable getty@.service" > ${D}${systemd_unitdir}/system-preset/10-godwit-console.preset
}

FILES:${PN} = "${sysconfdir}/systemd/system/getty@tty1.service \
    ${systemd_unitdir}/system-preset/10-godwit-console.preset"
