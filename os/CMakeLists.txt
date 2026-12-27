set(KERNEL_CFLAGS -O2 -ffreestanding -fno-builtin -nostdinc
    -I "${CMAKE_CURRENT_SOURCE_DIR}/kernel"
    -I "${CMAKE_CURRENT_SOURCE_DIR}/kernel/include")
set(USER_CFLAGS -O2 -nostdinc
    -I "${CMAKE_SOURCE_DIR}/toolchain/libc/include"
    -I "${CMAKE_CURRENT_SOURCE_DIR}/gui/libgui")

file(GLOB_RECURSE KSRCS CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/kernel/*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/kernel/*.s"
    "${CMAKE_CURRENT_SOURCE_DIR}/kernel/*.S")
if(NOT KSRCS)
    add_custom_target(kernel
        COMMAND ${CMAKE_COMMAND} -E echo "OneOS kernel: no sources yet (docs/labs/os/os-01.md)"
        VERBATIM)
else()
    set(KOBJS "")
    foreach(src ${KSRCS})
        file(RELATIVE_PATH rel "${CMAKE_CURRENT_SOURCE_DIR}/kernel" "${src}")
        set(obj "${ONE_ARTIFACT_DIR}/os/kobj/${rel}.o")
        one_xcc(OUTPUT "${obj}" DEPENDS "${src}"
            ARGS --target baremetal --features ${KERNEL_FEATURES} ${KERNEL_CFLAGS}
                 -c "${src}" -o "${obj}")
        list(APPEND KOBJS "${obj}")
    endforeach()
    set(kernel_elf "${ONE_ARTIFACT_DIR}/os/kernel.elf")
    set(kernel_ld "${CMAKE_CURRENT_SOURCE_DIR}/kernel/kernel.ld")
    one_xcc(OUTPUT "${kernel_elf}" DEPENDS ${KOBJS} "${kernel_ld}"
        ARGS --target baremetal --features ${KERNEL_FEATURES}
             -T "${kernel_ld}" -o "${kernel_elf}" ${KOBJS})
    add_custom_target(kernel DEPENDS "${kernel_elf}")
endif()

if(NOT ONE_HAS_LIBC)
    add_custom_target(user
        COMMAND ${CMAKE_COMMAND} -E echo "OneOS user: one-libc not built yet (docs/labs/tc/tc-05.md), skipping"
        VERBATIM)
    add_custom_target(gui
        COMMAND ${CMAKE_COMMAND} -E echo "OneOS gui: one-libc not built yet (docs/labs/tc/tc-05.md), skipping"
        VERBATIM)
else()
    set(libgui "")
    file(GLOB LIBGUI_SRCS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/gui/libgui/*.c")
    if(LIBGUI_SRCS)
        set(gui_objs "")
        foreach(src ${LIBGUI_SRCS})
            get_filename_component(n "${src}" NAME_WE)
            set(obj "${ONE_ARTIFACT_DIR}/os/guiobj/${n}.o")
            one_xcc(OUTPUT "${obj}" DEPENDS "${src}"
                ARGS --target oneos --features ${USER_FEATURES} ${USER_CFLAGS}
                     -c "${src}" -o "${obj}")
            list(APPEND gui_objs "${obj}")
        endforeach()
        set(libgui "${ONE_ARTIFACT_DIR}/os/libgui.a")
        one_xcc(OUTPUT "${libgui}" DEPENDS ${gui_objs} ARGS ar rcs "${libgui}" ${gui_objs})
    endif()

    set(USER_BINS "")
    file(GLOB USER_SINGLES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/user/*.c")
    foreach(src ${USER_SINGLES})
        get_filename_component(n "${src}" NAME_WE)
        set(bin "${ONE_ARTIFACT_DIR}/os/rootfs/bin/${n}")
        one_xcc(OUTPUT "${bin}" DEPENDS "${src}"
            ARGS --target oneos --features ${USER_FEATURES} ${USER_CFLAGS} -o "${bin}" "${src}")
        list(APPEND USER_BINS "${bin}")
    endforeach()
    file(GLOB USER_KIDS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/user/*")
    foreach(kid ${USER_KIDS})
        if(IS_DIRECTORY "${kid}")
            file(GLOB srcs CONFIGURE_DEPENDS "${kid}/*.c")
            if(srcs)
                get_filename_component(n "${kid}" NAME)
                set(bin "${ONE_ARTIFACT_DIR}/os/rootfs/bin/${n}")
                one_xcc(OUTPUT "${bin}" DEPENDS ${srcs}
                    ARGS --target oneos --features ${USER_FEATURES} ${USER_CFLAGS} -o "${bin}" ${srcs})
                list(APPEND USER_BINS "${bin}")
            endif()
        endif()
    endforeach()
    if(USER_BINS)
        add_custom_target(user DEPENDS ${USER_BINS})
    else()
        add_custom_target(user)
    endif()

    set(GUI_BINS "")
    file(GLOB GUI_KIDS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/gui/*")
    foreach(kid ${GUI_KIDS})
        if(IS_DIRECTORY "${kid}")
            get_filename_component(n "${kid}" NAME)
            if(n STREQUAL "libgui")
                continue()
            endif()
            file(GLOB srcs CONFIGURE_DEPENDS "${kid}/*.c")
            if(srcs)
                set(bin "${ONE_ARTIFACT_DIR}/os/rootfs/bin/${n}")
                set(extra "")
                if(libgui)
                    list(APPEND extra "${libgui}")
                endif()
                one_xcc(OUTPUT "${bin}" DEPENDS ${srcs} ${extra}
                    ARGS --target oneos --features ${USER_FEATURES} ${USER_CFLAGS}
                         -o "${bin}" ${srcs} ${extra})
                list(APPEND GUI_BINS "${bin}")
            endif()
        endif()
    endforeach()
    if(GUI_BINS)
        add_custom_target(gui DEPENDS ${GUI_BINS})
    else()
        add_custom_target(gui)
    endif()
endif()

add_executable(mkfs "${CMAKE_CURRENT_SOURCE_DIR}/mkfs/main.c")
one_host_apply(mkfs)
one_place(mkfs RUNTIME "${ONE_ARTIFACT_DIR}/os")

add_custom_target(image
    COMMAND bash "${CMAKE_SOURCE_DIR}/cmake/os-image.sh" "${ONE_ARTIFACT_DIR}" "${CMAKE_SOURCE_DIR}"
    DEPENDS mkfs)

add_custom_target(os ALL DEPENDS kernel user gui mkfs image)
add_dependencies(os toolchain)
