file(GLOB_RECURSE EMU_SRCS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.c")
set(EMU_LIB_SRCS ${EMU_SRCS})
list(FILTER EMU_LIB_SRCS EXCLUDE REGEX "/main\\.c$")
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/main.c" OR NOT EMU_LIB_SRCS)
    message(FATAL_ERROR "arch/emu/src needs main.c and the library sources")
endif()

add_library(libemu STATIC ${EMU_LIB_SRCS})
one_host_apply(libemu)
one_place(libemu ARCHIVE "${ONE_ARTIFACT_DIR}/emu")
set_target_properties(libemu PROPERTIES OUTPUT_NAME emu)
target_include_directories(libemu PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/src")

add_executable(one-emu "${CMAKE_CURRENT_SOURCE_DIR}/src/main.c")
one_host_apply(one-emu)
one_place(one-emu RUNTIME "${ONE_ARTIFACT_DIR}/emu")
target_link_libraries(one-emu PRIVATE libemu m)

if(NOT EMU_PKGS STREQUAL "")
    find_package(PkgConfig REQUIRED)
    separate_arguments(EMU_PKG_LIST UNIX_COMMAND "${EMU_PKGS}")
    pkg_check_modules(EMU_PC REQUIRED IMPORTED_TARGET ${EMU_PKG_LIST})
    target_link_libraries(one-emu PRIVATE PkgConfig::EMU_PC)
endif()

add_custom_target(emu DEPENDS one-emu libemu)
