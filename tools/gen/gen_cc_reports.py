#!/usr/bin/env python3
"""Collect mnemonics from reference builds of tests/cc into tests/cc/insn-report.txt.

`make golden` runs this (docs/spec/isa-subset.md). One-emu has to implement every mnemonic
the reference compiler actually emits for these programs, including ones outside the ISA subset.
"""
import argparse
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))

from onetest import config, formats, runner, toolchain  # noqa: E402

CC = os.path.join(config.TESTS, "cc")
MNEMONIC = re.compile(r"^\s+([a-zA-Z][a-zA-Z0-9.]*)\b")
SKIP_DIRS = {"diag", "syntax", "rt", "Inputs", "driver", "selfhost"}


def sources():
    cache = {}
    for dirpath, dirnames, filenames in os.walk(CC):
        dirnames[:] = sorted(d for d in dirnames if d not in SKIP_DIRS and not d.startswith("."))
        cfg = runner._load_cfg(dirpath, cache)
        if cfg.get("format") not in ("golden", "lit"):
            continue
        for name in sorted(filenames):
            if name.endswith(".c"):
                yield os.path.join(dirpath, name), cfg


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--update", action="store_true")
    ap.add_argument("dirs", nargs="*")
    ap.parse_args()
    knobs = config.Knobs.from_env(ref=True)
    tc = toolchain.Toolchain(knobs)
    counts = {}
    out_dir = os.path.join(config.BUILD, "cc-report")
    os.makedirs(out_dir, exist_ok=True)
    for src, cfg in sources():
        asm = os.path.join(out_dir, os.path.relpath(src, CC).replace(os.sep, "_") + ".s")
        os.makedirs(os.path.dirname(asm), exist_ok=True)
        features = cfg.get("features", "int")
        opt = str(cfg.get("opt", "2"))
        cflags = ["-I", os.path.join(CC, "rt")]
        cflags += [a.replace("%S", os.path.dirname(src)) for a in formats.directives(src, "CFLAGS")]
        tc.compile(src, asm, "linux-nolibc", features, opt, "asm", cflags)
        with open(asm, encoding="utf-8", errors="replace") as f:
            for line in f:
                m = MNEMONIC.match(line)
                if m:
                    counts[m.group(1)] = counts.get(m.group(1), 0) + 1
    dest = os.path.join(CC, "insn-report.txt")
    with open(dest, "w", newline="\n") as f:
        for name in sorted(counts):
            f.write(f"{counts[name]:7} {name}\n")
    print(f"insn-report: {len(counts)} mnemonics from reference builds")
    return 0


if __name__ == "__main__":
    sys.exit(main())
