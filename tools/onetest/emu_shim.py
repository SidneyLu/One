"""QEMU standing in for one-emu's command line (docs/spec/tool-cli.md §9), used in reference mode.

`make validate-ref` runs the emulator tests through this shim, which proves that each test's
expectations hold on the reference before you have an emulator of your own.
"""
import os
import subprocess
import sys

from . import config, platform


def main(argv):
    if "--version" in argv:
        print("one-emu version 0 (QEMU reference shim)")
        return 0
    knobs = config.Knobs.from_env(env={}, ref=True)
    plat = platform.Platform(knobs)
    if argv and argv[0] == "--user":
        return subprocess.call(plat.user_cmd(argv[1], argv[2:], runner="qemu"))
    if not argv or argv[0] != "--system":
        print("emu shim: only --system/--user are supported", file=sys.stderr)
        return 2
    elf, opts, i = argv[1], {}, 2
    while i < len(argv):
        a = argv[i]
        if a in ("--trace-commit", "--max-insns", "--sve-vl", "--mem"):
            opts[a] = argv[i + 1]
            i += 2
        else:
            opts[a] = True
            i += 1
    timeout = 5 if "--max-insns" in opts else 120
    res = platform.run(plat.baremetal_cmd(elf, "qemu"), timeout)
    sys.stdout.write(res.stdout)
    sys.stderr.write(res.stderr)
    if res.timed_out:
        return 124
    if "--trace-commit" in opts:
        trace = subprocess.run([sys.executable, os.path.join(config.ROOT, "tools", "qemu-trace"), elf],
                               capture_output=True, text=True, timeout=600)
        with open(opts["--trace-commit"], "w") as f:
            f.write(trace.stdout)
    return res.returncode
