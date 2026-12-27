/* SVE2 saturating add, predicated _z and _m forms, and a compare. */
#include "rt.h"

#include <arm_sve.h>

int main(void) {
    int32_t big[4] = {2147483640, -2147483640, 5, -5};
    int32_t add[4] = {100, -100, 1, 1};
    int32_t out[4];
    svbool_t pg = svwhilelt_b32((uint64_t)0, (uint64_t)4);
    svbool_t all = svptrue_b8();
    svint32_t a, b, q, z, m;
    long vl = rt_syscall(167, 50, 32, 0, 0, 0, 0);
    int i;
    if ((vl & 0xffff) != 32)
        exit(1);
    a = svld1_s32(pg, big);
    b = svld1_s32(pg, add);
    q = svqadd_s32_x(pg, a, b);
    z = svsub_s32_z(pg, a, b);
    m = svadd_s32_m(pg, a, b);
    svst1_s32(pg, out, q);
    for (i = 0; i < 4; i++) {
        putint(out[i]);
        putch(' ');
    }
    svst1_s32(pg, out, z);
    putint(out[0]);
    putch(' ');
    svst1_s32(pg, out, m);
    putint(out[2]);
    putch(' ');
    putint(svptest_any(all, svcmpeq_s32(pg, a, a)));
    putnl();
    return 0;
}
