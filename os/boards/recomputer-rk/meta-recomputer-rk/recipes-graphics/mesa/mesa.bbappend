# Mali-G610 (RK3588, panthor kernel driver) and Mali-G52 (RK3576, panfrost):
# Mesa's panfrost driver covers both. It needs libclc for its precompiled
# shaders. OE-core only enables GPU drivers by default on x86, so without
# this the image renders in software.
PACKAGECONFIG:append:recomputer-rk = " panfrost libclc"
