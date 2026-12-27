// Local branches resolve at assembly time: numeric labels (1b/1f), .L labels, .inst, NOP padding.
// RUN: %mc -triple=aarch64 -filetype=obj %s -o %t.o
// RUN: %ref_objdump -d --no-show-raw-insn %t.o | FileCheck %s
// RUN: %ref_readelf -r %t.o | not grep R_AARCH64
// AUTOCHECK: %ref_mc -triple=aarch64 -filetype=obj %s -o %t.o && %ref_objdump -d --no-show-raw-insn %t.o
    .text
    .globl  start
start:
1:  subs    x0, x0, #1
    b.ne    1b
    cbz     x1, 1f
    tbnz    w2, #5, .Lout
    b       2f
1:  add     x1, x1, #1
2:  bl      .Lsub
.Lout:
    adr     x3, 1b
    ldr     x4, .Lconst
    .inst   0xd503201f
    .balign 32
    ret
.Lsub:
    ret
    .balign 8
.Lconst:
    .quad   0x1122334455667788
// CHECK: Disassembly{{[[:space:]]+}}of{{[[:space:]]+}}section{{[[:space:]]+}}.text:
// CHECK: 0000000000000000{{[[:space:]]+}}<start>:
// CHECK: 0:{{[[:space:]]+}}subs{{[[:space:]]+}}x0,{{[[:space:]]+}}x0,{{[[:space:]]+}}#0x1
// CHECK: 4:{{[[:space:]]+}}b.ne{{[[:space:]]+}}0x0{{[[:space:]]+}}<start>
// CHECK: 8:{{[[:space:]]+}}cbz{{[[:space:]]+}}x1,{{[[:space:]]+}}0x14{{[[:space:]]+}}<start+0x14>
// CHECK: c:{{[[:space:]]+}}tbnz{{[[:space:]]+}}w2,{{[[:space:]]+}}#0x5,{{[[:space:]]+}}0x1c{{[[:space:]]+}}<start+0x1c>
// CHECK: 10:{{[[:space:]]+}}b{{[[:space:]]+}}0x18{{[[:space:]]+}}<start+0x18>
// CHECK: 14:{{[[:space:]]+}}add{{[[:space:]]+}}x1,{{[[:space:]]+}}x1,{{[[:space:]]+}}#0x1
// CHECK: 18:{{[[:space:]]+}}bl{{[[:space:]]+}}0x44{{[[:space:]]+}}<start+0x44>
// CHECK: 1c:{{[[:space:]]+}}adr{{[[:space:]]+}}x3,{{[[:space:]]+}}0x14{{[[:space:]]+}}<start+0x14>
// CHECK: 20:{{[[:space:]]+}}ldr{{[[:space:]]+}}x4,{{[[:space:]]+}}0x48{{[[:space:]]+}}<start+0x48>
// CHECK: 24:{{[[:space:]]+}}nop
// CHECK: 28:{{[[:space:]]+}}nop
// CHECK: 2c:{{[[:space:]]+}}nop
// CHECK: 30:{{[[:space:]]+}}nop
// CHECK: 34:{{[[:space:]]+}}nop
// CHECK: 38:{{[[:space:]]+}}nop
// CHECK: 3c:{{[[:space:]]+}}nop
// CHECK: 40:{{[[:space:]]+}}ret
// CHECK: 44:{{[[:space:]]+}}ret
// CHECK: 48:{{[[:space:]]+}}88{{[[:space:]]+}}77{{[[:space:]]+}}66{{[[:space:]]+}}55{{[[:space:]]+}}.word{{[[:space:]]+}}0x55667788
// CHECK: 4c:{{[[:space:]]+}}44{{[[:space:]]+}}33{{[[:space:]]+}}22{{[[:space:]]+}}11{{[[:space:]]+}}.word{{[[:space:]]+}}0x11223344
