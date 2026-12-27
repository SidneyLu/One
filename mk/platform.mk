# Where programs run. The concrete command lines live in tools/onetest/platform.py
# so that `make run` and the tests launch QEMU, one-emu and one-cpu identically.
#
# System platform for OneOS and bare-metal tests: qemu | emu | rtl
PLATFORM ?= qemu
# User-mode runner for Linux static executables: qemu (qemu-aarch64) | emu (one-emu --user)
USER_RUN ?= qemu
# Display and input devices: off | on (window via WSLg) | headless (devices present, no window)
GUI      ?= off
# Networking: user (slirp NAT, host port forwarding) | netsim (multi-node testbed) | off
NET      ?= user
# SVE vector length in bits used by bare-metal SVE tests and by one-emu by default.
SVE_VL   ?= 256

export PLATFORM USER_RUN GUI NET SVE_VL
