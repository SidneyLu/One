#!/usr/bin/env python3
"""Generate encoding tests (tests/mc/<level>/<group>.s) and disassembly tests
(tests/objdump/<level>_<group>.s) from one list of instructions per group.

Encodings and disassembly come from llvm-mc / llvm-objdump; lines that llvm-mc rejects are
reported and dropped.   python3 tools/gen/gen_mc.py --update
"""
import argparse
import os
import random
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.dirname(HERE))
from isa_cases import random_bitmask  # noqa: E402
from onetest import config  # noqa: E402

MATTR = "+v9a,+sve2"
R = random.Random(2026)


def x():
    return f"x{R.randint(0, 30)}"


def w():
    return f"w{R.randint(0, 30)}"


def xs():  # register or SP
    return R.choice([x(), "sp"])


def imm(lo, hi):
    return R.randint(lo, hi)


def many(n, f):
    return [f() for _ in range(n)]


# ------------------------------------------------------------------- int groups
def g_arith():
    out = []
    for r, bits in ((x, 64), (w, 32)):
        out += many(4, lambda: f"add {r()}, {r()}, #{imm(0, 4095)}")
        out += many(3, lambda: f"subs {r()}, {r()}, #{imm(0, 4095)}, lsl #12")
        out += many(4, lambda: f"{R.choice(['add', 'adds', 'sub', 'subs'])} {r()}, {r()}, {r()}, {R.choice(['lsl', 'lsr', 'asr'])} #{imm(0, bits - 1)}")
        out += many(3, lambda: f"{R.choice(['adc', 'adcs', 'sbc', 'sbcs'])} {r()}, {r()}, {r()}")
        out += many(2, lambda: f"{R.choice(['neg', 'negs', 'ngc', 'ngcs'])} {r()}, {r()}")
        out += many(2, lambda: f"{R.choice(['cmp', 'cmn'])} {r()}, #{imm(0, 4095)}")
    out += many(6, lambda: f"{R.choice(['add', 'sub', 'adds', 'subs'])} {x()}, {x()}, {w()}, {R.choice(['uxtb', 'uxth', 'uxtw', 'sxtb', 'sxth', 'sxtw'])} #{imm(0, 4)}")
    out += many(3, lambda: f"add {x()}, {x()}, {x()}, {R.choice(['uxtx', 'sxtx'])} #{imm(0, 4)}")
    out += ["add sp, sp, #16", "sub sp, sp, #0x40", "mov x29, sp", "mov sp, x0", "add x0, sp, w1, uxtw #2", "cmp sp, #8"]
    return out


def g_logic():
    out = []
    for r, bits in ((x, 64), (w, 32)):
        out += many(5, lambda: f"{R.choice(['and', 'orr', 'eor', 'ands'])} {r()}, {r()}, #{random_bitmask(R, bits):#x}")
        out += many(6, lambda: f"{R.choice(['and', 'bic', 'orr', 'orn', 'eor', 'eon', 'ands', 'bics'])} {r()}, {r()}, {r()}, {R.choice(['lsl', 'lsr', 'asr', 'ror'])} #{imm(0, bits - 1)}")
        out += many(2, lambda: f"tst {r()}, #{random_bitmask(R, bits):#x}")
        out += many(2, lambda: f"mvn {r()}, {r()}")
        out += [f"mov {r()}, {r()}"]
    out += ["orr sp, x1, #0xff", "and sp, x0, #0xfffffffffffffff0"]
    return out


def g_move():
    out = []
    out += many(6, lambda: f"movz {x()}, #{imm(0, 65535):#x}, lsl #{R.choice([0, 16, 32, 48])}")
    out += many(4, lambda: f"movn {w()}, #{imm(0, 65535):#x}, lsl #{R.choice([0, 16])}")
    out += many(6, lambda: f"movk {x()}, #{imm(0, 65535):#x}, lsl #{R.choice([0, 16, 32, 48])}")
    out += ["mov x0, #0", "mov x1, #-1", "mov w2, #0x12340000", "mov x3, #0xffffffffffff1234", "mov x4, #0xff00ff00ff00ff00",
            "mov w5, #0x55555555", "mov x6, #-0x10000"]
    return out


