/* gui-06: OneOS bundled desktop apps (files, editor, sysmon). */
#include <stdio.h>
#include "gui.h"

int main(void) {
    static uint32_t fb[128 * 96];
    gui_canvas_t c = { fb, 128, 96, 128 };
    gui_clear(&c, 0xFF202124u);
    gui_draw_rect(&c, 8, 8, 112, 80, 0xFF8AB4F8u);
    puts("apps: ready");
    return 0;
}
