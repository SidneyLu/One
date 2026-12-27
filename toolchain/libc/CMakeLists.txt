file(GLOB_RECURSE LIBC_SRCS CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.s"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.S")

set(ONE_HAS_LIBC NO PARENT_SCOPE)
if(NOT LIBC_SRCS)
    add_custom_target(libc ALL
        COMMAND ${CMAKE_COMMAND} -E echo "one-libc: no sources yet (docs/labs/tc/tc-05.md)"
        VERBATIM)
    return()
endif()

set(LIBC_CFLAGS -O2 -ffreestanding -fno-builtin -nostdinc -I "${CMAKE_CURRENT_SOURCE_DIR}/include")
set(LIB_OBJS "")
set(CRT_OBJS "")
foreach(src ${LIBC_SRCS})
    file(RELATIVE_PATH rel "${CMAKE_CURRENT_SOURCE_DIR}/src" "${src}")
    set(obj "${ONE_ARTIFACT_DIR}/libc/obj/${rel}.o")
    one_xcc(OUTPUT "${obj}" DEPENDS "${src}"
        ARGS --target linux --features ${LIBC_FEATURES} ${LIBC_CFLAGS} -c "${src}" -o "${obj}")
    if(rel MATCHES "^crt/")
        list(APPEND CRT_OBJS "${obj}")
    else()
        list(APPEND LIB_OBJS "${obj}")
    endif()
endforeach()

set(LIBC_OUTPUTS "")
if(LIB_OBJS)
    set(libc_a "${ONE_ARTIFACT_DIR}/libc/libc.a")
    one_xcc(OUTPUT "${libc_a}" DEPENDS ${LIB_OBJS} ARGS ar rcs "${libc_a}" ${LIB_OBJS})
    list(APPEND LIBC_OUTPUTS "${libc_a}")
endif()
if(CRT_OBJS)
    set(crt1 "${ONE_ARTIFACT_DIR}/libc/crt1.o")
    one_xcc(OUTPUT "${crt1}" DEPENDS ${CRT_OBJS} ARGS relocatable -o "${crt1}" ${CRT_OBJS})
    list(APPEND LIBC_OUTPUTS "${crt1}")
endif()

add_custom_target(libc ALL DEPENDS ${LIBC_OUTPUTS})
set(ONE_HAS_LIBC YES PARENT_SCOPE)
