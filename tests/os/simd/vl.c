#include <arm_sve.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/prctl.h>

static int vl_of(int bytes) {
    int got = prctl(PR_SVE_SET_VL, bytes);
    if (got < 0)
        return -1;
    return got & 0xffff;
}

int main(void) {
    int32_t in[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    svbool_t pg;
    svint32_t v;
    int vl;
    vl = vl_of(16);
    if (vl != 16)
        return 1;
    vl = vl_of(32);
    if (vl != 32 || (prctl(PR_SVE_GET_VL) & 0xffff) != 32)
        return 1;
    if ((int)svcntb() != 32 || (int)svcntw() != 8)
        return 1;
    pg = svwhilelt_b32((uint64_t)0, (uint64_t)8);
    v = svld1_s32(pg, in);
    printf("vl %d sum %ld\n", vl, (long)svaddv_s32(pg, v));
    vl = vl_of(64);
    printf("vl64 %d\n", vl);
    return vl == 64 ? 0 : 1;
}
