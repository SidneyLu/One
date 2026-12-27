#!/usr/bin/env python3
"""A period-5 taken/not-taken pattern. gshare:12 must beat an always-taken predictor."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import harness  # noqa: E402

p = harness.run_emu("bp.s", ["--perf", "--bp", "gshare:12"])
if p.returncode != 0:
    sys.exit(p.returncode or 1)
vals = harness.perf_map(p.stderr)
branches = int(vals["bp.branch"])
mispred = int(vals["bp.mispred"])
insns = int(vals["insns"])
if insns != 11004 or branches != 5000 or mispred * 20 >= branches:
    print(f"bp: insns {insns} branch {branches} mispred {mispred}")
    sys.exit(1)
print("bp ok")
