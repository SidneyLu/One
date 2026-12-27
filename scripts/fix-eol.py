#!/usr/bin/env python3
"""Normalize text files in the repository to LF line endings.

Windows editors sometimes save CRLF, which breaks shell scripts, Makefiles and
assembly sources inside WSL. PowerShell/batch files keep CRLF.

Usage: python3 scripts/fix-eol.py [--check] [paths...]
"""
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SKIP_DIRS = {".git", "build", "__pycache__"}
CRLF_EXT = {".ps1", ".bat", ".cmd"}
BINARY_EXT = {".png", ".ppm", ".bin", ".img", ".pcap", ".psf", ".gz", ".o", ".a", ".elf", ".fst", ".vcd"}


def iter_files(paths):
    for p in paths:
        if os.path.isfile(p):
            yield p
            continue
        for dirpath, dirnames, filenames in os.walk(p):
            dirnames[:] = [d for d in dirnames if d not in SKIP_DIRS]
            for name in filenames:
                yield os.path.join(dirpath, name)


def main():
    args = [a for a in sys.argv[1:] if a != "--check"]
    check = "--check" in sys.argv[1:]
    changed = 0
    for path in iter_files(args or [ROOT]):
        ext = os.path.splitext(path)[1].lower()
        if ext in BINARY_EXT or ext in CRLF_EXT:
            continue
        with open(path, "rb") as f:
            data = f.read()
        if b"\0" in data or b"\r\n" not in data:
            continue
        changed += 1
        if check:
            print("CRLF:", os.path.relpath(path, ROOT))
        else:
            with open(path, "wb") as f:
                f.write(data.replace(b"\r\n", b"\n"))
    if check and changed:
        sys.exit(1)
    if not check and changed:
        print(f"fix-eol: converted {changed} file(s) to LF")


if __name__ == "__main__":
    main()
