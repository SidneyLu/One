#!/usr/bin/env python3
"""Fill CHECK lines of lit tests from the output of reference tools.

A test file contains one or more lines
    <comment> AUTOCHECK[-<prefix>]: <shell command using %ref_* tools, %s, %t>
The command runs with reference tools in a temporary directory; its stdout becomes CHECK lines
(written at the end of the file, replacing previous CHECK lines with the same prefix).
Transforms (chosen by the command) keep only what a correct implementation must reproduce:
  readelf -r on an object you assembled : offset, type, symbol and addend (not Info/indices)
  readelf -s on an object you assembled : value, size, type, bind, name (not Num/Ndx)
  diagnostics (`2>&1 | grep error:`)    : file:line:col: error: (not the message)
  anything else                          : the whole line, whitespace-insensitive

  python3 tools/gen/autocheck.py --update [paths...]   (default: every file with AUTOCHECK under tests/)
"""
import argparse
import os
import re
import shlex
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
from onetest import config  # noqa: E402

COMMENT = {".s": "//", ".S": "//", ".c": "//", ".h": "//", ".td": "//", ".ll": ";", ".test": "#"}
AUTO_RE = re.compile(r"AUTOCHECK(?:-([A-Z0-9]+))?:\s?(.*)$")


def literal(text):
    """FileCheck pattern for literal text: escape {{ and [[, collapse whitespace."""
    parts = []
    for tok in re.split(r"(\s+)", text.strip()):
        if not tok:
            continue
        if tok.isspace():
            parts.append("{{[[:space:]]+}}")
        else:
            parts.append(tok.replace("{{", "{{[{][{]}}").replace("[[", "{{\\[\\[}}"))
    return "".join(parts)


IMPL_SECTIONS = (".symtab", ".strtab", ".shstrtab", ".comment", ".note.GNU-stack", ".llvm_addrsig")


def transform(cmd, out, tmp):
    """Return a list of patterns, or (directive suffix, pattern) pairs, e.g. ("-DAG", pat)."""
    lines = [l for l in out.splitlines() if l.strip() and tmp not in l]
    if "readelf -S" in cmd or "readelf --sections" in cmd:
        # keep name, type, size, flags and alignment; index, address, offset and links are layout details
        res = []
        for l in lines:
            m = re.match(r"^\s*\[\s*(\d+)\]\s+(\S+)\s+(\S+)\s+[0-9a-f]+\s+[0-9a-f]+\s+([0-9a-f]+)\s+[0-9a-f]+\s+([A-Za-z]*)"
                         r"\s+\d+\s+\d+\s+(\d+)\s*$", l)
            if not m:
                continue
            nr, name, typ, size, flags, align = m.groups()
            if nr == "0" or name in IMPL_SECTIONS or name.startswith(".rela"):
                continue
            fields = ["{{\\[ *[0-9]+\\]}}", name, typ, "{{[0-9a-f]+}}", "{{[0-9a-f]+}}", size, "{{[0-9a-f]+}}"]
            fields += ([flags] if flags else []) + ["{{[0-9]+}}", "{{[0-9]+}}", align]
            res.append(("-DAG", "{{[[:space:]]+}}".join(fields)))
        return res
    if "readelf -l" in cmd:
        # program headers of an executable you linked: type, addresses, memory size and flags
        res = []
        for l in lines:
            m = re.match(r"^\s*(LOAD|GNU_STACK)\s+0x[0-9a-f]+\s+(0x[0-9a-f]+)\s+(0x[0-9a-f]+)\s+0x[0-9a-f]+\s+(0x[0-9a-f]+)\s+(.+?)\s+0x[0-9a-f]+$", l)
            if m and m.group(1) == "LOAD":
                typ, vaddr, paddr, memsz, flags = m.groups()
                res.append("{{[[:space:]]+}}".join([typ, "{{0x[0-9a-f]+}}", vaddr, paddr, "{{0x[0-9a-f]+}}", memsz,
                                                     literal(flags), "{{0x[0-9a-f]+}}"]))
        return res
    if "readelf -r" in cmd or "readelf --relocs" in cmd:
        res = []
        for l in lines:
            m = re.match(r"^([0-9a-f]{16})\s+[0-9a-f]+\s+(\S+)\s+([0-9a-f]+)?\s*(.*)$", l)
            if m:
                res.append(f"{m.group(1)} {{{{[0-9a-f]+}}}} {m.group(2)}" +
                           (f" {{{{[0-9a-f]+}}}} {literal(m.group(4))}" if m.group(4) else ""))
            elif l.startswith("Relocation section"):
                head, _, tail = re.split(r"( at offset 0x[0-9a-f]+ )", l, maxsplit=1)
                res.append(literal(head) + "{{.*}}" + literal(tail))
        return res
    if "readelf -s" in cmd or "readelf --symbols" in cmd:
        res = []
        for l in lines:
            m = re.match(r"^\s*\d+:\s+([0-9a-f]+)\s+(\d+)\s+(\S+)\s+(\S+)\s+(\S+)\s+(\S+)\s*(.*)$", l)
            if m and m.group(3) not in ("FILE", "SECTION") and m.group(7):
                value, size, typ, bind, vis, ndx, name = m.groups()
                ndx_pat = ndx if ndx in ("UND", "ABS") else "{{[0-9]+}}"
                res.append(("-DAG", f"{{{{[0-9]+}}}}: {value} {size} {typ} {bind} {vis} {ndx_pat} {literal(name)}".rstrip()
                            .replace(" ", "{{[[:space:]]+}}")))
        return res
    if "error:" in cmd:
        exact_col = "%clang" in cmd  # clang-style diagnostics must match line and column
        res = []
        for l in lines:
            m = re.match(r"^.*?([\w.-]+):(\d+):(\d+): (fatal )?error:", l)
            if m:
                col = m.group(3) if exact_col else "{{[0-9]+}}"
                res.append(f"{{{{.*}}}}{m.group(1)}:{m.group(2)}:{col}: {{{{(fatal )?}}}}error:")
        return res
    return [literal(l) for l in lines]


