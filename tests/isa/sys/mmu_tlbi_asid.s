// ASIDs and TLB maintenance: two address spaces (ASID 1 and 2, TCR.A1 = 0, 8-bit ASIDs) map the
// same VA (0x200000, non-global) to different pages while sharing a global identity block for the
// code. Switching TTBR0 needs no TLBI; after changing a descriptor, TLBI ASIDE1, VAE1, VAAE1,
// VALE1 and VMALLE1 each make the new mapping visible. (Nothing relies on stale TLB entries.)
    .text
    .globl  test_main
test_main:
    stp     x29, x30, [sp, #-16]!
    adr     x0, sys_vectors
    msr     vbar_el1, x0
    isb
    movz    x19, #0x0020, lsl #16   // X = 0x200000
    adr     x9, pages               // three physical pages with different contents
    mov     x1, #0x1111
    str     x1, [x9]
    mov     x1, #0x2222
    str     x1, [x9, #4096]
    mov     x1, #0x3333
    str     x1, [x9, #8192]
    adr     x20, l1_a
    adr     x21, l3_a
    adr     x22, l1_b
    adr     x23, l3_b
    adr     x0, l1_a
    adr     x1, l2_a
    mov     x2, x21
    bl      build_space
    adr     x0, l1_b
    adr     x1, l2_b
    mov     x2, x23
    bl      build_space
    mov     x0, x9                  // A: X -> page 0, B: X -> page 1
    bl      page_desc
    str     x0, [x21]
    add     x0, x9, #4096
    bl      page_desc
    str     x0, [x23]
    movz    x1, #0x00ff
    movk    x1, #0x0044, lsl #16
    msr     mair_el1, x1
    movz    x1, #0x3519
    movk    x1, #0xb599, lsl #16
    movk    x1, #0x0001, lsl #32
    msr     tcr_el1, x1
    orr     x24, x20, #0x1000000000000      // TTBR0 for ASID 1
    orr     x25, x22, #0x2000000000000      // TTBR0 for ASID 2
    msr     ttbr0_el1, x24
    isb
    bl      sys_mmu_enable
    mov     x2, #0x1111
    mov     x0, #1
    bl      expect
    msr     ttbr0_el1, x25          // switch to ASID 2
    isb
    mov     x2, #0x2222
    mov     x0, #2
    bl      expect
    msr     ttbr0_el1, x24          // back to ASID 1
    isb
    mov     x2, #0x1111
    mov     x0, #3
    bl      expect
    add     x0, x9, #8192           // A: X -> page 2, TLBI ASIDE1 (ASID 1)
    bl      page_desc
    str     x0, [x21]
    dsb     ishst
    movz    x1, #0x0001, lsl #48
    tlbi    aside1, x1
    dsb     ish
    isb
    mov     x2, #0x3333
    mov     x0, #4
    bl      expect
    mov     x0, x9                  // A: X -> page 0, TLBI VAE1 (ASID 1, X)
    bl      page_desc
    str     x0, [x21]
    dsb     ishst
    lsr     x1, x19, #12
    orr     x1, x1, #0x1000000000000
    tlbi    vae1, x1
    dsb     ish
    isb
    mov     x2, #0x1111
    mov     x0, #5
    bl      expect
    msr     ttbr0_el1, x25          // ASID 2: X -> page 2, TLBI VAAE1 (all ASIDs)
    isb
    add     x0, x9, #8192
    bl      page_desc
    str     x0, [x23]
    dsb     ishst
    lsr     x1, x19, #12
    tlbi    vaae1, x1
    dsb     ish
    isb
    mov     x2, #0x3333
    mov     x0, #6
    bl      expect
    mov     x0, x9                  // ASID 2: X -> page 0, TLBI VALE1 (last level, ASID 2)
    bl      page_desc
    str     x0, [x23]
    dsb     ishst
    lsr     x1, x19, #12
    orr     x1, x1, #0x2000000000000
    tlbi    vale1, x1
    dsb     ish
    isb
    mov     x2, #0x1111
    mov     x0, #7
    bl      expect
    add     x0, x9, #4096           // both spaces change, TLBI VMALLE1
    bl      page_desc
    str     x0, [x21]
    str     x0, [x23]
    dsb     ishst
    tlbi    vmalle1
    dsb     ish
    isb
    mov     x2, #0x2222
    mov     x0, #8
    bl      expect
    msr     ttbr0_el1, x24
    isb
    mov     x2, #0x2222
    mov     x0, #9
    bl      expect
    bl      sys_mmu_off
    mov     x0, #0
    ldp     x29, x30, [sp], #16
    ret

expect:                             // x0 = failure code, x2 = value expected at X
    ldr     x1, [x19]
    cmp     x1, x2
    b.ne    sys_fail
    ret

page_desc:                          // x0 = PA: non-global Normal page descriptor (AF, EL1 RW, UXN)
    movz    x1, #0x0f03
    movk    x1, #0x0040, lsl #48
    orr     x0, x0, x1
    ret

build_space:                        // x0 = L1, x1 = L2, x2 = L3
    orr     x3, x1, #3              // L1[0] -> L2
    str     x3, [x0]
    movz    x3, #0x0701             // L1[1]: global identity block for RAM
    movk    x3, #0x4000, lsl #16
    movk    x3, #0x0040, lsl #48
    str     x3, [x0, #8]
    orr     x3, x2, #3              // L2[1] -> L3 (VA 0x200000-0x3fffff)
    str     x3, [x1, #8]
    ret

    .bss
    .balign 4096
pages:
    .skip   3 * 4096
l1_a:
    .skip   4096
l2_a:
    .skip   4096
l3_a:
    .skip   4096
l1_b:
    .skip   4096
l2_b:
    .skip   4096
l3_b:
    .skip   4096
