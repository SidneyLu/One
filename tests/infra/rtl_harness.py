"""The Verilator testbench: DPI plumbing (with a self-test module) and the placeholder CPU."""
import os
import subprocess
import sys
import tempfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
BUILD = os.path.join(ROOT, "build")
sys.path.insert(0, os.path.join(ROOT, "tools"))
from onetest import config  # noqa: E402

if not config.Tools().verilator:
    print("verilator not installed (bash scripts/setup.sh --user)")
    sys.exit(1)

out = os.path.join(BUILD, "rtl-selftest")
subprocess.check_call(["make", "-s", "-C", os.path.join(ROOT, "arch", "rtl"), "RTL_DIR=sim/selftest", f"OUT={out}"],
                      stdout=subprocess.DEVNULL)
tmp = tempfile.mkdtemp(prefix="rtl-")
img, log = os.path.join(tmp, "zero.bin"), os.path.join(tmp, "commits.log")
with open(img, "wb") as f:
    f.write(bytes(64))

p = subprocess.run([os.path.join(out, "one-cpu-sim"), img, "--trace-commit", log, "--perf"],
                   capture_output=True, text=True, timeout=60)
assert p.returncode == 0, f"exit {p.returncode}\n{p.stdout}{p.stderr}"
assert p.stdout == "U\nPASS\n", repr(p.stdout)
commits = open(log).read().splitlines()
assert commits[0] == "0000000040080000 d503201f x2=0000000000001234", commits[:2]
assert "IPC" in p.stderr, p.stderr

subprocess.check_call(["make", "-s", "-C", os.path.join(ROOT, "arch", "rtl")], stdout=subprocess.DEVNULL)
stub = os.path.join(BUILD, "rtl", "one-cpu-sim")
for args in ([img], ["--probe"]):
    p = subprocess.run([stub] + args, capture_output=True, text=True, timeout=60)
    assert p.returncode == 99 and "ONE_UNIMPLEMENTED" in p.stderr, (args, p.returncode, p.stderr)
print(f"rtl testbench: self-test ok ({len(commits)} commits), the placeholder CPU exits 99 as unimplemented")