def substitute(cmd, path, tmp, tools):
    subs = {"%s": shlex.quote(path), "%S": shlex.quote(os.path.dirname(path)), "%t": shlex.quote(os.path.join(tmp, "t")),
            "%tests": shlex.quote(config.TESTS), "%rt": shlex.quote(os.path.join(config.TESTS, "cc", "rt")),
            "%ref_mc": tools.llvm_mc, "%ref_ld": tools.ld_lld, "%ref_objdump": tools.llvm_objdump,
            "%ref_readelf": tools.llvm_readelf, "%ref_tblgen": tools.llvm_tblgen, "%clang": tools.clang,
            "%objcopy": tools.llvm_objcopy, "%ref_ar": tools.llvm_ar,
            "%run_user": f"{tools.qemu_user} -cpu max"}
    for k in sorted(subs, key=len, reverse=True):
        cmd = re.sub(re.escape(k) + r"(?![A-Za-z_])", lambda m, v=subs[k]: v, cmd)
    return cmd


def update(path, tools):
    path = os.path.abspath(path)
    ext = os.path.splitext(path)[1]
    c = COMMENT.get(ext, "//")
    with open(path, encoding="utf-8") as f:
        text = f.read()
    autos = []
    for line in text.splitlines():
        m = AUTO_RE.search(line)
        if m and line.lstrip().startswith(c):
            autos.append((m.group(1) or "CHECK", m.group(2).strip()))
    if not autos:
        return False
    prefixes = {p for p, _ in autos}
    kept = [l for l in text.splitlines()
            if not any(re.match(rf"^\s*{re.escape(c)}\s*{p}(-NEXT|-NOT|-SAME|-EMPTY|-DAG)?:", l) for p in prefixes)]
    while kept and not kept[-1].strip():
        kept.pop()
    new_checks = []
    for prefix, cmd in autos:
        with tempfile.TemporaryDirectory(prefix="autocheck-") as tmp:
            full = substitute(cmd, path, tmp, tools)
            p = subprocess.run(["bash", "-o", "pipefail", "-c", full], capture_output=True, text=True, cwd=tmp,
                               env=dict(os.environ, PATH=tools.llvm_bin + os.pathsep + os.environ["PATH"]))
            if p.returncode != 0 and "error:" not in cmd:
                raise RuntimeError(f"{path}: AUTOCHECK command failed ({p.returncode}): {full}\n{p.stderr}")
            for pat in transform(cmd, p.stdout, tmp):
                suffix, pat = pat if isinstance(pat, tuple) else ("", pat)
                new_checks.append(f"{c} {prefix}{suffix}: {pat}")
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(kept + new_checks) + "\n")
    return True


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--update", action="store_true")
    ap.add_argument("paths", nargs="*")
    args = ap.parse_args()
    if not args.update:
        ap.error("pass --update")
    tools = config.Tools()
    paths = args.paths or [os.path.join(config.TESTS, s) for s in ("mc", "objdump", "readelf", "tblgen", "link", "cc/diag", "ir")]
    n = 0
    for root in paths:
        files = [root] if os.path.isfile(root) else [os.path.join(d, f) for d, _, fs in os.walk(root) for f in sorted(fs)]
        for f in files:
            if os.path.splitext(f)[1] in COMMENT and update(f, tools):
                n += 1
    print(f"autocheck: {n} files updated")


if __name__ == "__main__":
    main()
