/* gui-04: OneOS desktop shell (wallpaper, taskbar, launcher). */
#include <stdio.h>
#include "gui.h"

int main(void) {
    static uint32_t fb[128 * 96];
    gui_canvas_t c = { fb, 128, 96, 128 };
    gui_clear(&c, 0xFF1A2332u);
    gui_fill_rect(&c, 0, 84, 128, 12, 0xFF10151Eu);
    puts("desktop: ready");
    return 0;
}
