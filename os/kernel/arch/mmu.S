    .text
    .globl vm_enable_mmu
    /* x0 = ttbr0_pa, x1 = ttbr1_pa, x2 = mair, x3 = tcr */
vm_enable_mmu:
    msr     mair_el1, x2
    msr     tcr_el1, x3
    msr     ttbr0_el1, x0
    msr     ttbr1_el1, x1
    isb
    mrs     x4, sctlr_el1
    orr     x4, x4, #1          /* M: enable MMU */
    orr     x4, x4, #(1 << 2)   /* C: data cache */
    orr     x4, x4, #(1 << 12)  /* I: instruction cache */
    msr     sctlr_el1, x4
    isb
    ret

    .globl vm_switch_ttbr0
vm_switch_ttbr0:
    msr     ttbr0_el1, x0
    isb
    tlbi    vmalle1
    dsb     sy
    isb
    ret

    .globl vm_tlbi_all
vm_tlbi_all:
    dsb     sy
    tlbi    vmalle1
    dsb     sy
    isb
    ret
