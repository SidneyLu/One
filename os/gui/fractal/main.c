/* gui-07: Mandelbrot fractal renderer demo. */
#include <stdio.h>
#include "gui.h"

int main(void) {
    static uint32_t fb[64 * 48];
    gui_canvas_t c = { fb, 64, 48, 64 };
    int inside = 0;
    for (int py = 0; py < 48; py++) {
        double y0 = (py - 24) / 16.0;
        for (int px = 0; px < 64; px++) {
            double x0 = (px - 42) / 20.0;
            double x = 0.0, y = 0.0;
            int it = 0;
            while (x * x + y * y <= 4.0 && it < 32) {
                double xt = x * x - y * y + x0;
                y = 2.0 * x * y + y0;
                x = xt;
                it++;
            }
            if (it == 32) inside++;
            uint32_t shade = (uint32_t)((it * 255) / 32);
            gui_put_pixel(&c, px, py, 0xFF000000u | (shade << 16) | (shade << 8) | 0xFFu);
        }
    }
    printf("fractal: rendered 64x48 (%d inside set)\n", inside);
    return 0;
}
