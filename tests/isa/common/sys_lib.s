// Library for the hand-written sys tests (linked through "lib" in tests/isa/sys/onetest.json).
//
//   sys_vectors       vector table: every entry saves x0-x30, ELR_EL1 and SPSR_EL1 in a frame on
//                     SP_EL1 and calls sys_exc_handler(x0 = entry index 0-15, x1 = frame). The
//                     handler may change the frame (for example the saved ELR) and returns; the
//                     entry then restores every register from the frame and executes ERET.
//   sys_exc_handler   weak default: prints the index, ESR_EL1 and ELR_EL1, then exits with 254
//   sys_puts          x0 = NUL-terminated string
//   sys_put_hex       x0 = value, printed as 16 hex digits and a newline
//   sys_fail          x0 = exit code: prints "FAIL code <hex>" and exits; does not return
//   sys_mmu_build     identity page tables (below); x0 = L1, x1 = L2, x2 = L3 table (4 KB aligned)
//   sys_mmu_on        x0 = TTBR0_EL1: default MAIR and TCR, TLB invalidation, MMU and caches on
//   sys_mmu_enable    TLB invalidation, then MMU and caches on (MAIR/TCR/TTBRs already set)
//   sys_mmu_off       MMU and caches off, TLB invalidated
//   sys_l3_entry      x0 = VA in 0x40000000-0x401fffff: returns the address of its L3 descriptor
//   sys_gic_init      enables the GICv2 distributor and CPU interface, GICC_PMR = 0xff
//   sys_gic_enable    x0 = INTID: sets its bit in GICD_ISENABLERn
//
// Frame: x0-x30 at 8 * n, ELR at 248, SPSR at 256 (272 bytes). Entry index: 0-3 current EL with
// SP_EL0 (sync, IRQ, FIQ, SError), 4-7 current EL with SP_ELx, 8-11 lower EL (AArch64).
// The helpers follow AAPCS64: x19-x29 are preserved, x0-x18 and x30 are not.
//
// Page tables built by sys_mmu_build (TCR.T0SZ = 25: 39-bit VAs, walks start at level 1):
//   L1[0]        1 GB block at PA 0: Device-nGnRnE (MAIR index 1), EL1 RW, UXN, PXN (MMIO)
//   L1[1]        table -> L2
//   L2[0]        table -> L3: 512 pages of 4 KB for 0x40000000-0x401fffff
//   L2[1..511]   2 MB blocks for 0x40200000-0x7fffffff
// Pages and blocks: Normal write-back (MAIR index 0), inner shareable, AF = 1, AP = 00
// (EL1 RW, EL0 no access), UXN = 1, PXN = 0. Everything else is unmapped.
// MAIR: index 0 = 0xff (Normal WB), 1 = 0x00 (Device-nGnRnE), 2 = 0x44 (Normal non-cacheable).
// Default TCR = 0x1b5993519: T0SZ 25, IRGN0/ORGN0 WB, SH0 inner, TG0 4 KB, T1SZ 25, EPD1 = 1,
// IRGN1/ORGN1 WB, SH1 inner, TG1 4 KB, IPS 36 bits, 8-bit ASIDs.

    .text
    .globl  sys_puts
sys_puts:
    mov     x1, x0
    mov     x0, #4                  // SYS_WRITE0
    hlt     #0xf000
    ret

    .globl  sys_put_hex
sys_put_hex:
    sub     sp, sp, #32
    mov     x2, #15
1:  and     x3, x0, #15
    cmp     x3, #10
    b.lo    2f
    add     x3, x3, #39             // 'a' - '0' - 10
