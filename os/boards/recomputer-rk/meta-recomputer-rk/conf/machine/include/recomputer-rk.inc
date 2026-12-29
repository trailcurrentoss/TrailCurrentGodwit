# Shared by the Seeed reComputer RK3588 and RK3576.
#
# Boot: Seeed's firmware (U-Boot, kept as shipped) runs U-Boot's
# distro boot, which reads extlinux/extlinux.conf from partition 1 of the
# NVMe. That partition holds the kernel and the Godwit device tree; root is
# partition 2, so godwit-preinit's layout (p1 boot, p2 root, p3 data,
# p4 content) is the same as on the other boards.

MACHINEOVERRIDES =. "recomputer-rk:"

# Rockchip's 6.1 kernel, from the source Seeed uses: the only kernel with
# the NPU driver RKLLM needs (rknpu), the RK3576's CAN and Seeed's board
# device trees
PREFERRED_PROVIDER_virtual/kernel = "linux-recomputer-rk"
KERNEL_IMAGETYPE = "Image"
MACHINE_EXTRA_RRECOMMENDS += "kernel-modules"

MACHINE_FEATURES = "alsa bluetooth ext2 keyboard pci rtc screen usbgadget usbhost vfat wifi"

# Landscape on HDMI (AGL defaults to a 90-degree portrait rotation)
WESTON_DISPLAYS = "hdmi-a-1-0"

# Debug UART on the 40-pin header (pins 8 and 10), behind Rockchip's FIQ
# debugger, at the rate the boot chain sets
SERIAL_CONSOLES = "1500000;ttyFIQ0"

IMAGE_FSTYPES = "wic.zst wic.bmap"
WKS_FILE = "recomputer-rk.wks.in"
WKS_FILE_DEPENDS:append = " virtual/kernel"
# Partition 1: the kernel and the board's Godwit device trees, one per display
# (GODWIT_DISPLAY). They are all installed; extlinux.conf, which
# recomputer-rk-boot.bbclass writes, names the one the image was built for.
RECOMPUTER_DTB = "${RECOMPUTER_SOC}-recomputer-${RECOMPUTER_SOC}-godwit"
RECOMPUTER_DTB_FILE = "${RECOMPUTER_DTB}.dtb"
RECOMPUTER_DTB_FILE:display-dsi-7inch = "${RECOMPUTER_DTB}-dsi-7inch.dtb"
RECOMPUTER_DTB_FILE:display-dsi-10inch = "${RECOMPUTER_DTB}-dsi-10inch.dtb"
KERNEL_DEVICETREE = " \
    rockchip/${RECOMPUTER_DTB}.dtb \
    rockchip/${RECOMPUTER_DTB}-dsi-7inch.dtb \
    rockchip/${RECOMPUTER_DTB}-dsi-10inch.dtb \
"
IMAGE_BOOT_FILES = "Image ${RECOMPUTER_DTB}.dtb ${RECOMPUTER_DTB}-dsi-7inch.dtb ${RECOMPUTER_DTB}-dsi-10inch.dtb"
IMAGE_CLASSES += "recomputer-rk-boot"
# Separate partitions and a real factory reset (init= in extlinux.conf)
GODWIT_STORAGE = "godwit-storage"

# Wi-Fi and Bluetooth: the AIC8800D80 combo on SDIO (Bluetooth on a UART)
MACHINE_EXTRA_RRECOMMENDS += "aic8800-driver aic8800-bt"
