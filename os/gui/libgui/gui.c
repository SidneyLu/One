#include "gui.h"

/* gui-01: software 2D drawing library (BGRA8888 / ARGB8888). */
void gui_clear(gui_canvas_t *c, uint32_t color) {
    if (!c || !c->pixels) return;
    for (int y = 0; y < c->height; y++) {
        uint32_t *row = c->pixels + y * c->stride;
        for (int x = 0; x < c->width; x++) row[x] = color;
    }
}

void gui_put_pixel(gui_canvas_t *c, int x, int y, uint32_t color) {
    if (!c || !c->pixels || x < 0 || y < 0 || x >= c->width || y >= c->height) return;
    c->pixels[y * c->stride + x] = color;
}

void gui_fill_rect(gui_canvas_t *c, int x, int y, int w, int h, uint32_t color) {
    if (!c || !c->pixels) return;
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = (x + w > c->width) ? c->width : (x + w);
    int y1 = (y + h > c->height) ? c->height : (y + h);
    for (int yy = y0; yy < y1; yy++) {
        uint32_t *row = c->pixels + yy * c->stride;
        for (int xx = x0; xx < x1; xx++) row[xx] = color;
    }
}

void gui_draw_rect(gui_canvas_t *c, int x, int y, int w, int h, uint32_t color) {
    gui_fill_rect(c, x, y, w, 1, color);
    gui_fill_rect(c, x, y + h - 1, w, 1, color);
    gui_fill_rect(c, x, y, 1, h, color);
    gui_fill_rect(c, x + w - 1, y, 1, h, color);
}

void gui_blend_rect(gui_canvas_t *c, int x, int y, int w, int h, uint32_t argb) {
    if (!c || !c->pixels) return;
    uint32_t a = (argb >> 24) & 0xFFu;
    uint32_t sr = (argb >> 16) & 0xFFu;
    uint32_t sg = (argb >> 8) & 0xFFu;
    uint32_t sb = argb & 0xFFu;
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = (x + w > c->width) ? c->width : (x + w);
    int y1 = (y + h > c->height) ? c->height : (y + h);
    for (int yy = y0; yy < y1; yy++) {
        uint32_t *row = c->pixels + yy * c->stride;
        for (int xx = x0; xx < x1; xx++) {
            uint32_t d = row[xx];
            uint32_t dr = (d >> 16) & 0xFFu;
            uint32_t dg = (d >> 8) & 0xFFu;
            uint32_t db = d & 0xFFu;
            uint32_t r = (sr * a + dr * (255u - a)) / 255u;
            uint32_t g = (sg * a + dg * (255u - a)) / 255u;
            uint32_t b = (sb * a + db * (255u - a)) / 255u;
            row[xx] = 0xFF000000u | (r << 16) | (g << 8) | b;
        }
    }
}
