/* arm_sve.h subset at VL = 256 bits (32 bytes). The first lanes are data, the rest are inactive. */
#include "rt.h"

#include <arm_sve.h>

static void need(int vl) {
    long got = rt_syscall(167, 50, vl, 0, 0, 0, 0); /* prctl(PR_SVE_SET_VL) */
    if ((got & 0xffff) != vl) {
        putstr("vl ");
        putint((int)got);
        putnl();
        exit(1);
    }
}

int main(void) {
    int32_t in[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    int32_t out[8];
    int i;
    svint32_t a, b, s, p, hi, lo, picked;
    svbool_t pg, cmp, all;
    int64_t sum;
    need(32);
    all = svptrue_b32();
    pg = svwhilelt_b32((uint64_t)0, (uint64_t)8);
    a = svld1_s32(pg, in);
    b = svdup_n_s32(3);
    s = svadd_s32_x(pg, a, b);
    p = svmul_s32_x(pg, a, b);
    p = svmla_s32_x(pg, p, a, b);
    hi = svmax_s32_x(pg, a, b);
    lo = svmin_s32_x(pg, a, b);
    cmp = svcmpgt_s32(pg, a, b);
    picked = svsel_s32(cmp, a, b);
    svst1_s32(pg, out, s);
    sum = svaddv_s32(pg, a);
    putint((int)svcntb());
    putch(' ');
    putint((int)svcnth());
    putch(' ');
    putint((int)svcntw());
    putch(' ');
    putint((int)svcntd());
    putnl();
    putint((int)svcntp_b32(pg, pg));
    putch(' ');
    putint(svptest_any(all, pg));
    putch(' ');
    putint(svptest_first(all, cmp));
    putch(' ');
    putlong(sum);
    putnl();
    for (i = 0; i < 8; i++) {
        putint(out[i]);
        putch(i == 7 ? '\n' : ' ');
    }
    svst1_s32(pg, out, p);
    putint(out[0]);
    putch(' ');
    svst1_s32(pg, out, hi);
    putint(out[0]);
    putch(' ');
    svst1_s32(pg, out, lo);
    putint(out[1]);
    putch(' ');
    svst1_s32(pg, out, picked);
    putint(out[0]);
    putch(' ');
    putint(out[7]);
    putnl();
    return 0;
}
