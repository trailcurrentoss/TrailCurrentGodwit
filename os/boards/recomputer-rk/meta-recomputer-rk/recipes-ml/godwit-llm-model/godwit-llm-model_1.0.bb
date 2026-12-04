SUMMARY = "The voice assistant's language model for the Rockchip NPU (RKLLM)"
DESCRIPTION = "Qwen3 1.7B, converted for this board's NPU by \
llm/rkllm/convert_model.py with rkllm-toolkit 1.3.1 (it must match \
rkllm-runtime): w8a8 on the RK3588, w4a16 on the RK3576, as Rockchip \
recommends for each."
HOMEPAGE = "https://huggingface.co/Qwen/Qwen3-1.7B"
LICENSE = "Apache-2.0"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/Apache-2.0;md5=89aea4e17d99a7cacdbeed46a0096b10"

# The converted model is not downloadable: build it with
# llm/rkllm/convert_model.py, then name its folder in the build directory's
# conf/site.conf (kept out of git):
#   GODWIT_RKLLM_MODEL_DIR = "/path/to/llm-models"
GODWIT_RKLLM_MODEL_DIR ??= ""
# The model and its quantization; convert_model.py names its output the same
# way. godwit-llm.service names the chat template that goes with the model.
GODWIT_RKLLM_MODEL = "qwen3-1.7b"
RKLLM_DTYPE = "w8a8"
RKLLM_DTYPE:recomputer-rk3576 = "w4a16"
RKLLM_MODEL_FILE = "${GODWIT_RKLLM_MODEL}-${RKLLM_DTYPE}-${RECOMPUTER_SOC}.rkllm"

FILESEXTRAPATHS:prepend := "${GODWIT_RKLLM_MODEL_DIR}:"
SRC_URI = "file://${RKLLM_MODEL_FILE}"

python () {
    if not d.getVar("GODWIT_RKLLM_MODEL_DIR"):
        raise bb.parse.SkipRecipe("GODWIT_RKLLM_MODEL_DIR is not set in conf/site.conf; "
                                  "convert the model with llm/rkllm/convert_model.py first")
}

S = "${UNPACKDIR}"

COMPATIBLE_MACHINE = "recomputer-rk"
PACKAGE_ARCH = "${MACHINE_ARCH}"

do_configure[noexec] = "1"
do_compile[noexec] = "1"

do_install() {
    # The name godwit-llm.service gives RKLLM_MODEL
    install -Dm 0644 ${UNPACKDIR}/${RKLLM_MODEL_FILE} ${D}${datadir}/godwit/llm/model.rkllm
}

FILES:${PN} = "${datadir}/godwit/llm"
RDEPENDS:${PN} = "rkllm-runtime"
