// Data directives, alignment and string escapes (checked with the reference objdump).
// RUN: %mc -triple=aarch64 -filetype=obj %s -o %t.o
// RUN: %ref_objdump -s -j .data -j .rodata %t.o | FileCheck %s
// AUTOCHECK: %ref_mc -triple=aarch64 -filetype=obj %s -o %t.o && %ref_objdump -s -j .data -j .rodata %t.o
    .data
start:
    .byte   1, 2, 0x7f, 255, -1, 'A', '\n'
    .balign 4
    .hword  0x1234, -2
    .short  0x5678
    .2byte  7
    .word   0xdeadbeef, 1 << 20, (3 + 4) * 5
    .long   -1
    .4byte  start - start + 9
    .p2align 3
    .quad   0x0123456789abcdef
    .xword  -2
    .8byte  12345678901234
    .ascii  "abc", "de\t\"q\"\\"
    .asciz  "nul"
    .string "str"
    .zero   5
    .skip   3, 0xaa
    .align  4
    .byte   0x55
    .set    SIZE, . - start
    .word   SIZE

    .section .rodata, "a"
    .balign 8
table:
    .quad   table, 0
    .word   0x11223344
// CHECK: Contents{{[[:space:]]+}}of{{[[:space:]]+}}section{{[[:space:]]+}}.data:
// CHECK: 0000{{[[:space:]]+}}01027fff{{[[:space:]]+}}ff410a00{{[[:space:]]+}}3412feff{{[[:space:]]+}}78560700{{[[:space:]]+}}.....A..4...xV..
// CHECK: 0010{{[[:space:]]+}}efbeadde{{[[:space:]]+}}00001000{{[[:space:]]+}}23000000{{[[:space:]]+}}ffffffff{{[[:space:]]+}}........#.......
// CHECK: 0020{{[[:space:]]+}}09000000{{[[:space:]]+}}00000000{{[[:space:]]+}}efcdab89{{[[:space:]]+}}67452301{{[[:space:]]+}}............gE#.
// CHECK: 0030{{[[:space:]]+}}feffffff{{[[:space:]]+}}ffffffff{{[[:space:]]+}}f22fce73{{[[:space:]]+}}3a0b0000{{[[:space:]]+}}........./.s:...
// CHECK: 0040{{[[:space:]]+}}61626364{{[[:space:]]+}}65092271{{[[:space:]]+}}225c6e75{{[[:space:]]+}}6c007374{{[[:space:]]+}}abcde."q"\nul.st
// CHECK: 0050{{[[:space:]]+}}72000000{{[[:space:]]+}}000000aa{{[[:space:]]+}}aaaa0000{{[[:space:]]+}}00000000{{[[:space:]]+}}r...............
// CHECK: 0060{{[[:space:]]+}}55610000{{[[:space:]]+}}00{{[[:space:]]+}}Ua...
// CHECK: Contents{{[[:space:]]+}}of{{[[:space:]]+}}section{{[[:space:]]+}}.rodata:
// CHECK: 0000{{[[:space:]]+}}00000000{{[[:space:]]+}}00000000{{[[:space:]]+}}00000000{{[[:space:]]+}}00000000{{[[:space:]]+}}................
// CHECK: 0010{{[[:space:]]+}}44332211{{[[:space:]]+}}D3".
