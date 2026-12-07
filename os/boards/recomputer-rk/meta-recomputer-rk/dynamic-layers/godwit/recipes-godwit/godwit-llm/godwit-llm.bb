SUMMARY = "Godwit's language model service on the Rockchip NPU"
DESCRIPTION = "Serves the voice assistant's language models on the \
reComputer's RK3588 / RK3576 NPU through Rockchip RKLLM on 127.0.0.1:11434: \
one for spoken commands, and optionally a larger one for questions \
(godwit-llm-model). Runs entirely on the head unit. The same server as the \
Dragon Q6A's (llm/godwit_llm.py), with its rkllm backend."
HOMEPAGE = "https://github.com/trailcurrentoss"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${UNPACKDIR}/LICENSE;md5=0c3de729fcec549a24b64cc2c1a62d48"

# The service lives in this repository, beside os/
FILESEXTRAPATHS:prepend := "${THISDIR}/files:${GODWIT_TOPDIR}:"
SRC_URI = "file://llm \
           file://LICENSE \
           file://godwit-llm.service \
           file://60-godwit-rknpu.rules"
S = "${UNPACKDIR}/llm"

COMPATIBLE_MACHINE = "recomputer-rk"

# Only with the converted model (see godwit-llm-model): without it the image
# leaves the language model out and the HMI uses its phrase matching alone
GODWIT_RKLLM_MODEL_DIR ??= ""
python () {
    if not d.getVar("GODWIT_RKLLM_MODEL_DIR"):
        raise bb.parse.SkipRecipe("GODWIT_RKLLM_MODEL_DIR is not set in conf/site.conf")
}

inherit systemd useradd allarch

USERADD_PACKAGES = "${PN}"
# The NPU's DRM nodes: its render node, and its card node through
# 60-godwit-rknpu.rules
GROUPADD_PARAM:${PN} = "-f -r render"
USERADD_PARAM:${PN} = "--system --no-create-home --home-dir /nonexistent --shell /sbin/nologin \
                       --user-group --groups render godwit-llm"

SYSTEMD_SERVICE:${PN} = "godwit-llm.service"
SYSTEMD_AUTO_ENABLE = "enable"

do_configure[noexec] = "1"
do_compile[noexec] = "1"

do_install() {
    install -Dm 0755 ${S}/godwit_llm.py ${D}${libexecdir}/godwit-llm/godwit_llm.py
    install -Dm 0644 ${UNPACKDIR}/godwit-llm.service ${D}${systemd_system_unitdir}/godwit-llm.service
    install -Dm 0644 ${UNPACKDIR}/60-godwit-rknpu.rules ${D}${nonarch_base_libdir}/udev/rules.d/60-godwit-rknpu.rules
}

FILES:${PN} = "${libexecdir}/godwit-llm ${systemd_system_unitdir} ${nonarch_base_libdir}/udev/rules.d"

# http.server pulls in html, email and mimetypes
RDEPENDS:${PN} = " \
    godwit-llm-model \
    rkllm-runtime \
    python3-core \
    python3-ctypes \
    python3-json \
    python3-netserver \
    python3-html \
    python3-email \
    python3-netclient \
"
