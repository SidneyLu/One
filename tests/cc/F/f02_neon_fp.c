/* Floating-point NEON, still the listed intrinsics. */
#include "rt.h"

#include <arm_neon.h>

static unsigned fbits(float f) {
    unsigned u;
    memcpy(&u, &f, sizeof u);
    return u;
}

int main(void) {
    float in[4] __attribute__((aligned(16))) = {1.0f, 2.0f, 4.0f, 8.0f};
    float32x4_t a = vld1q_f32(in);
    float32x4_t b = vdupq_n_f32(0.5f);
    float32x4_t s = vaddq_f32(a, b);
    float32x4_t p = vmulq_f32(a, b);
    float32x4_t hi = vmaxq_f32(a, b);
    float32x4_t lo = vminq_f32(a, b);
    puthex(fbits(vgetq_lane_f32(s, 1)));
    putch(' ');
    puthex(fbits(vgetq_lane_f32(p, 2)));
    putch(' ');
    puthex(fbits(vgetq_lane_f32(hi, 0)));
    putch(' ');
    puthex(fbits(vgetq_lane_f32(lo, 3)));
    putch(' ');
    puthex(fbits(vaddvq_f32(a)));
    putnl();
    return 0;
}
