/* gui-05: OneOS graphical terminal emulator. */
#include <stdio.h>
#include "gui.h"

int main(void) {
    static uint32_t fb[128 * 96];
    gui_canvas_t c = { fb, 128, 96, 128 };
    gui_clear(&c, 0xFF0C0C0Cu);
    puts("term: ready");
    return 0;
}
