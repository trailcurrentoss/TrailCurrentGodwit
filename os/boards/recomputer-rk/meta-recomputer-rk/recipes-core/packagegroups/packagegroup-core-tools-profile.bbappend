# perf is built from the kernel's own source, and this Yocto release's perf
# recipe expects a newer kernel than Rockchip's 6.1 (tools/lib/api has no
# install_headers target). AGL's agl-devel feature adds the profiling tools;
# the rest of them stay.
PERF:recomputer-rk = ""
