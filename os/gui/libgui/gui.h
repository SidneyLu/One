#ifndef ONE_GUI_H
#define ONE_GUI_H

#include <stdint.h>

typedef struct {
    uint32_t *pixels;
    int width;
    int height;
    int stride;
} gui_canvas_t;

void gui_clear(gui_canvas_t *c, uint32_t color);
void gui_put_pixel(gui_canvas_t *c, int x, int y, uint32_t color);
void gui_fill_rect(gui_canvas_t *c, int x, int y, int w, int h, uint32_t color);
void gui_draw_rect(gui_canvas_t *c, int x, int y, int w, int h, uint32_t color);
void gui_blend_rect(gui_canvas_t *c, int x, int y, int w, int h, uint32_t argb);

#endif
