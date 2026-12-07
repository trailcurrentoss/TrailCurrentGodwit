SUMMARY = "Raspberry Pi 5 / CM5 bootloader version and settings for Godwit"
DESCRIPTION = "Puts the Pi's bootloader (SPI EEPROM) on the 2026-12-02 \
release with Godwit's settings: NVMe first, no network install or HDMI \
diagnostics screen (a faster start), and the fan held off after shutdown. \
A service stages the update on the boot partition when the Pi's bootloader \
differs, and the bootloader writes it itself at the next power-up."
HOMEPAGE = "https://github.com/raspberrypi/rpi-eeprom"
LICENSE = "MIT & BSD-3-Clause & Broadcom-RPi"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302 \
                    file://${UNPACKDIR}/LICENSE;md5=a6c5149578a16272119f3f9c13d6549b"

# The release and the tools that make an update from it, at the commit that
# made 2026-12-02 the default release. meta-raspberrypi's rpi-eeprom is older.
RPI_EEPROM_COMMIT = "47a606a66c49b27ab0b2e0eeb94b83af7c2dfb0b"
RPI_EEPROM_URI = "https://raw.githubusercontent.com/raspberrypi/rpi-eeprom/${RPI_EEPROM_COMMIT}"
SRC_URI = " \
    ${RPI_EEPROM_URI}/firmware-2712/default/pieeprom-2026-12-02.bin;name=image \
    ${RPI_EEPROM_URI}/rpi-eeprom-config;name=config \
    ${RPI_EEPROM_URI}/rpi-eeprom-digest;name=digest \
    ${RPI_EEPROM_URI}/LICENSE;name=license \
    file://boot.conf \
    file://godwit-eeprom \
    file://godwit-eeprom.service \
"
SRC_URI[image.sha256sum] = "fe6328c136ec79210c8f025b2889b3b924e0a04b1af6f427d7cf078295ca1adc"
SRC_URI[config.sha256sum] = "1374a5ac161fca898b1010a882c71e10153ac2723258c3b9d2e34d5cc1a7ee74"
SRC_URI[digest.sha256sum] = "2885e3603f9d89995cf5b033f2a616bd1e932547c1d3cffff1ad98e427996a03"
SRC_URI[license.sha256sum] = "594b7565fd3ccf8acd4711a2ec1b199181aafbc3426d0bacaa50ef40edbf7c4a"
S = "${UNPACKDIR}"

COMPATIBLE_MACHINE = "raspberrypi5"

inherit systemd python3native

SYSTEMD_SERVICE:${PN} = "godwit-eeprom.service"
SYSTEMD_AUTO_ENABLE = "enable"

do_configure[noexec] = "1"

# The image with boot.conf in place of its own settings, and the signature
# file the bootloader checks it against before writing it
do_compile() {
    python3 ${UNPACKDIR}/rpi-eeprom-config --config ${UNPACKDIR}/boot.conf \
        --out ${B}/pieeprom.upd ${UNPACKDIR}/pieeprom-2026-12-02.bin
    sh ${UNPACKDIR}/rpi-eeprom-digest -i ${B}/pieeprom.upd -o ${B}/pieeprom.sig
    grep -a -o 'BUILD_TIMESTAMP=[0-9]*' ${UNPACKDIR}/pieeprom-2026-12-02.bin | head -n 1 | cut -d= -f2 > ${B}/build-timestamp
    [ -s ${B}/build-timestamp ] || bbfatal "no BUILD_TIMESTAMP in the bootloader image"
    # The settings must have gone in
    python3 ${UNPACKDIR}/rpi-eeprom-config ${B}/pieeprom.upd | grep -v '^$' > ${B}/check.conf
    grep -v '^$' ${UNPACKDIR}/boot.conf | cmp - ${B}/check.conf || bbfatal "boot.conf did not go into the image"
}

do_install() {
    install -Dm 0644 ${B}/pieeprom.upd ${D}${datadir}/godwit/eeprom/pieeprom.upd
    install -Dm 0644 ${B}/pieeprom.sig ${D}${datadir}/godwit/eeprom/pieeprom.sig
    install -Dm 0644 ${B}/build-timestamp ${D}${datadir}/godwit/eeprom/build-timestamp
    install -Dm 0644 ${UNPACKDIR}/boot.conf ${D}${datadir}/godwit/eeprom/boot.conf
    install -Dm 0755 ${UNPACKDIR}/godwit-eeprom ${D}${libexecdir}/godwit-eeprom
    install -Dm 0644 ${UNPACKDIR}/godwit-eeprom.service ${D}${systemd_system_unitdir}/godwit-eeprom.service
}

FILES:${PN} = "${datadir}/godwit/eeprom ${libexecdir}/godwit-eeprom ${systemd_system_unitdir}"

# vcgencmd reads the bootloader's settings
RDEPENDS:${PN} = "raspi-utils"