def g_bitfield():
    out = []
    for r, bits in ((x, 64), (w, 32)):
        def bf():
            lsb = imm(0, bits - 1)
            width = imm(1, bits - lsb)
            return lsb, width
        out += many(2, lambda: f"lsl {r()}, {r()}, #{imm(0, bits - 1)}")
        out += many(2, lambda: f"lsr {r()}, {r()}, #{imm(0, bits - 1)}")
        out += many(2, lambda: f"asr {r()}, {r()}, #{imm(0, bits - 1)}")
        for op in ("ubfx", "sbfx", "ubfiz", "sbfiz", "bfi", "bfxil"):
            lsb, width = bf()
            out.append(f"{op} {r()}, {r()}, #{lsb}, #{width}")
        out += many(2, lambda: f"extr {r()}, {r()}, {r()}, #{imm(0, bits - 1)}")
        out += [f"ror {r()}, {r()}, #{imm(1, bits - 1)}"]
    out += ["sxtb x0, w1", "sxth w2, w3", "sxtw x4, w5", "uxtb w6, w7", "uxth w8, w9", "ubfm x0, x1, #3, #9", "sbfm w2, w3, #31, #4",
            "bfm x4, x5, #60, #3", "bfc x0, #8, #4"]
    return out


def g_dp():
    out = []
    for r in (x, w):
        out += many(2, lambda: f"{R.choice(['lsl', 'lsr', 'asr', 'ror'])} {r()}, {r()}, {r()}")
        out += many(2, lambda: f"{R.choice(['lslv', 'lsrv', 'asrv', 'rorv'])} {r()}, {r()}, {r()}")
        out += many(2, lambda: f"{R.choice(['udiv', 'sdiv'])} {r()}, {r()}, {r()}")
        out += many(3, lambda: f"{R.choice(['rbit', 'rev', 'rev16', 'clz', 'cls'])} {r()}, {r()}")
    out += ["rev32 x0, x1", "rev64 x2, x3"]
    out += many(4, lambda: f"{R.choice(['madd', 'msub'])} {x()}, {x()}, {x()}, {x()}")
    out += many(3, lambda: f"{R.choice(['smaddl', 'umaddl', 'smsubl', 'umsubl'])} {x()}, {w()}, {w()}, {x()}")
    out += many(3, lambda: f"{R.choice(['smull', 'umull', 'smnegl', 'umnegl'])} {x()}, {w()}, {w()}")
    out += many(3, lambda: f"{R.choice(['mul', 'mneg', 'smulh', 'umulh'])} {x()}, {x()}, {x()}")
    out += ["mul w0, w1, w2", "madd w3, w4, w5, w6"]
    return out


def g_condsel():
    conds = ["eq", "ne", "hs", "lo", "mi", "pl", "vs", "vc", "hi", "ls", "ge", "lt", "gt", "le"]
    out = []
    for r in (x, w):
        out += many(4, lambda: f"{R.choice(['csel', 'csinc', 'csinv', 'csneg'])} {r()}, {r()}, {r()}, {R.choice(conds + ['al'])}")
        out += many(3, lambda: f"{R.choice(['cset', 'csetm'])} {r()}, {R.choice(conds)}")
        out += many(3, lambda: f"{R.choice(['cinc', 'cinv', 'cneg'])} {r()}, {r()}, {R.choice(conds)}")
        out += many(3, lambda: f"{R.choice(['ccmp', 'ccmn'])} {r()}, {r()}, #{imm(0, 15)}, {R.choice(conds)}")
        out += many(3, lambda: f"{R.choice(['ccmp', 'ccmn'])} {r()}, #{imm(0, 31)}, #{imm(0, 15)}, {R.choice(conds)}")
    return out


def g_branch():
    conds = ["eq", "ne", "hs", "lo", "mi", "pl", "vs", "vc", "hi", "ls", "ge", "lt", "gt", "le", "al"]
    out = many(4, lambda: f"b #{4 * imm(-2000, 2000)}")
    out += many(4, lambda: f"bl #{4 * imm(-2000, 2000)}")
    out += [f"b.{c} #{4 * imm(-500, 500)}" for c in conds]
    out += many(4, lambda: f"{R.choice(['cbz', 'cbnz'])} {R.choice([x(), w()])}, #{4 * imm(-500, 500)}")
    out += many(3, lambda: f"{R.choice(['tbz', 'tbnz'])} {x()}, #{imm(32, 63)}, #{4 * imm(-500, 500)}")
    out += many(3, lambda: f"{R.choice(['tbz', 'tbnz'])} {w()}, #{imm(0, 31)}, #{4 * imm(-500, 500)}")
    out += ["br x16", "blr x8", "ret", "ret x3"]
    return out


