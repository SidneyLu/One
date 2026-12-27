/* Hand count for tests/emu/perf/cache.py. See docs/spec/tool-cli.md §9.
 *
 * Executed instructions (hlt included, the branch after it is not):
 *   setup 2 + first scan 4*64 + reset 2 + second scan 4*64 + exit 3 = 519
 * Guest loads: one ldr per iteration, 128 in total, touching 64 distinct 64-byte lines
 * (buf is 4KB and 4KB-aligned, so the 4KB working set fits in a 32KB cache).
 * First scan: 64 compulsory misses. Second scan: 64 hits. No stores.
 * l1d.access = 128, l1d.miss = 64. adr and the semihosting implementation's own reads do not count.
 */
    .section .text.start, "ax"
    .globl _start
_start:
    adr     x0, buf
    movz    x1, #64
1:
    ldr     x2, [x0]
    add     x0, x0, #64
    sub     x1, x1, #1
    cbnz    x1, 1b
    adr     x0, buf
    movz    x1, #64
2:
    ldr     x2, [x0]
    add     x0, x0, #64
    sub     x1, x1, #1
    cbnz    x1, 2b
    adr     x1, block
    movz    x0, #0x18
    hlt     #0xf000
3:  b       3b

    .section .rodata, "a"
    .balign 8
block:
    .quad   0x20026, 0

    .section .bss, "aw"
    .balign 4096
buf:
    .zero   4096
