FILESEXTRAPATHS:prepend := "${THISDIR}/files:"

SRC_URI:append:recomputer-rk = " \
    file://recomputer-kms.conf \
    file://70-godwit-gnss-${RECOMPUTER_SOC}.rules \
"

do_install:append:recomputer-rk() {
    # The display (rockchip-drm) and the GPU (panthor or panfrost) are separate
    # DRM cards: point eglfs at the one with the screen (godwit-kms-config)
    install -Dm 0644 ${UNPACKDIR}/recomputer-kms.conf ${D}${systemd_system_unitdir}/godwit-hmi.service.d/recomputer-kms.conf
    # The GNSS receiver on the header I2C (I2C3), as /dev/gnss-i2c
    install -Dm 0644 ${UNPACKDIR}/70-godwit-gnss-${RECOMPUTER_SOC}.rules ${D}${sysconfdir}/udev/rules.d/70-godwit-gnss.rules
}

FILES:${PN}:append:recomputer-rk = " ${systemd_system_unitdir}/godwit-hmi.service.d"

# The voice assistant's language model, on the NPU, when the build has a
# converted model (GODWIT_RKLLM_MODEL_DIR in conf/site.conf). Without one the
# godwit-llm recipe is skipped and the HMI uses its own phrase matching.
GODWIT_RKLLM_MODEL_DIR ??= ""
RRECOMMENDS:${PN}:append:recomputer-rk = "${@' godwit-llm' if d.getVar('GODWIT_RKLLM_MODEL_DIR') else ''}"
