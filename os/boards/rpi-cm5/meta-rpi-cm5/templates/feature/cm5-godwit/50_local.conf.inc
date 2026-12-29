# Godwit head unit on the CM5. The Pi-specific parts of the HMI are in
# meta-rpi-cm5/dynamic-layers/godwit.

# Separate partitions for the system, personal data and maps, and a real factory
# reset. godwit-preinit has to run as the first process to set them up.
GODWIT_STORAGE:rpi = "godwit-storage"
CMDLINE:append:rpi = " ro init=/usr/sbin/godwit-preinit"

# Faster start-up. quiet keeps the kernel from writing its whole boot log to
# the 115200-baud serial console (the serial login still works; take quiet out
# to watch a boot). The firmware skips its rainbow splash and waits no extra
# time before loading the kernel. The other boards already boot quiet.
CMDLINE:append:rpi = " quiet"
DISABLE_SPLASH:rpi = "1"
BOOT_DELAY:rpi = "0"

# The TrailCurrent logo until the HMI comes up (godwit-boot-logo.inc), with no
# console cursor. The kernel leaves its logo out at the quiet level, hence
# loglevel=3.
CMDLINE:append:rpi = " loglevel=3 fbcon=logo-pos:center,logo-count:1 vt.global_cursor_default=0"

# The GNSS receiver is on the 40-pin header's I2C (pins 3 and 5). This turns
# on that bus in config.txt and installs i2c-dev, but does not load it.
ENABLE_I2C:rpi = "1"
# Without i2c-dev there are no /dev/i2c-* nodes, so no /dev/gnss-i2c
KERNEL_MODULE_AUTOLOAD:append:rpi = " i2c-dev"

# The bootloader (SPI EEPROM) on a pinned release with Godwit's settings:
# NVMe first, no network install or HDMI diagnostics screen (22 s to 13 s to
# the HMI on a Pi 5) and the fan held off after shutdown, which matters when
# the Pi is fed through the header (a 12 V HAT) and keeps its 5 V when off.
# godwit-eeprom stages it and the bootloader writes it at the next power-up.
IMAGE_INSTALL:append = " godwit-eeprom"

# Wi-Fi power saving off: with it on, the Pi stays associated but misses
# replies now and then
IMAGE_INSTALL:append = " godwit-wifi"

# Hey Peregrine's language model, for questions no command matches: Qwen3
# 1.7B on the CPU through llama.cpp (the Pi has no NPU), on cores 1-3 at low
# priority so the HMI keeps core 0. About 1 GB on the root partition.
IMAGE_INSTALL:append = " godwit-llm"
