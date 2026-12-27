// virtio-mmio slots 0-6 with nothing attached (bare-metal runs attach no devices):
// MagicValue = 0x74726976 ("virt"), Version = 2 (modern interface), DeviceID = 0.
    .text
    .globl  test_main
test_main:
    stp     x29, x30, [sp, #-16]!
    movz    x19, #0x0a00, lsl #16
    movz    w4, #0x6976
    movk    w4, #0x7472, lsl #16
    mov     x20, #0
1:  add     x2, x19, x20, lsl #9
    ldr     w3, [x2]
    mov     x0, #1
    cmp     w3, w4
    b.ne    sys_fail
    ldr     w3, [x2, #4]
    mov     x0, #2
    cmp     w3, #2
    b.ne    sys_fail
    ldr     w3, [x2, #8]
    mov     x0, #3
    cbnz    w3, sys_fail
    add     x20, x20, #1
    cmp     x20, #7
    b.lo    1b
    mov     x0, #0
    ldp     x29, x30, [sp], #16
    ret
