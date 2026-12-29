# Writes the extlinux.conf that Seeed's U-Boot (SPI flash) reads from
# partition 1 of the NVMe, for the display the image is built for: the device
# tree with that panel in it, or without one for HDMI, and the turn the boot
# logo needs. recomputer-rk.wks.in hands the file to wic.
# root= is the fixed root PARTUUID in recomputer-rk.wks.in.

RECOMPUTER_EXTLINUX = "${WORKDIR}/extlinux-godwit.conf"

RECOMPUTER_CMDLINE = "quiet loglevel=3 \
fbcon=logo-pos:center,logo-count:1${GODWIT_FBCON_ROTATE} vt.global_cursor_default=0 \
ro init=/usr/sbin/godwit-preinit \
root=PARTUUID=2796c775-357e-4814-aff6-623a65cf452c rootwait rootfstype=ext4 \
irqchip.gicv3_pseudo_nmi=0 console=ttyFIQ0,1500000n8 console=tty0"

IMAGE_CMD:wic:prepend() {
	cat > "${RECOMPUTER_EXTLINUX}" <<-EOF
	# Built for ${GODWIT_BOARD} with the ${GODWIT_DISPLAY} display.
	# Device trees on this partition, for the fdt line:
	#   HDMI only       ${RECOMPUTER_DTB}.dtb
	#   7" DSI panel    ${RECOMPUTER_DTB}-dsi-7inch.dtb
	#   10.1" DSI panel ${RECOMPUTER_DTB}-dsi-10inch.dtb (and fbcon=rotate:1)
	default godwit
	timeout 0

	label godwit
	    kernel /Image
	    fdt /${RECOMPUTER_DTB_FILE}
	    append ${RECOMPUTER_CMDLINE}
	EOF
}
