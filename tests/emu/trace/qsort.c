// Compiler-generated code (clang -O2, int level) must trace identically to QEMU (emu-04).
// RUN: %xcc --target baremetal --features int -O2 -c %s -o %t.o
// RUN: %mc -triple=aarch64-none-elf -filetype=obj %tests/isa/common/crt_min.s -o %t.crt.o
// RUN: %ld -T %tests/isa/common/link.ld %t.crt.o %t.o -o %t.elf
// RUN: %emu --system %t.elf --semihosting --trace-commit %t.log | FileCheck %s
// RUN: %qemu_trace %t.elf --emu-log %t.log
// CHECK: PASS

static long data[200];

static unsigned long next_random(unsigned long *state) {
    *state = *state * 6364136223846793005ul + 1442695040888963407ul;
    return *state >> 33;
}

static void quicksort(long *a, int lo, int hi) {
    while (lo < hi) {
        long pivot = a[(lo + hi) / 2];
        int i = lo, j = hi;
        while (i <= j) {
            while (a[i] < pivot)
                i++;
            while (a[j] > pivot)
                j--;
            if (i <= j) {
                long t = a[i];
                a[i] = a[j];
                a[j] = t;
                i++;
                j--;
            }
        }
        if (j - lo < hi - i) {
            quicksort(a, lo, j);
            lo = i;
        } else {
            quicksort(a, i, hi);
            hi = j;
        }
    }
}

int test_main(void) {
    unsigned long seed = 12345;
    long sum_before = 0, sum_after = 0;
    for (int i = 0; i < 200; i++) {
        data[i] = (long)(next_random(&seed) % 100000) - 50000;
        sum_before += data[i];
    }
    quicksort(data, 0, 199);
    for (int i = 0; i < 200; i++) {
        sum_after += data[i];
        if (i && data[i - 1] > data[i])
            return 1;
    }
    return sum_before == sum_after ? 0 : 2;
}
