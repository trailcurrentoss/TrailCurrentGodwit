SUMMARY = "Raspberry Pi Wi-Fi settings for Godwit"
DESCRIPTION = "Turns Wi-Fi power saving off on the Pi 5 / CM5's own Wi-Fi, \
which otherwise can stop answering while still connected."
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"

SRC_URI = "file://70-godwit-wifi-powersave.rules"
S = "${UNPACKDIR}"

inherit allarch

do_install() {
    install -Dm 0644 ${UNPACKDIR}/70-godwit-wifi-powersave.rules \
        ${D}${nonarch_base_libdir}/udev/rules.d/70-godwit-wifi-powersave.rules
}

FILES:${PN} = "${nonarch_base_libdir}/udev/rules.d"
RDEPENDS:${PN} = "iw"
