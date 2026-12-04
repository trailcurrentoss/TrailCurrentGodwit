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

# The GNSS receiver is on the 40-pin header's I2C (pins 3 and 5). This turns
# on that bus in config.txt and installs i2c-dev, but does not load it.
ENABLE_I2C:rpi = "1"
# Without i2c-dev there are no /dev/i2c-* nodes, so no /dev/gnss-i2c
KERNEL_MODULE_AUTOLOAD:append:rpi = " i2c-dev"