def g_ldst():
    out = []
    out += many(4, lambda: f"ldr {x()}, [{xs()}, #{8 * imm(0, 4095)}]")
    out += many(3, lambda: f"str {w()}, [{xs()}, #{4 * imm(0, 4095)}]")
    out += many(3, lambda: f"{R.choice(['ldrb', 'strb', 'ldrsb'])} {w()}, [{xs()}, #{imm(0, 4095)}]")
    out += many(3, lambda: f"{R.choice(['ldrh', 'strh', 'ldrsh'])} {w()}, [{xs()}, #{2 * imm(0, 4095)}]")
    out += many(2, lambda: f"ldrsw {x()}, [{xs()}, #{4 * imm(0, 4095)}]")
    out += many(4, lambda: f"{R.choice(['ldr', 'str'])} {x()}, [{xs()}, #{imm(-256, 255)}]!")
    out += many(4, lambda: f"{R.choice(['ldr', 'str'])} {w()}, [{xs()}], #{imm(-256, 255)}")
    out += many(4, lambda: f"{R.choice(['ldur', 'stur'])} {x()}, [{xs()}, #{imm(-256, 255)}]")
    out += many(2, lambda: f"ldursw {x()}, [{xs()}, #{imm(-256, 255)}]")
    out += many(4, lambda: f"ldr {x()}, [{xs()}, {x()}, lsl #3]")
    out += many(4, lambda: f"{R.choice(['ldr', 'str'])} {w()}, [{xs()}, {w()}, {R.choice(['uxtw', 'sxtw'])} #2]")
    out += many(2, lambda: f"ldrb {w()}, [{xs()}, {x()}]")
    out += many(4, lambda: f"{R.choice(['ldp', 'stp'])} {x()}, {x()}, [{xs()}, #{8 * imm(-64, 63)}]")
    out += many(3, lambda: f"{R.choice(['ldp', 'stp'])} {w()}, {w()}, [{xs()}, #{4 * imm(-64, 63)}]!")
    out += many(3, lambda: f"{R.choice(['ldp', 'stp'])} {x()}, {x()}, [{xs()}], #{8 * imm(-64, 63)}")
    out += ["ldpsw x0, x1, [x2, #8]", "stp x29, x30, [sp, #-16]!", "ldp x29, x30, [sp], #16", "ldr x0, #1024",
            "ldr w1, #-8", "ldrsw x2, #64", "prfm pldl1keep, [x0, #64]", "prfm pstl2strm, [x1, x2]"]
    return out


def g_atomic():
    out = []
    for sz, r in (("", "x"), ("", "w"), ("h", "w"), ("b", "w")):
        out.append(f"ldxr{sz} {r}0, [x1]")
        out.append(f"stxr{sz} w2, {r}3, [x4]")
        out.append(f"ldaxr{sz} {r}5, [x6]")
        out.append(f"stlxr{sz} w7, {r}8, [x9]")
        out.append(f"ldar{sz} {r}10, [x11]")
        out.append(f"stlr{sz} {r}12, [sp]")
    out += ["ldxp x0, x1, [x2]", "stxp w3, x4, x5, [x6]", "ldapr x0, [x1]", "ldaprb w2, [x3]", "clrex", "clrex #5"]
    for op in ("ldadd", "ldclr", "ldeor", "ldset", "ldsmax", "ldsmin", "ldumax", "ldumin", "swp"):
        sfx = R.choice(["", "a", "l", "al"])
        sz, r = R.choice([("", "x"), ("", "w"), ("h", "w"), ("b", "w")])
        out.append(f"{op}{sfx}{sz} {r}{imm(0, 30)}, {r}{imm(0, 30)}, [x{imm(0, 30)}]")
    out += ["cas x0, x1, [x2]", "casal w3, w4, [x5]", "casab w6, w7, [x8]", "caslh w9, w10, [sp]", "casp x0, x1, x2, x3, [x4]",
            "stadd x0, [x1]", "stclrl w2, [x3]", "steorb w4, [x5]", "stsmaxh w6, [x7]"]
    return out


def g_system():
    return ["nop", "yield", "wfe", "wfi", "sev", "sevl", "isb", "dmb ish", "dmb ishld", "dsb sy", "dsb ishst", "dmb oshst",
            "mrs x0, nzcv", "msr nzcv, x1", "mrs x2, tpidr_el0", "msr tpidr_el0, x3", "mrs x4, currentel", "mrs x5, daif",
            "msr daifset, #2", "msr daifclr, #0xf", "msr spsel, #1", "mrs x6, sctlr_el1", "msr sctlr_el1, x7",
            "msr vbar_el1, x8", "mrs x9, esr_el1", "mrs x10, far_el1", "msr elr_el1, x11", "msr spsr_el1, x12",
            "msr ttbr0_el1, x13", "msr ttbr1_el1, x14", "msr tcr_el1, x15", "msr mair_el1, x16", "mrs x17, cntpct_el0",
            "mrs x18, cntfrq_el0", "msr cntp_cval_el0, x19", "msr cntp_ctl_el0, x20", "mrs x21, id_aa64pfr0_el1",
            "msr cpacr_el1, x22", "msr zcr_el1, x23", "msr sp_el0, x24", "mrs x25, mpidr_el1", "mrs x26, midr_el1",
            "svc #0", "svc #0x1234", "hvc #0", "brk #0x3e8", "hlt #0xf000", "eret", "tlbi vmalle1", "tlbi vmalle1is",
            "tlbi vae1, x0", "tlbi vale1is, x1", "tlbi aside1, x2", "tlbi vaae1is, x3", "ic iallu", "ic ialluis",
            "dc civac, x4", "dc cvac, x5", "dc zva, x6", "at s1e1r, x7", "at s1e0w, x8", "mrs x9, par_el1",
            "mrs x0, fpcr", "msr fpsr, x1"]


