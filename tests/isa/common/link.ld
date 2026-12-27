/* Bare-metal ISA tests. Test data and results live at fixed addresses so that the
 * "probe" and "check" variants of a generated test see identical data layouts.
 * Everything stays within 1 MiB of the code so that `adr` (a mini instruction) reaches it. */
ENTRY(_start)
SECTIONS
{
    . = 0x40080000;
    .text : { *(.text.start) *(.text .text.*) }
    .rodata : { *(.rodata .rodata.*) }
    . = 0x40100000;
    .data : { *(.data .data.*) }
    . = 0x40140000;
    .bss : { *(.bss .bss.*) }
    . = 0x40170000;
    __stack_top = .;
}
