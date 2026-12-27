"""Build a bare-metal .s and run it on one-emu. Not a test by itself."""
import os
import re
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "tools"))
from onetest import config  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))


def perf_map(text):
    vals = {}
    for line in text.splitlines():
        m = re.match(r"perf\.(\S+)\s+(\S+)", line.strip())
        if m:
            vals[m.group(1)] = m.group(2)
    return vals


def run_emu(asm_name, extra):
    tools = config.Tools()
    if not os.path.isfile(tools.one_emu):
        print("one-emu: ONE_UNIMPLEMENTED")
        sys.exit(0)
    out = os.path.join(config.BUILD, "tests", "emu-perf")
    os.makedirs(out, exist_ok=True)
    src = os.path.join(HERE, asm_name)
    obj = os.path.join(out, asm_name + ".o")
    elf = os.path.join(out, asm_name + ".elf")
    link = os.path.join(ROOT, "tests", "isa", "common", "link.ld")
    for cmd in (
        [tools.llvm_mc, "-triple=aarch64-none-elf", "-mattr=+v9a", "-filetype=obj", src, "-o", obj],
        [tools.ld_lld, "-T", link, obj, "-o", elf],
    ):
        p = subprocess.run(cmd, capture_output=True, text=True)
        if p.returncode != 0:
            sys.stderr.write(p.stdout + p.stderr)
            sys.exit(1)
    p = subprocess.run([tools.one_emu, "--system", elf, "--semihosting"] + list(extra),
                       capture_output=True, text=True, timeout=60)
    sys.stdout.write(p.stdout)
    sys.stderr.write(p.stderr)
    if "ONE_UNIMPLEMENTED" in p.stdout + p.stderr:
        sys.exit(0)
    return p
