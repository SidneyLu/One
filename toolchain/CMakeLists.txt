file(MAKE_DIRECTORY "${ONE_GEN_DIR}")

# tc-02: add toolchain/tblgen.cmake. Append generated headers (under
# ${ONE_GEN_DIR}) to ONE_TBLGEN_OUTPUTS and define the commands that write them.
set(ONE_TBLGEN_OUTPUTS "")
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tblgen.cmake")
    include("${CMAKE_CURRENT_SOURCE_DIR}/tblgen.cmake")
endif()
if(ONE_TBLGEN_OUTPUTS)
    add_custom_target(one-tblgen-headers DEPENDS ${ONE_TBLGEN_OUTPUTS})
endif()

file(GLOB_RECURSE LIB_SRCS CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/lib/*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/target/*.c")
set(ONETC "")
if(LIB_SRCS)
    add_library(onetc STATIC ${LIB_SRCS})
    one_host_apply(onetc)
    one_place(onetc ARCHIVE "${ONE_ARTIFACT_DIR}/toolchain")
    set_target_properties(onetc PROPERTIES OUTPUT_NAME onetc)
    target_include_directories(onetc PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${ONE_GEN_DIR}")
    if(TARGET one-tblgen-headers)
        add_dependencies(onetc one-tblgen-headers)
    endif()
    set(ONETC onetc)
endif()

file(GLOB TOOL_SRCS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tools/*/*.c")
set(TOOL_NAMES "")
foreach(src ${TOOL_SRCS})
    get_filename_component(dir "${src}" DIRECTORY)
    get_filename_component(name "${dir}" NAME)
    list(APPEND TOOL_${name}_SRCS "${src}")
    list(APPEND TOOL_NAMES "${name}")
endforeach()
list(REMOVE_DUPLICATES TOOL_NAMES)
if(NOT TOOL_NAMES)
    message(FATAL_ERROR "toolchain/tools has no tool sources")
endif()

set(ONE_TOOLS "")
foreach(name ${TOOL_NAMES})
    add_executable(${name} ${TOOL_${name}_SRCS})
    one_host_apply(${name})
    one_place(${name} RUNTIME "${ONE_ARTIFACT_DIR}/toolchain/bin")
    target_include_directories(${name} PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${ONE_GEN_DIR}")
    target_link_libraries(${name} PRIVATE m)
    if(ONETC)
        target_link_libraries(${name} PRIVATE ${ONETC})
    endif()
    if(TARGET one-tblgen-headers)
        add_dependencies(${name} one-tblgen-headers)
    endif()
    list(APPEND ONE_TOOLS ${name})
endforeach()

add_custom_target(toolchain DEPENDS ${ONE_TOOLS})

add_subdirectory(libc)
if(NOT DEFINED ONE_HAS_LIBC)
    set(ONE_HAS_LIBC NO)
endif()
set(ONE_HAS_LIBC "${ONE_HAS_LIBC}" PARENT_SCOPE)
