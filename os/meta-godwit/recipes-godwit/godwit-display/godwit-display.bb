SUMMARY = "The display this Godwit image was built for"
DESCRIPTION = "Turns the HMI to landscape on a panel that is natively \
portrait, and records the board and display the image was built for in \
/usr/share/godwit/build-info."
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"

PACKAGE_ARCH = "${MACHINE_ARCH}"

do_install() {
    install -d ${D}${datadir}/godwit
    printf 'GODWIT_BOARD=%s\nGODWIT_DISPLAY=%s\n' '${GODWIT_BOARD}' '${GODWIT_DISPLAY}' \
        > ${D}${datadir}/godwit/build-info

    # The HMI only makes a quarter turn on a portrait screen, so a landscape
    # HDMI screen on the same image stays as it is
    if [ "${GODWIT_DISPLAY_ROTATION}" != 0 ]; then
        install -d ${D}${systemd_system_unitdir}/godwit-hmi.service.d
        printf '%s\n' '# How far the HMI is turned, clockwise (GODWIT_DISPLAY_ROTATION in the build)' \
            '[Service]' 'Environment=GODWIT_ROTATION=${GODWIT_DISPLAY_ROTATION}' \
            > ${D}${systemd_system_unitdir}/godwit-hmi.service.d/display-rotation.conf
    fi
}

FILES:${PN} = "${datadir}/godwit/build-info ${systemd_system_unitdir}/godwit-hmi.service.d"
