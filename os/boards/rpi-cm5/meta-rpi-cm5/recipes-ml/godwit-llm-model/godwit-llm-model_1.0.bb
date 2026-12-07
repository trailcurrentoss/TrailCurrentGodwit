SUMMARY = "Godwit's language model for the Raspberry Pi's CPU"
DESCRIPTION = "Qwen3 1.7B as a 4-bit GGUF file for llama.cpp, installed as \
/usr/share/godwit/llm/model.gguf for godwit-llm. The same model the RK3588 \
runs on its NPU, quantized for the Pi 5's Cortex-A76."
HOMEPAGE = "https://huggingface.co/Qwen/Qwen3-1.7B"
LICENSE = "Apache-2.0"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/Apache-2.0;md5=89aea4e17d99a7cacdbeed46a0096b10"

# Qwen's own repository has only the 8-bit file (1.8 GB, slower on a CPU);
# this is unsloth's 4-bit quantization of the same weights. Q4_0 rather than
# Q4_K_M: llama.cpp repacks Q4_0 for the A76's dot product instructions, and
# on a Pi 5 (3 cores) it read prompts at 58 tokens/s against 37 and wrote
# 9.0 tokens/s against 8.6.
GGUF_FILE = "Qwen3-1.7B-Q4_0.gguf"
SRC_URI = "https://huggingface.co/unsloth/Qwen3-1.7B-GGUF/resolve/main/${GGUF_FILE};downloadfilename=${GGUF_FILE}"
SRC_URI[sha256sum] = "c876f159707a4e4f70e045106c69db15bfc935a4981706fd4f65c6e7ea1e81c5"
S = "${UNPACKDIR}"

COMPATIBLE_MACHINE = "raspberrypi5"

inherit allarch

do_configure[noexec] = "1"
do_compile[noexec] = "1"

do_install() {
    install -Dm 0644 ${UNPACKDIR}/${GGUF_FILE} ${D}${datadir}/godwit/llm/model.gguf
}

FILES:${PN} = "${datadir}/godwit/llm"
INHIBIT_PACKAGE_STRIP = "1"
