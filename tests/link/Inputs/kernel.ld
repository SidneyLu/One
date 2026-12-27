/* A kernel-style script: high-half virtual addresses, physical load addresses via AT(),
 * PROVIDE, ALIGN and /DISCARD/ -- the subset one-ld must support (docs/spec/tool-cli.md §7). */
ENTRY(_start)
KERNEL_VBASE = 0xffff000000000000;
SECTIONS
{
    . = KERNEL_VBASE + 0x40080000;
    .text : AT(0x40080000) {
        KEEP(*(.text.boot))
        *(.text .text.*)
    }
    . = ALIGN(4096);
    .rodata : AT(ADDR(.rodata) - KERNEL_VBASE) { *(.rodata .rodata.*) }
    . = ALIGN(4096);
    .data : AT(ADDR(.data) - KERNEL_VBASE) { *(.data .data.*) }
    .bss : AT(ADDR(.bss) - KERNEL_VBASE) {
        __bss_start = .;
        *(.bss .bss.*)
        __bss_end = .;
    }
    . = ALIGN(16);
    PROVIDE(_end = .);
    kernel_size = _end - ADDR(.text);
    /DISCARD/ : { *(.comment) *(.note.GNU-stack) }
}
