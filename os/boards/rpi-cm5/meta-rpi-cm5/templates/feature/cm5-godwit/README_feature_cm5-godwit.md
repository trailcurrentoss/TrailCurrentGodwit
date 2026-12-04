TrailCurrent Godwit head unit HMI on a Raspberry Pi CM5. Pulls in the
`godwit` feature from meta-godwit and adapts it to the Pi: separate partitions
and a real factory reset, picks the DRM card that drives the display, and names
the header I2C bus for the GNSS receiver.

It also shortens start-up: the kernel boots `quiet`, and the firmware skips
its rainbow splash and any boot delay (`disable_splash=1`, `boot_delay=0`).
