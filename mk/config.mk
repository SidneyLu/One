# Shared configuration, included by every Makefile in the repository.
# Target-side tools (clang/LLVM, QEMU, your one-* tools) are resolved by
# tools/onetest (see `make print-config`); this file only covers host builds.

ONE_ROOT := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/..)
BUILD    ?= $(ONE_ROOT)/build
PYTHON   ?= python3

# Test runner and the cross-compiler driver that honours the replacement knobs.
ONETEST  := $(PYTHON) $(ONE_ROOT)/tools/onetest
XCC      := $(ONETEST) xcc

# Host C compiler for one-emu, the toolchain, mkfs and the RTL testbench.
HOST_CC      ?= cc
HOST_CXX     ?= c++
HOST_AR      ?= ar
HOST_CFLAGS  ?= -std=c11 -O2 -g -Wall -Wextra -Wno-unused-parameter
HOST_LDFLAGS ?=
HOST_LIBS    ?=
DEPFLAGS     := -MMD -MP

ifeq ($(SANITIZE),1)
HOST_CFLAGS  += -fsanitize=address,undefined -fno-omit-frame-pointer
HOST_LDFLAGS += -fsanitize=address,undefined
endif

# Verilator 5: OSS CAD Suite, a source build under ~/.local, or PATH.
VERILATOR ?= $(firstword $(wildcard $(HOME)/.local/oss-cad-suite/bin/verilator \
                                    $(HOME)/.local/verilator/bin/verilator) \
                         $(shell command -v verilator 2>/dev/null))
