SUMMARY = "llama.cpp: a language model on the CPU"
DESCRIPTION = "llama-server, which serves a GGUF model over HTTP on the \
loopback, and llama-bench, which measures one. The Raspberry Pi 5 and CM5 \
have no NPU, so Godwit's language model runs on their CPU through this."
HOMEPAGE = "https://github.com/ggml-org/llama.cpp"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://LICENSE;md5=223b26b3c1143120c87e2b13111d3e99"

SRC_URI = "git://github.com/ggml-org/llama.cpp.git;protocol=https;branch=master"
# Release b12445, 2026-11-16
SRCREV = "ef3848f9d7d4cf7b6b2abfc3b4c960b55d6d9e91"

inherit cmake

# Nothing is downloaded while building: no prebuilt web UI and no HTTPS
# client, as the server is only reached over the loopback. Q4_0 weights are
# repacked for the A76 at load (GGML_CPU_REPACK).
EXTRA_OECMAKE = " \
    -DGGML_NATIVE=OFF \
    -DGGML_CPU_KLEIDIAI=OFF \
    -DLLAMA_BUILD_TESTS=OFF \
    -DLLAMA_BUILD_EXAMPLES=OFF \
    -DLLAMA_BUILD_APP=OFF \
    -DLLAMA_BUILD_TOOLS=ON \
    -DLLAMA_BUILD_SERVER=ON \
    -DLLAMA_TOOLS_INSTALL=ON \
    -DLLAMA_BUILD_UI=OFF \
    -DLLAMA_USE_PREBUILT_UI=OFF \
    -DLLAMA_CONNECT=OFF \
    -DLLAMA_OPENSSL=OFF \
    -DLLAMA_BUILD_NUMBER=12445 \
    -DLLAMA_BUILD_COMMIT=ef3848f \
"
# The image is tuned for plain armv8-a (DEFAULTTUNE "aarch64"), which leaves
# out the Cortex-A76's dot product and fp16 instructions that the fast matrix
# code needs: without them prompt reading on the Pi 5 ran at a few tokens a
# second. GGML_NATIVE=OFF keeps the build host's own CPU out of it.
EXTRA_OECMAKE:append:raspberrypi5 = " -DGGML_CPU_ARM_ARCH=armv8.2-a+dotprod+fp16"

# llama-cpp-server and llama-cpp-bench, each with the libraries (llama-cpp)
# they need; the other tools stay out of the image
PACKAGES =+ "${PN}-server ${PN}-bench ${PN}-tools"
FILES:${PN}-server = "${bindir}/llama-server"
FILES:${PN}-bench = "${bindir}/llama-bench"
FILES:${PN}-tools = "${bindir}"
# The libraries are only versioned by their build number
FILES_SOLIBSDEV = ""
FILES:${PN} = "${libdir}/lib*.so*"
INSANE_SKIP:${PN} += "dev-so"
