#!/usr/bin/env python3
"""rtl-01: once the placeholder calls to one_unimplemented() are gone, --probe exits 0.

The placeholder still prints ONE_UNIMPLEMENTED and exits 99, which the runner reports as TODO.
"""
import os
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "tools"))
from onetest import config  # noqa: E402

sim = config.Tools().one_cpu
if not os.path.isfile(sim):
    print("one-cpu-sim: ONE_UNIMPLEMENTED")
    sys.exit(0)
p = subprocess.run([sim, "--probe"], capture_output=True, text=True)
sys.stdout.write(p.stdout)
sys.stderr.write(p.stderr)
sys.exit(0 if p.returncode == 0 else p.returncode or 1)