def g_pcrel():
    return many(6, lambda: f"adr {x()}, #{imm(-1000000, 1000000)}") + many(6, lambda: f"adrp {x()}, #{4096 * imm(-100000, 100000)}")


INT = {"arith": g_arith, "logic": g_logic, "move": g_move, "bitfield": g_bitfield, "dp": g_dp, "condsel": g_condsel,
       "branch": g_branch, "ldst": g_ldst, "atomic": g_atomic, "system": g_system, "pcrel": g_pcrel}


def levels():
    out = {"int": INT}
    try:
        import mc_vec
        out.update(mc_vec.GROUPS)
    except ImportError:
        pass
    return out


def run(cmd, **kw):
    return subprocess.run(cmd, capture_output=True, text=True, **kw)


def validate(tools, entries):
    """Keep the entries (one or more instructions) llvm-mc accepts, with their encodings."""
    good, bad = [], []
    for entry in entries:
        n = entry.count("\n") + 1
        p = run([tools.llvm_mc, "-triple=aarch64", f"-mattr={MATTR}", "-show-encoding"], input=entry + "\n")
        enc = re.findall(r"// encoding: (\[[^\]]*\])", p.stdout)
        if p.returncode == 0 and len(enc) == n and "warning" not in p.stderr:
            good.append((entry.split("\n"), enc))
        else:
            bad.append(entry.replace("\n", "; "))
    return good, bad


def generate(tools, level, name, entries):
    validated, bad = validate(tools, entries)
    for b in bad:
        print(f"  dropped ({level}/{name}): {b}")
    good = [ins for insns, _ in validated for ins in insns]
    src = "\n".join("\t" + l for l in good) + "\n"
    hdr = "// Generated by tools/gen/gen_mc.py - do not edit (make golden SUITE=mc).\n"
    mc_lines = [hdr.rstrip(), f"// RUN: %mc -triple=aarch64 -mattr={MATTR} -show-encoding %s | FileCheck %s"]
    for insns, encs in validated:
        for ins, e in zip(insns, encs):
            mc_lines += ["\t" + ins, f"// CHECK: encoding: {e}"]
    os.makedirs(os.path.join(config.TESTS, "mc", level), exist_ok=True)
    with open(os.path.join(config.TESTS, "mc", level, name + ".s"), "w", newline="\n") as f:
        f.write("\n".join(mc_lines) + "\n")
    # disassembly test: assembled by llvm-mc, printed by %objdump, compared with llvm-objdump
    with tempfile.TemporaryDirectory() as tmp:
        s, o = os.path.join(tmp, "t.s"), os.path.join(tmp, "t.o")
        with open(s, "w") as f:
            f.write(src)
        run([tools.llvm_mc, "-triple=aarch64", f"-mattr={MATTR}", "-filetype=obj", s, "-o", o], check=True)
        dis = run([tools.llvm_objdump, "-d", "--no-show-raw-insn", "--no-leading-addr", f"--mattr={MATTR}", o]).stdout
    insns = [l.strip() for l in dis.splitlines() if l.startswith("\t") or l.startswith("        ")]
    od_lines = [hdr.rstrip(), f"// RUN: %ref_mc -triple=aarch64 -mattr={MATTR} -filetype=obj %s -o %t.o",
                f"// RUN: %objdump -d --no-show-raw-insn --no-leading-addr --mattr={MATTR} %t.o | FileCheck %s"]
    od_lines += ["\t" + l for l in good]
    od_lines += ["// CHECK: " + re.sub(r"\s+", "{{[[:space:]]+}}", l) for l in insns]
    os.makedirs(os.path.join(config.TESTS, "objdump"), exist_ok=True)
    with open(os.path.join(config.TESTS, "objdump", f"{level}_{name}.s"), "w", newline="\n") as f:
        f.write("\n".join(od_lines) + "\n")
    return len(good)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--update", action="store_true")
    args = ap.parse_args()
    if not args.update:
        ap.error("pass --update")
    tools = config.Tools()
    total = 0
    for level, groups in levels().items():
        for name, fn in groups.items():
            n = generate(tools, level, name, fn())
            print(f"mc/{level}/{name}: {n} instructions")
            total += n
    print(f"gen_mc: {total} instructions")


if __name__ == "__main__":
    main()
