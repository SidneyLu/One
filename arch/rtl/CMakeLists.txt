find_program(VERILATOR verilator
    HINTS "$ENV{HOME}/.local/oss-cad-suite/bin" "$ENV{HOME}/.local/verilator/bin")

if(NOT IS_ABSOLUTE "${RTL_DIR}")
    set(RTL_ABS "${CMAKE_CURRENT_SOURCE_DIR}/${RTL_DIR}")
else()
    set(RTL_ABS "${RTL_DIR}")
endif()
file(GLOB_RECURSE RTL_SRCS CONFIGURE_DEPENDS "${RTL_ABS}/*.sv" "${RTL_ABS}/*.v")
file(GLOB SIM_SRCS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/sim/*.cpp")
file(GLOB SIM_HDRS CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/sim/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/sim/include/*.svh")

set(SIM_BIN "${ONE_ARTIFACT_DIR}/rtl/one-cpu-sim")

if(NOT VERILATOR)
    add_custom_target(rtl ALL
        COMMAND ${CMAKE_COMMAND} -E echo "rtl: Verilator not found, run 'bash scripts/setup.sh --user' (skipping)"
        VERBATIM)
    add_custom_target(rtl-lint
        COMMAND ${CMAKE_COMMAND} -E echo "rtl: Verilator not found, run 'bash scripts/setup.sh --user' (skipping)"
        VERBATIM)
elseif(NOT RTL_SRCS)
    add_custom_target(rtl ALL
        COMMAND ${CMAKE_COMMAND} -E echo "rtl: no RTL sources in ${RTL_ABS} (docs/labs/rtl/rtl-01.md), skipping"
        VERBATIM)
    add_custom_target(rtl-lint
        COMMAND ${CMAKE_COMMAND} -E echo "rtl: no RTL sources in ${RTL_ABS} (docs/labs/rtl/rtl-01.md), skipping"
        VERBATIM)
else()
    set(OBJDIR "${ONE_ARTIFACT_DIR}/rtl/obj_dir")
    set(V_CFLAGS "-std=c++17 -O2 -I${CMAKE_CURRENT_SOURCE_DIR}/sim -I${CMAKE_SOURCE_DIR}/arch/emu/include -DONE_VLEN=${VLEN}")
    set(V_FLAGS
        --cc --exe --build -j 0 -O2 --top-module one_cpu_top
        -GVLEN=${VLEN} +define+ONE_VLEN=${VLEN}
        -Wno-fatal -Wno-DECLFILENAME -Wno-UNUSEDSIGNAL -Wno-UNUSEDPARAM
        -I${RTL_ABS} -I${CMAKE_CURRENT_SOURCE_DIR}/sim/include
        -Mdir "${OBJDIR}" -o one-cpu-sim
        -CFLAGS "${V_CFLAGS}")
    set(V_DEPS ${RTL_SRCS} ${SIM_SRCS} ${SIM_HDRS})
    if(ONE_TRACE)
        list(APPEND V_FLAGS --trace-fst -CFLAGS -DONE_TRACE=1)
    endif()
    if(ONE_DIFFTEST)
        list(APPEND V_FLAGS -CFLAGS -DONE_DIFFTEST=1
            -LDFLAGS "${ONE_ARTIFACT_DIR}/emu/libemu.a -lm")
        list(APPEND V_DEPS libemu)
    endif()
    add_custom_command(
        OUTPUT "${SIM_BIN}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${ONE_ARTIFACT_DIR}/rtl"
        COMMAND ${VERILATOR} ${V_FLAGS} ${RTL_SRCS} ${SIM_SRCS}
        COMMAND ${CMAKE_COMMAND} -E copy "${OBJDIR}/one-cpu-sim" "${SIM_BIN}"
        DEPENDS ${V_DEPS}
        VERBATIM
        COMMENT "verilator one-cpu-sim")
    add_custom_target(rtl ALL DEPENDS "${SIM_BIN}")
    set_property(TARGET rtl PROPERTY ADDITIONAL_CLEAN_FILES "${OBJDIR}")
    add_dependencies(rtl emu)
    add_custom_target(rtl-lint
        COMMAND ${VERILATOR} --lint-only -Wall --top-module one_cpu_top
                -GVLEN=${VLEN} +define+ONE_VLEN=${VLEN}
                -I${RTL_ABS} -I${CMAKE_CURRENT_SOURCE_DIR}/sim/include ${RTL_SRCS}
        USES_TERMINAL
        VERBATIM)
endif()
