# 7" 800x480 DSI touch panel (an Elecrow, which works like the original
# Raspberry Pi Touch Display) on the reComputer's DSI connector.
#
# Adds the panel to Godwit's device tree (<soc>-recomputer-dsi-7inch.dtsi).
# The kernel already has its drivers. Without the panel connected the display
# driver waits for it and HDMI stays dark too, so leave this feature out of a
# box that only uses HDMI.
RECOMPUTER_DSI_PANEL:recomputer-rk3576 = "dsi-7inch"
RECOMPUTER_DSI_PANEL:recomputer-rk3588 = "dsi-7inch"
