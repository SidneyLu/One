# Cross compilation goes through tools/onetest xcc so the replacement knobs apply.
# one_xcc(OUTPUT path DEPENDS file-or-target... ARGS xcc-arguments...)

set(ONE_ONETEST "${CMAKE_SOURCE_DIR}/tools/onetest")
set(ONE_GEN_DIR "${ONE_ARTIFACT_DIR}/toolchain/gen")

set(ONE_ENV "BUILD=${ONE_ARTIFACT_DIR}")
foreach(knob FE_IMPL OPT_IMPL LLC_IMPL MC_IMPL LD_IMPL LIBC_IMPL AR_IMPL LLI_IMPL
        OBJDUMP_IMPL READELF_IMPL PLATFORM USER_RUN GUI NET SVE_VL)
    list(APPEND ONE_ENV "${knob}=${${knob}}")
endforeach()

function(one_xcc_tool_deps out)
    set(deps)
    if(FE_IMPL STREQUAL "one")
        list(APPEND deps one-cc)
    endif()
    if(OPT_IMPL STREQUAL "one")
        list(APPEND deps one-opt)
    endif()
    if(LLC_IMPL STREQUAL "one")
        list(APPEND deps one-llc)
    endif()
    if(MC_IMPL STREQUAL "one")
        list(APPEND deps one-mc)
    endif()
    if(LD_IMPL STREQUAL "one")
        list(APPEND deps one-ld)
    endif()
    if(AR_IMPL STREQUAL "one")
        list(APPEND deps one-ar)
    endif()
    set(${out} ${deps} PARENT_SCOPE)
endfunction()

function(one_xcc)
    cmake_parse_arguments(X "" "OUTPUT" "DEPENDS;ARGS" ${ARGN})
    if(NOT X_OUTPUT)
        message(FATAL_ERROR "one_xcc needs OUTPUT")
    endif()
    get_filename_component(_dir "${X_OUTPUT}" DIRECTORY)
    one_xcc_tool_deps(_tools)
    add_custom_command(
        OUTPUT "${X_OUTPUT}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${_dir}"
        COMMAND ${CMAKE_COMMAND} -E env ${ONE_ENV}
                ${Python3_EXECUTABLE} ${ONE_ONETEST} xcc ${X_ARGS}
        DEPENDS ${X_DEPENDS} ${_tools}
        VERBATIM
        COMMENT "xcc ${X_OUTPUT}")
endfunction()
