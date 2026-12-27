// The driver (xcc / one-cc) accepts the modes and options in docs/spec/tool-cli.md §1.
// RUN: %xcc -E -P --target=linux-nolibc -DANSWER=42 %s -o %t.i
// RUN: FileCheck --check-prefix=PRE %s < %t.i
// PRE: int value = 42;
// RUN: %xcc -fsyntax-only --target=linux-nolibc -std=c11 -ffreestanding -w -DANSWER=42 %s
// RUN: %xcc -S -O2 --features int --target linux-nolibc -DANSWER=42 -o - %s | FileCheck --check-prefix=ASM %s
// ASM: main:
// RUN: %xcc -c -O0 --target linux-nolibc -DANSWER=42 -o %t.o %s
// RUN: %xcc -S -emit-llvm -O0 --target linux-nolibc -DANSWER=42 -o - %s | FileCheck --check-prefix=IR %s
// IR: define{{.*}}@main

#ifndef ANSWER
#define ANSWER 0
#endif
int value = ANSWER;

int main(void) {
    return value;
}
