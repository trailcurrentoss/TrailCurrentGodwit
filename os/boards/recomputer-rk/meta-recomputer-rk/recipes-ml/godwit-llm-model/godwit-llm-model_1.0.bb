SUMMARY = "The voice assistant's language models for the Rockchip NPU (RKLLM)"
DESCRIPTION = "The model that understands spoken commands (Qwen3 1.7B by \
default) and, optionally, a larger one that answers questions (Qwen3 4B by \
default on the RK3588), converted for this board's NPU by \
llm/rkllm/convert_model.py with rkllm-toolkit 1.3.1 (it must match \
rkllm-runtime): w8a8 on the RK3588, w4a16 on the RK3576, as Rockchip \
recommends for each."
HOMEPAGE = "https://huggingface.co/Qwen"
LICENSE = "Apache-2.0"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/Apache-2.0;md5=89aea4e17d99a7cacdbeed46a0096b10"

# The converted model is not downloadable: build it with
# llm/rkllm/convert_model.py, then name its folder in the build directory's
# conf/site.conf (kept out of git):
#   GODWIT_RKLLM_MODEL_DIR = "/path/to/llm-models"
GODWIT_RKLLM_MODEL_DIR ??= ""
# Which models, by the name convert_model.py --name gave them (it names its
# output <name>-<dtype>-<soc>.rkllm). Set either in conf/site.conf to choose
# others; see os/boards/recomputer-rk/README.md, "Choosing the models".
#
# GODWIT_RKLLM_MODEL understands spoken commands, so it must be quick: the
# HMI waits for it on every command the phrase matching misses.
GODWIT_RKLLM_MODEL ??= "qwen3-1.7b"
# GODWIT_RKLLM_CONVERSE_MODEL answers questions; empty leaves that to the
# command model too. The machine config sets the default (qwen3-4b on the
# RK3588). A second model needs about its file's size again in RAM.
GODWIT_RKLLM_CONVERSE_MODEL ??= ""
RKLLM_DTYPE = "w8a8"
RKLLM_DTYPE:recomputer-rk3576 = "w4a16"
RKLLM_MODEL_FILE = "${GODWIT_RKLLM_MODEL}-${RKLLM_DTYPE}-${RECOMPUTER_SOC}.rkllm"
RKLLM_CONVERSE_FILE = "${@'${GODWIT_RKLLM_CONVERSE_MODEL}-${RKLLM_DTYPE}-${RECOMPUTER_SOC}.rkllm' if d.getVar('GODWIT_RKLLM_CONVERSE_MODEL') else ''}"

FILESEXTRAPATHS:prepend := "${GODWIT_RKLLM_MODEL_DIR}:"
SRC_URI = "file://${RKLLM_MODEL_FILE} \
           ${@'file://' + d.getVar('RKLLM_CONVERSE_FILE') if d.getVar('RKLLM_CONVERSE_FILE') else ''}"

# The names the service reports, "qwen3-1.7b" -> "qwen3:1.7b-npu"
def godwit_llm_label(name):
    return name.replace('-', ':', 1) + '-npu' if name else ''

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
    # What godwit-llm.service reads (EnvironmentFile): the models' names, and
    # the question model when there is one, in its own NPU address space
    {
        echo "# Written by godwit-llm-model. /data/llm/models.env, read after this, overrides it."
        echo "GODWIT_LLM_LABEL=${@godwit_llm_label(d.getVar('GODWIT_RKLLM_MODEL'))}"
        if [ -n "${RKLLM_CONVERSE_FILE}" ]; then
            install -Dm 0644 ${UNPACKDIR}/${RKLLM_CONVERSE_FILE} ${D}${datadir}/godwit/llm/converse.rkllm
            echo "RKLLM_CONVERSE_MODEL=${datadir}/godwit/llm/converse.rkllm"
            echo "RKLLM_CONVERSE_DOMAIN=1"
            echo "GODWIT_LLM_CONVERSE_LABEL=${@godwit_llm_label(d.getVar('GODWIT_RKLLM_CONVERSE_MODEL'))}"
        fi
    } > ${D}${datadir}/godwit/llm/models.env
}

FILES:${PN} = "${datadir}/godwit/llm"
RDEPENDS:${PN} = "rkllm-runtime"
