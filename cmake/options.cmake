# Host flags, replacement knobs, and where finished binaries are written.
# tools/onetest looks for them under <repo>/build unless BUILD is set.

set(ONE_ARTIFACT_DIR "${CMAKE_SOURCE_DIR}/build" CACHE PATH
    "Directory for one-emu, one-cc, one-libc, the kernel and one-cpu-sim")

set(ONE_SANITIZE OFF CACHE BOOL "Build host programs with address and undefined sanitizers")
set(EMU_PKGS "" CACHE STRING "pkg-config packages linked into one-emu (sdl2 slirp)")
set(VLEN "128" CACHE STRING "SVE vector length parameter passed to the RTL (128 or 256)")
set(DIFFTEST "0" CACHE STRING "Link libemu into one-cpu-sim and compile in the difftest hooks")
set(TRACE "0" CACHE STRING "Build one-cpu-sim with FST tracing")
set(RTL_DIR "src" CACHE STRING "RTL sources, relative to arch/rtl or absolute")

set(KERNEL_FEATURES "int" CACHE STRING "ISA level for the OneOS kernel")
set(USER_FEATURES "int" CACHE STRING "ISA level for OneOS user programs")
set(LIBC_FEATURES "int" CACHE STRING "ISA level for one-libc")

set(FE_IMPL "ref" CACHE STRING "ref = clang, one = one-cc")
set(OPT_IMPL "ref" CACHE STRING "ref = opt, one = one-opt")
set(LLC_IMPL "ref" CACHE STRING "ref = llc, one = one-llc")
set(MC_IMPL "ref" CACHE STRING "ref = llvm-mc, one = one-mc")
set(LD_IMPL "ref" CACHE STRING "ref = ld.lld, one = one-ld")
set(LIBC_IMPL "ref" CACHE STRING "ref = glibc, one = one-libc")
set(AR_IMPL "" CACHE STRING "ref = llvm-ar, one = one-ar; empty follows LD_IMPL")
set(LLI_IMPL "ref" CACHE STRING "ref = lli, one = one-lli")
set(OBJDUMP_IMPL "ref" CACHE STRING "ref = llvm-objdump, one = one-objdump")
set(READELF_IMPL "ref" CACHE STRING "ref = llvm-readelf, one = one-readelf")
set(PLATFORM "qemu" CACHE STRING "qemu, emu or rtl")
set(USER_RUN "qemu" CACHE STRING "qemu or emu")
set(GUI "off" CACHE STRING "off, on or headless")
set(NET "user" CACHE STRING "user, netsim or off")
set(SVE_VL "256" CACHE STRING "Default SVE vector length in bits")

function(one_choice name)
    set(allowed ${ARGN})
    if("${${name}}" IN_LIST allowed)
        return()
    endif()
    message(FATAL_ERROR "${name}=${${name}}: expected one of ${allowed}")
endfunction()

if(AR_IMPL STREQUAL "")
    set(AR_IMPL "${LD_IMPL}")
endif()

foreach(stage FE OPT LLC MC LD LIBC AR LLI OBJDUMP READELF)
    set_property(CACHE ${stage}_IMPL PROPERTY STRINGS ref one)
    one_choice(${stage}_IMPL ref one)
endforeach()
one_choice(PLATFORM qemu emu rtl)
one_choice(USER_RUN qemu emu)
one_choice(GUI off on headless)
one_choice(NET user netsim off)
foreach(level KERNEL_FEATURES USER_FEATURES LIBC_FEATURES)
    one_choice(${level} mini int sys fp neon sve2)
endforeach()

set_property(CACHE PLATFORM PROPERTY STRINGS qemu emu rtl)
set_property(CACHE USER_RUN PROPERTY STRINGS qemu emu)
set_property(CACHE GUI PROPERTY STRINGS off on headless)
set_property(CACHE NET PROPERTY STRINGS user netsim off)

function(one_enabled var out)
    if("${${var}}" MATCHES "^(1|ON|YES|TRUE|on|yes|true)$")
        set(${out} ON PARENT_SCOPE)
    else()
        set(${out} OFF PARENT_SCOPE)
    endif()
endfunction()

one_enabled(ONE_SANITIZE ONE_SANITIZE_ON)
one_enabled(DIFFTEST ONE_DIFFTEST)
one_enabled(TRACE ONE_TRACE)

set(ONE_HOST_C_OPTIONS -O2 -g -Wall -Wextra -Wno-unused-parameter)
set(ONE_HOST_LINK_OPTIONS "")
if(ONE_SANITIZE_ON)
    list(APPEND ONE_HOST_C_OPTIONS -fsanitize=address,undefined -fno-omit-frame-pointer)
    set(ONE_HOST_LINK_OPTIONS -fsanitize=address,undefined)
endif()

function(one_host_apply tgt)
    target_compile_options(${tgt} PRIVATE ${ONE_HOST_C_OPTIONS})
    if(ONE_HOST_LINK_OPTIONS)
        target_link_options(${tgt} PRIVATE ${ONE_HOST_LINK_OPTIONS})
    endif()
    set_target_properties(${tgt} PROPERTIES
        C_STANDARD 11 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
endfunction()

function(one_place tgt kind dest)
    set_target_properties(${tgt} PROPERTIES
        ${kind}_OUTPUT_DIRECTORY "${dest}"
        ${kind}_OUTPUT_DIRECTORY_DEBUG "${dest}"
        ${kind}_OUTPUT_DIRECTORY_RELEASE "${dest}"
        ${kind}_OUTPUT_DIRECTORY_RELWITHDEBINFO "${dest}"
        ${kind}_OUTPUT_DIRECTORY_MINSIZEREL "${dest}")
endfunction()
