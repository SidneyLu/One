"""xcc: the per-stage pipeline (clang -emit-llvm | opt | llc | llvm-mc | ld.lld) builds working programs.

This is the path every build takes as soon as one stage is your own tool.
"""
import os
import subprocess
import sys
import tempfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
XCC = [sys.executable, os.path.join(ROOT, "tools", "onetest"), "xcc"]

C_SRC = r"""
long sys_write(long fd, const void *buf, long n);
void sys_exit(long code) __attribute__((noreturn));
static int fib(int n) { return n < 2 ? n : fib(n - 1) + fib(n - 2); }
struct pair { long a, b; };
static struct pair mk(long a, long b) { struct pair p = {a, b}; return p; }
void _start(void) {
    char buf[32];
    int v = fib(20), i = 0;
    struct pair p = mk(v, 7);
    char tmp[16];
    int n = 0;
    while (v) { tmp[n++] = '0' + v % 10; v /= 10; }
    while (n) buf[i++] = tmp[--n];
    buf[i++] = '\n';
    sys_write(1, buf, i);
    sys_exit(p.b);
}
"""
ASM_SRC = """
    .text
    .globl sys_write
sys_write:
    mov x8, #64
    svc #0
    ret
    .globl sys_exit
sys_exit:
    mov x8, #93
    svc #0
"""

tmp = tempfile.mkdtemp(prefix="xcc-")
c, s, exe = (os.path.join(tmp, n) for n in ("p.c", "sys.s", "p"))
with open(c, "w") as f:
    f.write(C_SRC)
with open(s, "w") as f:
    f.write(ASM_SRC)
env = dict(os.environ, ONE_FORCE_STAGED="1")
for opt in ("-O0", "-O2"):
    subprocess.check_call(XCC + ["--target", "linux-nolibc", "--features", "int", opt, "-o", exe, c, s], env=env)
    p = subprocess.run(["qemu-aarch64", "-cpu", "max", exe], capture_output=True, text=True)
    assert p.stdout == "6765\n" and p.returncode == 7, (opt, p.stdout, p.returncode)
print("xcc staged pipeline: ok at -O0 and -O2")
