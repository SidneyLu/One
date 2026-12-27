/* Tight, patterned branches. Useful as an IPC sample for the branch predictor (rtl-06, emu-11). */
#include "rt.h"

int main(void) {
    int i, s = 0;
    for (i = 0; i < 10000; i++) {
        if ((i & 3) == 0)
            s += 1;
        else if ((i & 3) == 1)
            s += 2;
        else
            s += 3;
    }
    putint(s);
    putnl();
    return 0;
}
