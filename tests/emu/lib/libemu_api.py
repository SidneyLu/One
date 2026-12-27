"""libemu (arch/emu/include/one_emu.h): create, load, reset, step, get/set_state and exit codes (emu-05)."""
import os
import subprocess
import sys

from common import REF_MODE, ROOT, build_program, unimplemented

if REF_MODE:
    unimplemented("libemu (no reference implementation of one_emu.h)")

HARNESS = r"""
#include <stdio.h>
#include <stdlib.h>
#include "one_emu.h"

int main(int argc, char **argv) {
    one_emu_config_t cfg = {0x40000000, 128u << 20, 256, ONE_EMU_F_NO_DEVICES | ONE_EMU_F_SEMIHOSTING, NULL, NULL};
    one_emu_t *e = one_emu_create(&cfg);
    if (!e) { puts("ONE_UNIMPLEMENTED"); return 0; }
    FILE *f = fopen(argv[1], "rb");
    static unsigned char img[1 << 20];
    size_t n = fread(img, 1, sizeof img, f);
    fclose(f);
    if (one_emu_load(e, 0x40080000, img, n) != ONE_EMU_OK) { puts("load failed"); return 1; }
    one_emu_reset(e, 0x40080000);
    a64_state_t s;
    one_emu_get_state(e, &s);
    printf("reset pc=%016llx pstate=%08x\n", (unsigned long long)s.pc, s.pstate);
    one_emu_step(e, 4);
    one_emu_get_state(e, &s);
    printf("step4 pc=%016llx x0=%llx x1=%llx x2=%llx nzcv=%x\n", (unsigned long long)s.pc,
           (unsigned long long)s.x[0], (unsigned long long)s.x[1], (unsigned long long)s.x[2], s.pstate >> 28);
    s.x[9] = 0x1234;
    one_emu_set_state(e, &s);
    one_emu_get_state(e, &s);
    printf("set_state x9=%llx\n", (unsigned long long)s.x[9]);
    int st = ONE_EMU_OK;
    for (int i = 0; i < 1000 && st == ONE_EMU_OK; i++)
        st = one_emu_step(e, 100);
    printf("halted=%d exit=%d\n", st == ONE_EMU_HALTED, one_emu_exit_code(e));
    one_emu_destroy(e);
    return 0;
}
"""

lib = os.path.join(ROOT, "build", "emu", "libemu.a")
if not os.path.exists(lib):
    unimplemented("libemu (run `make emu`)")
tmp, elf, binf = build_program()
src, exe = os.path.join(tmp, "harness.c"), os.path.join(tmp, "harness")
with open(src, "w") as f:
    f.write(HARNESS)
libs = subprocess.run(["pkg-config", "--libs", "sdl2", "slirp"], capture_output=True, text=True).stdout.split()
subprocess.check_call(["cc", "-O1", "-I", os.path.join(ROOT, "arch", "emu", "include"), src, lib, "-lm"] + libs + ["-o", exe])
out = subprocess.run([exe, binf], capture_output=True, text=True, timeout=60).stdout
print(out)
if "ONE_UNIMPLEMENTED" in out:
    sys.exit(0)
expect = ["reset pc=0000000040080000 pstate=400003c5",
          "step4 pc=0000000040080010 x0=5 x1=7 x2=c nzcv=6",
          "set_state x9=1234",
          "halted=1 exit=0"]
missing = [e for e in expect if e not in out]
if missing:
    print("missing lines:", missing)
    sys.exit(1)