2:  add     x3, x3, #48
    strb    w3, [sp, x2]
    lsr     x0, x0, #4
    subs    x2, x2, #1
    b.ge    1b
    mov     w3, #10
    strb    w3, [sp, #16]
    strb    wzr, [sp, #17]
    mov     x1, sp
    mov     x0, #4
    hlt     #0xf000
    add     sp, sp, #32
    ret

    .globl  sys_fail
sys_fail:
    mov     x19, x0
    adr     x0, fail_msg
    bl      sys_puts
    mov     x0, x19
    bl      sys_put_hex
    mov     x2, x19
    b       crt_exit

    .weak   sys_exc_handler
sys_exc_handler:
    mov     x19, x0
    adr     x0, unexpected_msg
    bl      sys_puts
    mov     x0, x19
    bl      sys_put_hex
    mrs     x0, esr_el1
    bl      sys_put_hex
    mrs     x0, elr_el1
    bl      sys_put_hex
    mov     x2, #254
    b       crt_exit

    .globl  sys_mmu_build
sys_mmu_build:
    adr     x3, sys_l3_base
    str     x2, [x3]
    movz    x4, #0x0405             // L1[0]: device block at PA 0
    movk    x4, #0x0060, lsl #48
    str     x4, [x0]
    orr     x4, x1, #3              // L1[1]: table -> L2
    str     x4, [x0, #8]
    mov     x5, #2
1:  str     xzr, [x0, x5, lsl #3]
    add     x5, x5, #1
    cmp     x5, #512
    b.lo    1b
    orr     x4, x2, #3              // L2[0]: table -> L3
    str     x4, [x1]
    movz    x4, #0x0701             // L2[i]: 2 MB block at 0x40000000 + i * 2 MB
    movk    x4, #0x4000, lsl #16
    movk    x4, #0x0040, lsl #48
    mov     x5, #1
2:  add     x6, x4, x5, lsl #21
    str     x6, [x1, x5, lsl #3]
    add     x5, x5, #1
    cmp     x5, #512
    b.lo    2b
    movz    x4, #0x0703             // L3[i]: 4 KB page at 0x40000000 + i * 4 KB
    movk    x4, #0x4000, lsl #16
    movk    x4, #0x0040, lsl #48
    mov     x5, #0
3:  add     x6, x4, x5, lsl #12
    str     x6, [x2, x5, lsl #3]
    add     x5, x5, #1
    cmp     x5, #512
    b.lo    3b
    ret

    .globl  sys_mmu_on
sys_mmu_on:
    movz    x1, #0x00ff
    movk    x1, #0x0044, lsl #16
    msr     mair_el1, x1
    movz    x1, #0x3519
    movk    x1, #0xb599, lsl #16
    movk    x1, #0x0001, lsl #32
    msr     tcr_el1, x1
    msr     ttbr0_el1, x0
    isb
    .globl  sys_mmu_enable
sys_mmu_enable:
    dsb     ish
    tlbi    vmalle1
    dsb     ish
    isb
    mrs     x1, sctlr_el1
    orr     x1, x1, #1              // M
    orr     x1, x1, #4              // C
    orr     x1, x1, #0x1000         // I
    msr     sctlr_el1, x1
    isb
    ret

    .globl  sys_mmu_off
sys_mmu_off:
    mrs     x1, sctlr_el1
    and     x1, x1, #0xfffffffffffffffe
    and     x1, x1, #0xfffffffffffffffb
    and     x1, x1, #0xffffffffffffefff
    msr     sctlr_el1, x1
    isb
    tlbi    vmalle1
    dsb     ish
    isb
    ret

    .globl  sys_l3_entry
sys_l3_entry:
    ubfx    x1, x0, #12, #9
    adr     x2, sys_l3_base
    ldr     x2, [x2]
    add     x0, x2, x1, lsl #3
    ret

    .globl  sys_gic_init
sys_gic_init:
    movz    x0, #0x0800, lsl #16    // GICD_CTLR
    mov     w1, #1
    str     w1, [x0]
    movz    x0, #0x0801, lsl #16
    mov     w1, #0xff
    str     w1, [x0, #4]            // GICC_PMR
    mov     w1, #1
    str     w1, [x0]                // GICC_CTLR
    ret

    .globl  sys_gic_enable
sys_gic_enable:
    movz    x1, #0x0800, lsl #16
    add     x1, x1, #0x100          // GICD_ISENABLER0
    lsr     x2, x0, #5
    add     x1, x1, x2, lsl #2
    and     x3, x0, #31
    mov     w4, #1
    lsl     w4, w4, w3
    str     w4, [x1]
    ret

    .balign 2048
    .globl  sys_vectors
sys_vectors:
    sub     sp, sp, #272
    stp     x0, x1, [sp]
    mov     x0, #0
    b       sys_vector_common
    .balign 128
    sub     sp, sp, #272
    stp     x0, x1, [sp]
    mov     x0, #1
    b       sys_vector_common
    .balign 128
    sub     sp, sp, #272
    stp     x0, x1, [sp]
    mov     x0, #2
    b       sys_vector_common
    .balign 128
    sub     sp, sp, #272
    stp     x0, x1, [sp]
    mov     x0, #3
    b       sys_vector_common
    .balign 128
    sub     sp, sp, #272
    stp     x0, x1, [sp]
    mov     x0, #4
    b       sys_vector_common
    .balign 128
    sub     sp, sp, #272
    stp     x0, x1, [sp]
    mov     x0, #5
    b       sys_vector_common
    .balign 128
    sub     sp, sp, #272
    stp     x0, x1, [sp]
    mov     x0, #6
    b       sys_vector_common
    .balign 128
    sub     sp, sp, #272
    stp     x0, x1, [sp]
    mov     x0, #7
    b       sys_vector_common
    .balign 128
    sub     sp, sp, #272
    stp     x0, x1, [sp]
    mov     x0, #8
    b       sys_vector_common
    .balign 128
    sub     sp, sp, #272
    stp     x0, x1, [sp]
    mov     x0, #9
    b       sys_vector_common
    .balign 128
    sub     sp, sp, #272
    stp     x0, x1, [sp]
    mov     x0, #10
    b       sys_vector_common
    .balign 128
    sub     sp, sp, #272
    stp     x0, x1, [sp]
    mov     x0, #11
    b       sys_vector_common
    .balign 128
    sub     sp, sp, #272
    stp     x0, x1, [sp]
    mov     x0, #12
    b       sys_vector_common
    .balign 128
    sub     sp, sp, #272
    stp     x0, x1, [sp]
    mov     x0, #13
    b       sys_vector_common
    .balign 128
    sub     sp, sp, #272
    stp     x0, x1, [sp]
    mov     x0, #14
    b       sys_vector_common
    .balign 128
    sub     sp, sp, #272
    stp     x0, x1, [sp]
    mov     x0, #15
    b       sys_vector_common
    .balign 128
sys_vector_common:
    stp     x2, x3, [sp, #16]
    stp     x4, x5, [sp, #32]
    stp     x6, x7, [sp, #48]
    stp     x8, x9, [sp, #64]
    stp     x10, x11, [sp, #80]
    stp     x12, x13, [sp, #96]
    stp     x14, x15, [sp, #112]
    stp     x16, x17, [sp, #128]
    stp     x18, x19, [sp, #144]
    stp     x20, x21, [sp, #160]
    stp     x22, x23, [sp, #176]
    stp     x24, x25, [sp, #192]
    stp     x26, x27, [sp, #208]
    stp     x28, x29, [sp, #224]
    mrs     x2, elr_el1
    stp     x30, x2, [sp, #240]
    mrs     x2, spsr_el1
    str     x2, [sp, #256]
    mov     x1, sp
    bl      sys_exc_handler
    ldr     x2, [sp, #256]
    msr     spsr_el1, x2
    ldp     x30, x2, [sp, #240]
    msr     elr_el1, x2
    ldp     x28, x29, [sp, #224]
    ldp     x26, x27, [sp, #208]
    ldp     x24, x25, [sp, #192]
    ldp     x22, x23, [sp, #176]
    ldp     x20, x21, [sp, #160]
    ldp     x18, x19, [sp, #144]
    ldp     x16, x17, [sp, #128]
    ldp     x14, x15, [sp, #112]
    ldp     x12, x13, [sp, #96]
    ldp     x10, x11, [sp, #80]
    ldp     x8, x9, [sp, #64]
    ldp     x6, x7, [sp, #48]
    ldp     x4, x5, [sp, #32]
    ldp     x2, x3, [sp, #16]
    ldp     x0, x1, [sp]
    add     sp, sp, #272
    eret

    .section .rodata.sys, "a"
fail_msg:
    .asciz  "FAIL code "
unexpected_msg:
    .asciz  "FAIL unexpected exception (index, ESR, ELR):\n"

    .bss
    .balign 8
sys_l3_base:
    .skip   8
