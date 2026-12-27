#!/usr/bin/env python3
"""64 cold cache lines, each loaded twice. See the count at the top of cache.s."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import harness  # noqa: E402

p = harness.run_emu("cache.s", ["--perf", "--cache", "l1d=32k:8:64", "--bp", "gshare:12"])
if p.returncode != 0:
    sys.exit(p.returncode or 1)
vals = harness.perf_map(p.stderr)
access = int(vals["l1d.access"])
miss = int(vals["l1d.miss"])
insns = int(vals["insns"])
if insns != 519 or access != 128 or miss != 64:
    print(f"cache: insns {insns} access {access} miss {miss}, expected 519 128 64")
    sys.exit(1)
print("cache ok")
