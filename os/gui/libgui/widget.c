#include "gui.h"

/* gui-03: basic widget drawing helpers (button, panel). */
void gui_draw_button(gui_canvas_t *c, int x, int y, int w, int h, int pressed) {
    uint32_t bg = pressed ? 0xFF2B4C7Eu : 0xFF3E6BA8u;
    uint32_t border = pressed ? 0xFF1A2F4Du : 0xFF8AB4F8u;
    gui_fill_rect(c, x, y, w, h, bg);
    gui_draw_rect(c, x, y, w, h, border);
}

void gui_draw_panel(gui_canvas_t *c, int x, int y, int w, int h) {
    gui_fill_rect(c, x, y, w, h, 0xFF202124u);
    gui_draw_rect(c, x, y, w, h, 0xFF5F6368u);
}
