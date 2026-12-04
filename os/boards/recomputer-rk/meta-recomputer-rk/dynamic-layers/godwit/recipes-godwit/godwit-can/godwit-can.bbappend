FILESEXTRAPATHS:prepend := "${THISDIR}/files:"

# Only the RK3576 has CAN controllers of its own. The RK3588's header has no
# CAN pins; it gets a port map once the CAN FD HAT's SPI wiring is in its
# device tree.
SRC_URI:append:recomputer-rk3576 = " file://can-ports-rk3576"

do_install:append:recomputer-rk3576() {
    install -Dm 0644 ${UNPACKDIR}/can-ports-rk3576 ${D}${datadir}/godwit/can-ports
}

FILES:${PN}:append:recomputer-rk3576 = " ${datadir}/godwit/can-ports"
