SUMMARY = "Godwit's language model service on the Raspberry Pi's CPU"
DESCRIPTION = "Serves the voice assistant's language model on 127.0.0.1:11434 \
through llama.cpp on the CPU, as the Pi 5 and CM5 have no NPU: it reads \
spoken requests the HMI's phrase matching does not, and answers questions. \
Runs entirely on the head unit. The same server as the other boards' \
(llm/godwit_llm.py), with its llamacpp backend."
HOMEPAGE = "https://github.com/trailcurrentoss"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${UNPACKDIR}/LICENSE;md5=0c3de729fcec549a24b64cc2c1a62d48"

# The service lives in this repository, beside os/
FILESEXTRAPATHS:prepend := "${THISDIR}/files:${GODWIT_TOPDIR}:"
SRC_URI = "file://llm \
           file://LICENSE \
           file://godwit-llm.service"
S = "${UNPACKDIR}/llm"

COMPATIBLE_MACHINE = "raspberrypi5"

inherit systemd useradd allarch

USERADD_PACKAGES = "${PN}"
USERADD_PARAM:${PN} = "--system --no-create-home --home-dir /nonexistent --shell /sbin/nologin \
                       --user-group godwit-llm"

SYSTEMD_SERVICE:${PN} = "godwit-llm.service"
SYSTEMD_AUTO_ENABLE = "enable"

do_configure[noexec] = "1"
do_compile[noexec] = "1"

do_install() {
    install -Dm 0755 ${S}/godwit_llm.py ${D}${libexecdir}/godwit-llm/godwit_llm.py
    install -Dm 0644 ${UNPACKDIR}/godwit-llm.service ${D}${systemd_system_unitdir}/godwit-llm.service
}

FILES:${PN} = "${libexecdir}/godwit-llm ${systemd_system_unitdir}"

# http.server pulls in html, email and mimetypes
RDEPENDS:${PN} = " \
    godwit-llm-model \
    llama-cpp-server \
    python3-core \
    python3-json \
    python3-netserver \
    python3-netclient \
    python3-html \
    python3-email \
    python3-ctypes \
"
