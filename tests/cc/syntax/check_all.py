#!/usr/bin/env python3
"""tc-07: the front end accepts every valid program of tests/cc.

1. `%cc -fsyntax-only` on each C file of tests/cc/A-F (multi-file tests included) exits 0
   without printing an error;
2. `%cc -E -P` on each stage-D program produces text that the reference clang accepts, i.e. the
   preprocessor output is valid C with every directive and macro gone.
"""
import glob
import os
import re
import shlex
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "tools"))
from onetest import config, toolchain  # noqa: E402

CC_DIR = os.path.join(ROOT, "tests", "cc")
RT = os.path.join(CC_DIR, "rt")
STAGES = "ABCDEF"
FEATURES = {"E": "fp", "F": "sve2"}


def cflags_of(src):
    flags = []
    with open(src, encoding="utf-8", errors="replace") as f:
        for line in f:
            m = re.search(r"ONETEST-CFLAGS:\s*(.*)$", line)
            if m:
                flags += [a.replace("%S", os.path.dirname(src)) for a in shlex.split(m.group(1))]
    return flags


def base_flags(src, stage):
    level = FEATURES.get(stage, "int")
    return (["--target=aarch64-linux-gnu", "-ffreestanding"] + toolchain.CLANG_FEATURES[level]
            + ["-I", RT] + cflags_of(src))


def main():
    knobs = config.Knobs.from_env(os.environ)
    tc = toolchain.Toolchain(knobs)
    try:
        cc = tc.cmd("fe")
    except toolchain.Unimplemented as e:
        print(f"{e.what}: ONE_UNIMPLEMENTED")
        return 0
    ref_clang = config.Tools().clang
    failures = 0
    checked = 0
    for stage in STAGES:
        srcs = sorted(glob.glob(os.path.join(CC_DIR, stage, "*.c")) + glob.glob(os.path.join(CC_DIR, stage, "multi", "*", "*.c")))
        for src in srcs:
            rel = os.path.relpath(src, CC_DIR)
            checked += 1
            p = subprocess.run(cc + base_flags(src, stage) + ["-fsyntax-only", src], capture_output=True, text=True)
            if p.returncode != 0 or "error:" in p.stderr:
                failures += 1
                print(f"FAIL -fsyntax-only {rel} (exit {p.returncode})\n{p.stderr.strip()}")
                continue
            if stage != "D":
                continue
            p = subprocess.run(cc + base_flags(src, stage) + ["-E", "-P", src], capture_output=True, text=True)
            if p.returncode != 0:
                failures += 1
                print(f"FAIL -E -P {rel} (exit {p.returncode})\n{p.stderr.strip()}")
                continue
            if re.search(r"^\s*#\s*(define|include|if|ifdef|ifndef|endif|undef)\b", p.stdout, re.M):
                failures += 1
                print(f"FAIL -E -P {rel}: directives left in the output")
                continue
            q = subprocess.run([ref_clang, "--target=aarch64-linux-gnu", "-ffreestanding", "-fsyntax-only",
                                "-Wno-everything", "-x", "c", "-"], input=p.stdout, capture_output=True, text=True)
            if q.returncode != 0:
                failures += 1
                print(f"FAIL -E -P {rel}: clang rejects the preprocessed text\n{q.stderr.strip()}")
    print(f"{checked} files checked, {failures} failures")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
