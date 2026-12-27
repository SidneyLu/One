/* arm_neon.h subset: arithmetic, compare, bitwise, lane and memory intrinsics. */
#include "rt.h"

#include <arm_neon.h>

static void show(const char *name, uint32_t v) {
    putstr(name);
    putch(' ');
    puthex(v);
    putnl();
}

static uint32_t lane0(uint32x4_t v) { return vgetq_lane_u32(v, 0); }

int main(void) {
    uint32_t in[4] __attribute__((aligned(16))) = {1, 2, 3, 4};
    uint32_t out[4] __attribute__((aligned(16)));
    uint32x4_t a = vld1q_u32(in);
    uint32x4_t b = vdupq_n_u32(3);
    uint32x4_t c = vaddq_u32(a, b);
    uint32x4_t d = vsubq_u32(c, b);
    uint32x4_t m = vmulq_u32(a, b);
    uint32x4_t acc = vmlaq_u32(m, a, b);
    uint32x4_t hi = vmaxq_u32(a, b);
    uint32x4_t lo = vminq_u32(a, b);
    uint32x4_t gt = vcgtq_u32(a, b);
    uint32x4_t eq = vceqq_u32(d, a);
    uint32x4_t bits = vandq_u32(vorrq_u32(a, b), veorq_u32(a, b));
    uint32x4_t mixed = vbslq_u32(gt, a, b);
    uint32x4_t edited = vsetq_lane_u32(9, a, 2);
    vst1q_u32(out, acc);
    show("lane", vgetq_lane_u32(edited, 2));
    show("add", lane0(c));
    show("sub", lane0(d));
    show("mul", lane0(m));
    show("mla", out[0]);
    show("sum", vaddvq_u32(a));
    show("max", lane0(hi));
    show("min", lane0(lo));
    show("gt", lane0(gt));
    show("eq", lane0(eq));
    show("bit", lane0(bits));
    show("bsl", lane0(mixed));
    show("st", out[3]);
    return 0;
}
