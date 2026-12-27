cmake_minimum_required(VERSION 3.16)
project(One LANGUAGES C CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(cmake/options.cmake)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
include(cmake/xcc.cmake)

message(STATUS "One artifacts -> ${ONE_ARTIFACT_DIR}")
message(STATUS "Knobs: FE=${FE_IMPL} OPT=${OPT_IMPL} LLC=${LLC_IMPL} MC=${MC_IMPL} LD=${LD_IMPL} LIBC=${LIBC_IMPL} PLATFORM=${PLATFORM}")

add_subdirectory(arch/emu)
add_subdirectory(toolchain)
add_subdirectory(os)
add_subdirectory(arch/rtl)

# Course commands. `make test LAB=...` still works; these targets are the same
# runner for a pure CMake workflow. Environment variables set on the build
# command (LAB, SUITE, FE_IMPL, ...) win over the cache.
set(ONE_COURSE_DEFS
    -DROOT=${CMAKE_SOURCE_DIR}
    -DPYTHON=${Python3_EXECUTABLE}
    -DBUILD_DIR=${ONE_ARTIFACT_DIR}
    -DFE_IMPL=${FE_IMPL} -DOPT_IMPL=${OPT_IMPL} -DLLC_IMPL=${LLC_IMPL}
    -DMC_IMPL=${MC_IMPL} -DLD_IMPL=${LD_IMPL} -DLIBC_IMPL=${LIBC_IMPL}
    -DAR_IMPL=${AR_IMPL} -DLLI_IMPL=${LLI_IMPL}
    -DOBJDUMP_IMPL=${OBJDUMP_IMPL} -DREADELF_IMPL=${READELF_IMPL}
    -DPLATFORM=${PLATFORM} -DUSER_RUN=${USER_RUN} -DGUI=${GUI}
    -DNET=${NET} -DSVE_VL=${SVE_VL})

function(one_course name action)
    add_custom_target(${name}
        COMMAND ${CMAKE_COMMAND} ${ONE_COURSE_DEFS} -DACTION=${action}
                -P ${CMAKE_SOURCE_DIR}/cmake/course.cmake
        USES_TERMINAL
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        VERBATIM)
endfunction()

one_course(test test)
one_course(status status)
one_course(validate-ref validate-ref)
one_course(golden golden)
one_course(run boot)
one_course(note note)
one_course(print-config config)
one_course(doctor doctor)
