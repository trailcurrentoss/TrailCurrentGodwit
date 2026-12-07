FILESEXTRAPATHS:prepend := "${THISDIR}/files:"
SRC_URI += "file://63-godwit-recomputer-output.conf"

# The 3.5 mm jack (ES8311) as the default output, not HDMI or DisplayPort
do_install:append() {
    install -m 0644 ${UNPACKDIR}/63-godwit-recomputer-output.conf \
        ${D}${sysconfdir}/wireplumber/wireplumber.conf.d/
}
