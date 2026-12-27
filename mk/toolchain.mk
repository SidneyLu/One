# Replacement knobs: each stage is either the reference tool (ref) or your own (one).
# They are exported so that tools/onetest (tests) and `$(XCC)` (OneOS builds) see them.
#
# Front end:       ref = clang          one = one-cc
FE_IMPL      ?= ref
# Middle end:      ref = opt            one = one-opt
OPT_IMPL     ?= ref
# Back end:        ref = llc            one = one-llc
LLC_IMPL     ?= ref
# Assembler:       ref = llvm-mc        one = one-mc
MC_IMPL      ?= ref
# Linker:          ref = ld.lld         one = one-ld
LD_IMPL      ?= ref
# C library:       ref = glibc          one = one-libc   (OneOS programs always use one-libc)
LIBC_IMPL    ?= ref
# Secondary tools, defaulting to the reference implementation.
AR_IMPL      ?= $(LD_IMPL)
LLI_IMPL     ?= ref
OBJDUMP_IMPL ?= ref
READELF_IMPL ?= ref

export FE_IMPL OPT_IMPL LLC_IMPL MC_IMPL LD_IMPL LIBC_IMPL AR_IMPL LLI_IMPL OBJDUMP_IMPL READELF_IMPL
