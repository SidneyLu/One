    .section .text.vectors, "ax"
    .balign 2048
    .globl vectors
vectors:
    /* Current EL with SP0 */
    .balign 128
    b       vec_sync
    .balign 128
    b       vec_irq
    .balign 128
    b       vec_fiq
    .balign 128
    b       vec_serr

    /* Current EL with SPx */
    .balign 128
    b       vec_sync
    .balign 128
    b       vec_irq
    .balign 128
    b       vec_fiq
    .balign 128
    b       vec_serr

    /* Lower EL using AArch64 */
    .balign 128
    b       vec_sync
    .balign 128
    b       vec_irq
    .balign 128
    b       vec_fiq
    .balign 128
    b       vec_serr

    /* Lower EL using AArch32 */
    .balign 128
    b       vec_sync
    .balign 128
    b       vec_irq
    .balign 128
    b       vec_fiq
    .balign 128
    b       vec_serr

.macro SAVE_REGS
    sub     sp, sp, #272
    stp     x0,  x1,  [sp, #0]
    stp     x2,  x3,  [sp, #16]
    stp     x4,  x5,  [sp, #32]
    stp     x6,  x7,  [sp, #48]
    stp     x8,  x9,  [sp, #64]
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
    str     x30,      [sp, #240]
    mrs     x9, elr_el1
    mrs     x10, spsr_el1
    stp     x9,  x10, [sp, #248]
    mrs     x9, sp_el0
    str     x9,       [sp, #264]
.endm

.macro RESTORE_REGS
    ldr     x9,       [sp, #264]
    msr     sp_el0, x9
    ldp     x9,  x10, [sp, #248]
    msr     elr_el1, x9
    msr     spsr_el1, x10
    ldp     x0,  x1,  [sp, #0]
    ldp     x2,  x3,  [sp, #16]
    ldp     x4,  x5,  [sp, #32]
    ldp     x6,  x7,  [sp, #48]
    ldp     x8,  x9,  [sp, #64]
    ldp     x10, x11, [sp, #80]
    ldp     x12, x13, [sp, #96]
    ldp     x14, x15, [sp, #112]
    ldp     x16, x17, [sp, #128]
    ldp     x18, x19, [sp, #144]
    ldp     x20, x21, [sp, #160]
    ldp     x22, x23, [sp, #176]
    ldp     x24, x25, [sp, #192]
    ldp     x26, x27, [sp, #208]
    ldp     x28, x29, [sp, #224]
    ldr     x30,      [sp, #240]
    add     sp, sp, #272
    eret
.endm

vec_sync:
    SAVE_REGS
    mov     x0, sp
    bl      trap_sync
    RESTORE_REGS

vec_irq:
    SAVE_REGS
    mov     x0, sp
    bl      trap_irq
    RESTORE_REGS

vec_fiq:
vec_serr:
    SAVE_REGS
    mov     x0, sp
    bl      trap_unexpected
    RESTORE_REGS

    .text
    .globl trap_set_vbar
trap_set_vbar:
    msr     vbar_el1, x0
    isb
    ret

    .globl irq_enable
irq_enable:
    msr     daifclr, #2
    ret

    .globl irq_disable
irq_disable:
    msr     daifset, #2
    ret

    .globl cpu_wfi
cpu_wfi:
    wfi
    ret

    .globl timer_read_cntfrq
timer_read_cntfrq:
    mrs     x0, cntfrq_el0
    ret

    .globl timer_write_tval
timer_write_tval:
    msr     cntp_tval_el0, x0
    ret

    .globl timer_write_ctl
timer_write_ctl:
    msr     cntp_ctl_el0, x0
    ret

    .globl sys_read_esr
sys_read_esr:
    mrs     x0, esr_el1
    ret

    .globl sys_read_far
sys_read_far:
    mrs     x0, far_el1
    ret
