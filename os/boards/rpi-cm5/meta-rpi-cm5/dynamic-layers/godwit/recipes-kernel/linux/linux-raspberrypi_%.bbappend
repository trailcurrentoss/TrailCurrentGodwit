require recipes-kernel/linux/godwit-boot-logo.inc

# rotation=90 for the 10.1" panel, which turns the boot logo to landscape
FILESEXTRAPATHS:prepend := "${THISDIR}/files:"
SRC_URI += "file://0001-overlays-waveshare-panel-v2-add-a-rotation-parameter.patch"
