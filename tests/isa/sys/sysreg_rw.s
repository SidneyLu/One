// System registers: CurrentEL/SPSel/DAIF at reset, read-back of writable registers, and the
// ID register fields One-virt requires (checked loosely where QEMU -cpu max reports more).
    .text
    .globl  test_main
test_main:
    stp     x29, x30, [sp, #-16]!
    mrs     x1, currentel
    mov     x0, #1
    cmp     x1, #4
    b.ne    sys_fail
    mrs     x1, spsel
    mov     x0, #2
    cmp     x1, #1
    b.ne    sys_fail
    mrs     x1, daif
    mov     x0, #3
    cmp     x1, #0x3c0
    b.ne    sys_fail
    movz    x2, #0x1234
    movk    x2, #0x5678, lsl #16
    movk    x2, #0x9abc, lsl #32
    movk    x2, #0xdef0, lsl #48
    msr     tpidr_el0, x2
    mrs     x1, tpidr_el0
    mov     x0, #4
    cmp     x1, x2
    b.ne    sys_fail
    msr     tpidr_el1, x2
    mrs     x1, tpidr_el1
    mov     x0, #5
    cmp     x1, x2
    b.ne    sys_fail
    msr     tpidrro_el0, x2
    mrs     x1, tpidrro_el0
    mov     x0, #6
    cmp     x1, x2
    b.ne    sys_fail
    msr     mair_el1, x2
    mrs     x1, mair_el1
    mov     x0, #7
    cmp     x1, x2
    b.ne    sys_fail
    msr     elr_el1, x2
    mrs     x1, elr_el1
    mov     x0, #8
    cmp     x1, x2
    b.ne    sys_fail
    msr     far_el1, x2
    mrs     x1, far_el1
    mov     x0, #9
    cmp     x1, x2
    b.ne    sys_fail
    msr     ttbr0_el1, x2
    mrs     x1, ttbr0_el1
    mov     x0, #10
    cmp     x1, x2
    b.ne    sys_fail
    msr     ttbr1_el1, x2
    mrs     x1, ttbr1_el1
    mov     x0, #11
    cmp     x1, x2
    b.ne    sys_fail
    msr     ttbr0_el1, xzr
    msr     ttbr1_el1, xzr
    msr     sp_el0, x2
    mrs     x1, sp_el0
    mov     x0, #12
    cmp     x1, x2
    b.ne    sys_fail
    movz    x2, #0x5678
    movk    x2, #0x1234, lsl #16
    msr     contextidr_el1, x2
    mrs     x1, contextidr_el1
    mov     x0, #13
    cmp     x1, x2
    b.ne    sys_fail
    movz    x2, #0x03c5
    movk    x2, #0xf000, lsl #16
    msr     spsr_el1, x2
    mrs     x1, spsr_el1
    mov     x0, #14
    cmp     x1, x2
    b.ne    sys_fail
    movz    x2, #0x0042
    movk    x2, #0x5600, lsl #16
    msr     esr_el1, x2
    mrs     x1, esr_el1
    mov     x0, #15
    cmp     x1, x2
    b.ne    sys_fail
    adr     x2, aligned_table
    msr     vbar_el1, x2
    mrs     x1, vbar_el1
    mov     x0, #16
    cmp     x1, x2
    b.ne    sys_fail
    movz    x2, #0x3519
    movk    x2, #0xb599, lsl #16
    movk    x2, #0x0001, lsl #32
    msr     tcr_el1, x2
    mrs     x1, tcr_el1
    mov     x0, #17
    cmp     x1, x2
    b.ne    sys_fail
    msr     tcr_el1, xzr
    mov     x2, #3
    msr     cntkctl_el1, x2
    mrs     x1, cntkctl_el1
    mov     x0, #18
    cmp     x1, x2
    b.ne    sys_fail
    movz    x2, #0x0010, lsl #16    // FPEN = 01
    msr     cpacr_el1, x2
    mrs     x1, cpacr_el1
    mov     x0, #19
    cmp     x1, x2
    b.ne    sys_fail
    movz    x2, #0x0033, lsl #16
    msr     cpacr_el1, x2
    isb
    mov     x2, #3
    msr     zcr_el1, x2
    mrs     x1, zcr_el1
    mov     x0, #20
    and     x1, x1, #15
    cmp     x1, x2
    b.ne    sys_fail
    mov     x2, #1                  // back to the crt default (VL = 256)
    msr     zcr_el1, x2
    isb
    movz    x2, #0x0123
    msr     par_el1, x2
    mrs     x1, par_el1
    mov     x0, #21
    cmp     x1, x2
    b.ne    sys_fail
    // ID registers
    mrs     x1, id_aa64pfr0_el1
    ubfx    x2, x1, #4, #4          // EL1: 1 (AArch64) or 2 (AArch64 + AArch32)
    sub     x2, x2, #1
    mov     x0, #22
    cmp     x2, #1
    b.hi    sys_fail
    ubfx    x2, x1, #16, #4         // FP implemented
    mov     x0, #23
    cmp     x2, #15
    b.eq    sys_fail
    ubfx    x2, x1, #20, #4         // AdvSIMD implemented
    mov     x0, #24
    cmp     x2, #15
    b.eq    sys_fail
    ubfx    x2, x1, #32, #4         // SVE
    mov     x0, #25
    cmp     x2, #1
    b.lo    sys_fail
    mrs     x1, id_aa64zfr0_el1
    and     x2, x1, #15             // SVEver >= 1: SVE2
    mov     x0, #26
    cmp     x2, #1
    b.lo    sys_fail
    mrs     x1, id_aa64isar0_el1
    ubfx    x2, x1, #20, #4         // Atomic >= 2: LSE
    mov     x0, #27
    cmp     x2, #2
    b.lo    sys_fail
    mrs     x1, id_aa64mmfr0_el1
    ubfx    x2, x1, #28, #4         // TGran4 = 0: 4 KB granule supported
    mov     x0, #28
    cbnz    x2, sys_fail
    and     x2, x1, #15             // PARange >= 1 (36 bits)
    mov     x0, #29
    cmp     x2, #1
    b.lo    sys_fail
    mrs     x1, mpidr_el1
    mov     x0, #30
    tbz     x1, #31, sys_fail       // RES1
    mrs     x1, cntfrq_el0
    movz    x2, #0xaca0
    movk    x2, #0x03b9, lsl #16    // 62 500 000
    mov     x0, #31
    cmp     x1, x2
    b.ne    sys_fail
    mov     x0, #0
    ldp     x29, x30, [sp], #16
    ret

    .balign 2048
aligned_table:
    nop
