// Permission faults (4 KB pages; only EC, WnR and DFSC/IFSC of ESR_EL1 are checked):
//   EL1 store to an EL1 read-only page        data abort EC 0x25, WnR, DFSC 0b001111
//   EL1 branch into a PXN page                instruction abort EC 0x21, IFSC 0b001111
//   EL0 store to an EL0 read-only page        data abort EC 0x24, WnR
//   EL0 load from an EL1-only page            data abort EC 0x24
//   EL0 branch into a UXN page                instruction abort EC 0x20
// while the allowed accesses (EL1 reads of the read-only page, EL0 reads and writes of its own
// page, EL0 execution of an EL0 page) succeed. FAR_EL1 holds the faulting address.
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
    movz    x0, #0x4018, lsl #16    // EL1 read-only (AP = 10)
    bl      sys_l3_entry
    ldr     x1, [x0]
    orr     x1, x1, #0x80
    str     x1, [x0]
    movz    x0, #0x4018, lsl #16    // PXN page
    add     x0, x0, #0x1000
    bl      sys_l3_entry
    ldr     x1, [x0]
    orr     x1, x1, #0x20000000000000
    str     x1, [x0]
    movz    x0, #0x4018, lsl #16    // EL0 data page: RW at EL0 (AP = 01)
    add     x0, x0, #0x2000
    bl      sys_l3_entry
    ldr     x1, [x0]
    orr     x1, x1, #0x40
    str     x1, [x0]
    movz    x0, #0x4018, lsl #16    // EL0 read-only (AP = 11)
    add     x0, x0, #0x3000
    bl      sys_l3_entry
    ldr     x1, [x0]
    orr     x1, x1, #0xc0
    str     x1, [x0]
    movz    x0, #0x4018, lsl #16    // readable at EL0 but UXN (AP = 11, UXN = 1)
    add     x0, x0, #0x5000
    bl      sys_l3_entry
    ldr     x1, [x0]
    orr     x1, x1, #0xc0
    str     x1, [x0]
    adr     x0, el0_page            // EL0 code: AP = 11, UXN = 0
    bl      sys_l3_entry
    ldr     x1, [x0]
    orr     x1, x1, #0xc0
    and     x1, x1, #0xffbfffffffffffff
    str     x1, [x0]
    adr     x0, l1
    bl      sys_mmu_on
    adr     x20, log
    movz    x21, #0x4018, lsl #16
    ldr     x3, [x21]               // EL1 read of the read-only page: fine
    str     x3, [x21]               // EL1 write: permission fault
    movz    x22, #0x4018, lsl #16
    add     x22, x22, #0x1000
    blr     x22                     // PXN: instruction abort
    movz    x23, #0x4018, lsl #16   // registers for EL0:
    add     x23, x23, #0x2000       //   x23 EL0 read-write page
    add     x24, x23, #0x1000       //   x24 EL0 read-only page
    add     x25, x23, #0x2000       //   x25 EL1-only page
    add     x26, x23, #0x3000       //   x26 UXN page
    msr     sp_el0, x24             // the stack grows down through the EL0 read-write page
    adr     x0, el0_page
    msr     elr_el1, x0
    msr     spsr_el1, xzr
    eret
back_in_el1:
    ldr     x1, [x20]               // number of logged exceptions
    mov     x0, #1
    cmp     x1, #6
    b.ne    sys_fail
    adr     x9, expected
    add     x10, x20, #8
    mov     x11, #0
1:  ldp     x1, x2, [x10], #16      // logged ESR, FAR
    ldp     x3, x4, [x9], #16       // expected ESR, FAR
    add     x0, x11, #2
    cmp     x1, x3
    b.ne    2f
    cmp     x2, x4
    b.ne    2f
    add     x11, x11, #1
    cmp     x11, #5                 // the sixth entry is the SVC
    b.lo    1b
    mov     x0, #9                  // what EL0 stored in its own page
    ldr     x2, [x23]
    cmp     x2, #42
    b.ne    sys_fail
    bl      sys_mmu_off
    mov     x0, #0
    ldp     x29, x30, [sp], #16
    ret
2:  mov     x19, x0
    mov     x0, x1
    bl      sys_put_hex
    mov     x0, x2
    bl      sys_put_hex
    mov     x0, x19
    b       sys_fail

    .globl  sys_exc_handler
sys_exc_handler:
    adr     x2, log
    ldr     x3, [x2]
    add     x4, x2, #8
    add     x4, x4, x3, lsl #4
    mrs     x5, esr_el1
    and     w6, w5, #0xfc00007f
    mrs     x7, far_el1
    stp     x6, x7, [x4]
    add     x3, x3, #1
    str     x3, [x2]
    lsr     x5, x5, #26
    cmp     x5, #0x15
    b.eq    3f
    cmp     x5, #0x22
    b.lo    2f
    ldr     x3, [x1, #248]          // data abort: skip the access
    add     x3, x3, #4
    str     x3, [x1, #248]
    ret
2:  ldr     x3, [x1, #240]          // instruction abort: return to the caller (x30)
    str     x3, [x1, #248]
    ret
3:  adr     x3, back_in_el1         // SVC from EL0: back to EL1
    str     x3, [x1, #248]
    mov     x3, #0x3c5
    str     x3, [x1, #256]
    ret

    .balign 4096
el0_page:                           // runs at EL0
    mov     x1, #42
    str     x1, [x23]               // own page: fine
    ldr     x2, [x23]
    stp     x1, x2, [sp, #-16]!
    ldr     x3, [x24]               // read-only page: reading is fine
    str     x3, [x24]               // writing faults
    ldr     x3, [x25]               // EL1-only page: faults
    adr     x30, 1f
    br      x26                     // UXN: faults, returns to x30
1:  ldp     x1, x2, [sp], #16
    svc     #0
    b       .

    .data
    .balign 8
expected:                           // ESR (EC, WnR, DFSC/IFSC), FAR
    .quad   0x9400004f, 0x40180000
    .quad   0x8400000f, 0x40181000
    .quad   0x9000004f, 0x40183000
    .quad   0x9000000f, 0x40184000
    .quad   0x8000000f, 0x40185000
log:                                // count, then (ESR, FAR) pairs
    .quad   0
    .skip   128

    .bss
    .balign 4096
l1: .skip   4096
l2: .skip   4096
l3: .skip   4096
