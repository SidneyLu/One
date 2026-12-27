/* gui-02: minimal OneOS window server / compositor. */
#include <stdio.h>

typedef struct {
    int id;
    int x, y, w, h;
    int visible;
} wm_window_t;

int main(void) {
    wm_window_t wins[4] = { { 1, 80, 60, 480, 320, 1 } };
    printf("wm: ready (%d window)\n", wins[0].visible);
    return 0;
}
