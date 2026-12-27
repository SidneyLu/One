/* Hand count for tests/emu/perf/bp.py.
 *
 * Outer loop 1000 times. Each time the inner cbnz is taken 3 times and not taken once,
 * then the outer cbnz is taken (999 times) or not taken (the last time).
 * Conditional branches: 4*1000 + 1000 = 5000. No other conditional branches.
 * Instructions: movz + 1000 * (movz + 4*sub + 4*cbnz + sub + cbnz) + adr + movz + hlt
 *             = 1 + 1000*11 + 3 = 11004.
 * gshare:12 sees the period-5 pattern T,T,T,N,T and should mispredict well under 5%
 * after the cold start (an always-taken predictor misses every inner exit, about 20%).
 */
    .section .text.start, "ax"
    .globl _start
_start:
    movz    x0, #1000
1:
    movz    x1, #4
2:
    sub     x1, x1, #1
    cbnz    x1, 2b
    sub     x0, x0, #1
    cbnz    x0, 1b
    adr     x1, block
    movz    x0, #0x18
    hlt     #0xf000
3:  b       3b

    .section .rodata, "a"
    .balign 8
block:
    .quad   0x20026, 0
