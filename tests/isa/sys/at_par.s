// AT S1E1R/S1E1W/S1E0R/S1E0W write the result to PAR_EL1 and never take an exception:
// success gives F = 0, the PA and the memory attribute (ATTR = MAIR byte); failure gives F = 1 and
// FST = translation fault (0b0001LL) or permission fault (0b0011LL) with the level.
    .text
    .globl  test_main
test_main:
    stp     x29, x30, [sp, #-16]!
    adr     x0, sys_vectors
    msr     vbar_el1, x0
    isb
    adr     x0, l1
    adr     x1, l2
    adr     x2, l3
    bl      sys_mmu_build
    movz    x0, #0x4018, lsl #16    // EL1 read-only
    bl      sys_l3_entry
    ldr     x1, [x0]
    orr     x1, x1, #0x80
    str     x1, [x0]
    movz    x0, #0x4018, lsl #16    // EL0 read-write
    add     x0, x0, #0x1000
    bl      sys_l3_entry
    ldr     x1, [x0]
    orr     x1, x1, #0x40
    str     x1, [x0]
    movz    x0, #0x4018, lsl #16    // EL0 read-only
    add     x0, x0, #0x2000
    bl      sys_l3_entry
    ldr     x1, [x0]
    orr     x1, x1, #0xc0
    str     x1, [x0]
    movz    x0, #0x4018, lsl #16    // invalid descriptor
    add     x0, x0, #0x3000
    bl      sys_l3_entry
    ldr     x1, [x0]
    and     x1, x1, #0xfffffffffffffffe
    str     x1, [x0]
    adr     x0, l1
    bl      sys_mmu_on
    movz    x19, #0x4018, lsl #16
    adr     x20, cell
    at      s1e1r, x20              // 1: EL1 read of a normal page
    mov     x2, x20
    mov     x3, #0xff
    mov     x0, #1
    bl      expect_ok
    at      s1e1w, x20
    mov     x2, x20
    mov     x3, #0xff
    mov     x0, #2
    bl      expect_ok
    at      s1e0r, x20              // EL1-only page seen from EL0: permission, level 3
    mov     x2, #0x1f
    mov     x0, #3
    bl      expect_fault
    at      s1e1w, x19              // EL1 read-only page
    mov     x2, #0x1f
    mov     x0, #4
    bl      expect_fault
    at      s1e1r, x19
    mov     x2, x19
    mov     x3, #0xff
    mov     x0, #5
    bl      expect_ok
    add     x21, x19, #0x1000       // EL0 read-write page
    at      s1e0r, x21
    mov     x2, x21
    mov     x3, #0xff
    mov     x0, #6
    bl      expect_ok
    at      s1e0w, x21
    mov     x2, x21
    mov     x3, #0xff
    mov     x0, #7
    bl      expect_ok
    add     x21, x19, #0x2000       // EL0 read-only page
    at      s1e0w, x21
    mov     x2, #0x1f
    mov     x0, #8
    bl      expect_fault
    at      s1e0r, x21
    mov     x2, x21
    mov     x3, #0xff
    mov     x0, #9
    bl      expect_ok
    add     x21, x19, #0x3000       // invalid L3 descriptor: translation, level 3
    at      s1e1r, x21
    mov     x2, #0x0f
    mov     x0, #10
    bl      expect_fault
    movz    x21, #0x8000, lsl #16   // invalid L1 entry: translation, level 1
    at      s1e1r, x21
    mov     x2, #0x0b
    mov     x0, #11
    bl      expect_fault
    movz    x21, #0x0900, lsl #16   // the UART: Device-nGnRnE (ATTR 0x00)
    at      s1e1r, x21
    mov     x2, x21
    mov     x3, #0
    mov     x0, #12
    bl      expect_ok
    bl      sys_mmu_off
    mov     x0, #0
    ldp     x29, x30, [sp], #16
    ret

expect_ok:                          // x0 = code, x2 = VA (identity: PA = VA), x3 = ATTR
    isb
    mrs     x1, par_el1
    tbnz    x1, #0, 1f
    and     x4, x1, #0xfffffffff000
    and     x5, x2, #0xfffffffffffff000
    cmp     x4, x5
    b.ne    1f
    lsr     x4, x1, #56
    cmp     x4, x3
    b.ne    1f
    ret
1:  mov     x19, x0
    mov     x0, x1
    bl      sys_put_hex
    mov     x0, x19
    b       sys_fail

expect_fault:                       // x0 = code, x2 = expected PAR[6:0] (FST << 1 | F)
    isb
    mrs     x1, par_el1
    and     x4, x1, #0x7f
    cmp     x4, x2
    b.ne    1b
    ret

    .data
    .balign 8
cell:
    .quad   0

    .bss
    .balign 4096
l1: .skip   4096
l2: .skip   4096
l3: .skip   4096
