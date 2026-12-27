    .text
    .globl fpu_enable_el1
fpu_enable_el1:
    mrs     x0, cpacr_el1
    orr     x0, x0, #(3 << 20)  /* FPEN */
    orr     x0, x0, #(3 << 16)  /* ZEN */
    msr     cpacr_el1, x0
    isb
    ret

    .globl fpu_read_id_pfr0
fpu_read_id_pfr0:
    mrs     x0, id_aa64pfr0_el1
    ret

    .globl fpu_read_zcr_len
fpu_read_zcr_len:
    mrs     x0, s3_0_c1_c2_0    /* ZCR_EL1 */
    and     x0, x0, #0xf
    ret
