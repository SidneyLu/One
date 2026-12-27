"""qemu-trace: run an ELF on QEMU instruction by instruction and compare with one-emu's commit log.

  python3 tools/qemu-trace test.elf                      # print QEMU's trace in commit-log format
  python3 tools/qemu-trace test.elf --emu-log emu.log    # compare with `one-emu --trace-commit emu.log`

QEMU runs with -singlestep -d cpu,nochain and -icount shift=4, so its generic timer ticks
exactly once per instruction like one-emu (docs/spec/platform.md §5, docs/spec/difftest.md §3).
"""
import argparse
import os
import re
import struct
import subprocess
import sys
import tempfile

REG_RE = re.compile(r"\b(PC|X\d\d|SP)=([0-9a-f]{16})")
PSTATE_RE = re.compile(r"PSTATE=([0-9a-f]{8})")
Q_RE = re.compile(r"\bQ(\d\d)=([0-9a-f]{16}):([0-9a-f]{16})")
FP_RE = re.compile(r"\bFP([CS])R=([0-9a-f]{8})")
REG_ORDER = [f"x{i}" for i in range(31)] + ["sp", "nzcv"] + [f"v{i}" for i in range(32)] + ["fpsr", "fpcr"]


def qemu_cmd(elf, log, fpu):
    return ["qemu-system-aarch64", "-M", "virt,gic-version=2", "-cpu", "max", "-m", "128M",
            "-display", "none", "-monitor", "none", "-chardev", "stdio,id=con,mux=on", "-serial", "chardev:con",
            "-semihosting-config", "enable=on,target=native,chardev=con",
            "-icount", "shift=4,align=off,sleep=off", "-singlestep",
            "-d", "cpu,nochain" + (",fpu" if fpu else ""), "-D", log, "-kernel", elf]


def reg_name(name):
    """QEMU's PC/SP/X07 -> commit-log names pc/sp/x7."""
    return name.lower() if name in ("PC", "SP") else f"x{int(name[1:])}"


def parse_qemu_log(path, limit):
    state = None
    with open(path, errors="replace") as f:
        for line in f:
            if " PC=" in line or line.startswith("PC="):
                if state is not None:
                    yield state
                    limit -= 1
                    if limit <= 0:
                        return
                state = {}
            if state is None:
                continue
            for name, val in REG_RE.findall(line):
                state[reg_name(name)] = val
            m = PSTATE_RE.search(line)
            if m:
                state["nzcv"] = "%x" % (int(m.group(1), 16) >> 28)
            for n, hi, lo in Q_RE.findall(line):
                state[f"v{int(n)}"] = hi + lo
            for which, val in FP_RE.findall(line):
                state["fpcr" if which == "C" else "fpsr"] = val
    if state is not None:
        yield state


class Elf:
    def __init__(self, path):
        with open(path, "rb") as f:
            self.data = f.read()
        phoff, = struct.unpack_from("<Q", self.data, 32)
        phentsize, phnum = struct.unpack_from("<HH", self.data, 54)
        self.segs = []
        for i in range(phnum):
            p_type, _, p_off, p_vaddr, _, p_filesz = struct.unpack_from("<IIQQQQ", self.data, phoff + i * phentsize)
            if p_type == 1:
                self.segs.append((p_vaddr, p_off, p_filesz))

    def word(self, addr):
        for vaddr, off, size in self.segs:
            if vaddr <= addr < vaddr + size - 3:
                return struct.unpack_from("<I", self.data, off + addr - vaddr)[0]
        return None


def commits_from_qemu(states, elf):
    prev = None
    for st in states:
        if prev is not None:
            delta = {k: v for k, v in st.items() if k != "pc" and prev.get(k) != v}
            pc = int(prev["pc"], 16)
            yield pc, elf.word(pc), delta
        prev = st


def parse_emu_log(path, limit):
    with open(path, errors="replace") as f:
        for line in f:
            if not line.strip() or line.startswith("#"):
                continue
            parts = line.split()
            delta = dict(p.split("=", 1) for p in parts[2:])
            yield int(parts[0], 16), int(parts[1], 16), delta
            limit -= 1
            if limit <= 0:
                return


def fmt(pc, insn, delta):
    regs = " ".join(f"{k}={delta[k]}" for k in REG_ORDER if k in delta)
    return f"{pc:016x} {insn if insn is None else format(insn, '08x')} {regs}".rstrip()


def disassembly(elf_path):
    objdump = next((p for p in (f"/usr/lib/llvm-{v}/bin/llvm-objdump" for v in range(30, 13, -1)) if os.path.exists(p)), "llvm-objdump")
    out = subprocess.run([objdump, "-d", "--no-show-raw-insn", elf_path], capture_output=True, text=True).stdout
    table = {}
    for line in out.splitlines():
        m = re.match(r"\s*([0-9a-f]+):\s+(.*)", line)
        if m:
            table[int(m.group(1), 16)] = m.group(2).strip()
    return table


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("elf")
    ap.add_argument("--emu-log", help="one-emu --trace-commit output to compare against")
    ap.add_argument("--max", type=int, default=2_000_000, help="maximum number of instructions")
    ap.add_argument("--fpu", action="store_true", help="also compare V registers, FPCR and FPSR")
    ap.add_argument("--context", type=int, default=10, help="instructions shown before a mismatch")
    args = ap.parse_args()
    elf = Elf(args.elf)
    with tempfile.TemporaryDirectory() as tmp:
        log = os.path.join(tmp, "qemu.log")
        subprocess.run(qemu_cmd(args.elf, log, args.fpu), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                       stdin=subprocess.DEVNULL, timeout=600)
        qemu = list(commits_from_qemu(parse_qemu_log(log, args.max + 1), elf))
    if not args.emu_log:
        for c in qemu:
            print(fmt(*c))
        return 0
    emu = list(parse_emu_log(args.emu_log, args.max))
    keys = set(REG_ORDER[:33]) | (set(REG_ORDER[33:]) if args.fpu else set())
    dis = None
    for i, (q, e) in enumerate(zip(qemu, emu)):
        qd = {k: v for k, v in q[2].items() if k in keys}
        ed = {k: v.lower().zfill(len(qd.get(k, v))) for k, v in e[2].items() if k in keys}
        if q[0] != e[0] or qd != ed:
            dis = dis or disassembly(args.elf)
            print(f"first mismatch at instruction #{i}")
            for pc, insn, d in qemu[max(0, i - args.context):i]:
                print(f"  {fmt(pc, insn, d)}    ; {dis.get(pc, '')}")
            print(f"  qemu: {fmt(*q)}    ; {dis.get(q[0], '')}")
            print(f"  emu : {fmt(*e)}")
            return 1
    n = min(len(qemu), len(emu))
    print(f"{n} instructions match" + ("" if len(qemu) == len(emu) else f" (qemu {len(qemu)}, emu {len(emu)})"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
