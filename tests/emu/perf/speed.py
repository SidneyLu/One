#!/usr/bin/env python3
"""emu-16: --perf reports perf.mips (host-dependent, so only the sign is checked)."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import harness  # noqa: E402

p = harness.run_emu("bp.s", ["--perf"])
if p.returncode != 0:
    sys.exit(p.returncode or 1)
vals = harness.perf_map(p.stderr)
mips = float(vals["mips"])
if mips <= 0 or int(vals["insns"]) != 11004:
    print(f"speed: mips {mips} insns {vals.get('insns')}")
    sys.exit(1)
print("speed ok")
