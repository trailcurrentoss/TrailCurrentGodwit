SUMMARY = "Rockchip RKLLM runtime (librkllmrt.so)"
DESCRIPTION = "Runs large language models converted by rkllm-toolkit on the \
RK3588 / RK3576 NPU, through the vendor kernel's rknpu driver (0.9.8 or \
later). Prebuilt by Rockchip; the release's C header is the API."
HOMEPAGE = "https://github.com/airockchip/rknn-llm"
# Rockchip's BSD-3-Clause-style terms, covering their changes to ggml and
# llama.cpp (MIT)
LICENSE = "BSD-3-Clause & MIT"
LIC_FILES_CHKSUM = "file://${UNPACKDIR}/rknn-llm-LICENSE-${PV};md5=d8ac52cc158aa62079fdae023a81a24c"

SRC_URI = " \
    https://raw.githubusercontent.com/airockchip/rknn-llm/${RKLLM_TAG}/rkllm-runtime/Linux/librkllm_api/aarch64/librkllmrt.so;name=lib;downloadfilename=librkllmrt-${PV}.so \
    https://raw.githubusercontent.com/airockchip/rknn-llm/${RKLLM_TAG}/LICENSE;name=license;downloadfilename=rknn-llm-LICENSE-${PV} \
"
RKLLM_TAG = "release-v${PV}"
SRC_URI[lib.sha256sum] = "f25e9b099db08aaacd0a3ac62b4697d3951d6ae61ae41ea09f6702cfa89eb32c"
SRC_URI[license.sha256sum] = "8d670a646eb8cf28fb7c63a5c9126c224a3a3f8124b00a3b9184df9a2ed298b8"

S = "${UNPACKDIR}"

COMPATIBLE_MACHINE = "recomputer-rk"

do_configure[noexec] = "1"
do_compile[noexec] = "1"

do_install() {
    install -Dm 0755 ${UNPACKDIR}/librkllmrt-${PV}.so ${D}${libdir}/librkllmrt.so
}

# An unversioned library loaded by name (ctypes): it belongs in the main
# package, not -dev
FILES:${PN} = "${libdir}/librkllmrt.so"
FILES_SOLIBSDEV = ""
INSANE_SKIP:${PN} += "already-stripped dev-so ldflags"
RDEPENDS:${PN} = "libgomp libstdc++"
