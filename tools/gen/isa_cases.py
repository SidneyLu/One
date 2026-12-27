"""Case templates for generated ISA tests (mini and int levels).

A group produces Cases: assembly lines that compute something, plus the registers whose
values are stored into result slots. Expected values are NOT computed here: gen_isa.py runs a
probe build on QEMU and records what the reference produces.

Register use inside cases: x0-x17 and x19 are free; x20 = result base, x21 = expected base,
x28 = saved link register (all set up by gen_isa.py).
"""
import random

EDGE64 = [0, 1, 2, 0x7F, 0x80, 0xFF, 0x7FFF, 0x8000, 0xFFFF, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF,
          0x100000000, 0x7FFFFFFFFFFFFFFF, 0x8000000000000000, 0xFFFFFFFFFFFFFFFF, 0xFFFFFFFFFFFFFFFE]
CONDS = ["eq", "ne", "cs", "cc", "mi", "pl", "vs", "vc", "hi", "ls", "ge", "lt", "gt", "le", "al"]


class Case:
    def __init__(self, name, lines, stores):
        self.name, self.lines, self.stores = name, lines, stores


class Group:
    def __init__(self, name, seed):
        self.name = name
        self.rng = random.Random(f"{name}-{seed}")
        self.cases = []
        self.data = []      # lines for the .data section (fixed address, identical in probe/check)
        self.rodata = []    # lines for .rodata (literal pools)
        self._label = 0

    # ---- helpers -------------------------------------------------------
    def label(self):
        self._label += 1
        return f".L{self.name}_{self._label}"

    def val(self, bits=64):
        if self.rng.random() < 0.5:
            v = self.rng.choice(EDGE64)
        else:
            v = self.rng.getrandbits(64)
        return v & ((1 << bits) - 1)

    @staticmethod
    def li(reg, value):
        """MOVZ/MOVK sequence (mini instructions only). reg is xN or wN."""
        bits = 32 if reg.startswith("w") else 64
        v = value & ((1 << bits) - 1)
        parts = [(v >> (16 * i)) & 0xFFFF for i in range(bits // 16)]
        lines, first = [], True
        for i, p in enumerate(parts):
            if p == 0:
                continue
            lines.append(f"{'movz' if first else 'movk'} {reg}, #{p:#x}, lsl #{16 * i}")
            first = False
        return lines or [f"movz {reg}, #0"]

    def nzcv(self, reg="x19"):
        """Materialise NZCV as (N<<3|Z<<2|C<<1|V) with conditional branches (mini only)."""
        out = [f"movz {reg}, #0"]
        for cond, bit in (("pl", 8), ("ne", 4), ("cc", 2), ("vc", 1)):
            l = self.label()
            out += [f"b.{cond} {l}", f"add {reg}, {reg}, #{bit}", f"{l}:"]
        return out

    def add(self, name, lines, stores):
        self.cases.append(Case(f"{self.name}_{len(self.cases)}_{name}", lines, stores))

    def flags_from(self, a, b, bits=64):
        """Set NZCV by comparing two constants."""
        r = "x" if bits == 64 else "w"
        return self.li(f"{r}16", a) + self.li(f"{r}17", b) + [f"cmp {r}16, {r}17"]


def decode_bitmask(n, imms, immr, size):
    """Arm DecodeBitMasks: value of a logical immediate, or None if the encoding is reserved."""
    combined = (n << 6) | (~imms & 0x3F)
    if combined == 0:
        return None
    length = combined.bit_length() - 1
    if length < 1 or (size == 32 and n):
        return None
    levels = (1 << length) - 1
    s, r = imms & levels, immr & levels
    if s == levels:
        return None
    esize = 1 << length
    welem = (1 << (s + 1)) - 1
    elem = ((welem >> r) | (welem << (esize - r))) & ((1 << esize) - 1)
    val = 0
    for i in range(size // esize):
        val |= elem << (i * esize)
    return val


def random_bitmask(rng, size):
    while True:
        v = decode_bitmask(rng.randint(0, 1) if size == 64 else 0, rng.randint(0, 63), rng.randint(0, 63), size)
        if v is not None:
            return v


# =========================================================================== mini
def mini_arith(g):
    for _ in range(12):
        a, imm = g.val(), g.rng.randint(0, 4095)
        for op in ("add", "adds", "sub", "subs"):
            st = ["x0"] + (["x19"] if op.endswith("s") else [])
            g.add(op + "_imm", g.li("x1", a) + [f"{op} x0, x1, #{imm}"] + (g.nzcv() if op.endswith("s") else []), st)
    for _ in range(12):
        a, b = g.val(), g.val()
        for op in ("add", "adds", "sub", "subs"):
            st = ["x0"] + (["x19"] if op.endswith("s") else [])
            g.add(op + "_reg", g.li("x1", a) + g.li("x2", b) + [f"{op} x0, x1, x2"] + (g.nzcv() if op.endswith("s") else []), st)
    for _ in range(6):
        a = g.val()
        g.add("cmp_imm", g.li("x1", a) + [f"cmp x1, #{g.rng.randint(0, 4095)}"] + g.nzcv(), ["x19"])
    g.add("sp_add", ["add x1, sp, #0", "add sp, sp, #0", "sub sp, sp, #32", "add x0, sp, #0", "add sp, sp, #32",
                     "sub x0, x1, x0"], ["x0"])


def mini_logic(g):
    for _ in range(10):
        a, b = g.val(), g.val()
        for op in ("and", "orr", "eor"):
            g.add(op, g.li("x1", a) + g.li("x2", b) + [f"{op} x0, x1, x2"], ["x0"])
    for _ in range(3):
        g.add("mov_reg", g.li("x3", g.val()) + ["orr x0, xzr, x3"], ["x0"])


def mini_move(g):
    for _ in range(16):
        v = g.val()
        g.add("movz_movk", g.li("x0", v), ["x0"])
    for hw in range(4):
        g.add(f"movz_hw{hw}", [f"movz x0, #{g.rng.randint(0, 65535):#x}, lsl #{16 * hw}"], ["x0"])
        g.add(f"movk_hw{hw}", g.li("x0", g.val()) + [f"movk x0, #{g.rng.randint(0, 65535):#x}, lsl #{16 * hw}"], ["x0"])
    a, b = g.label(), g.label()
    g.add("adr_diff", [f"adr x1, {a}", f"adr x2, {b}", f"{a}:", "add x3, x3, #0", "add x3, x3, #0", f"{b}:",
                       "sub x0, x2, x1"], ["x0"])
    g.data += ["move_data:", "    .quad 0"]
    g.add("adr_data", ["adr x0, move_data"], ["x0"])


def mini_mem(g):
    g.data += ["mini_data:"] + [f"    .quad {g.rng.getrandbits(64):#018x}" for _ in range(16)] + ["mini_scratch:", "    .zero 256"]
    for i in range(8):
        g.add("ldr_x", ["adr x1, mini_data", f"ldr x0, [x1, #{8 * i}]"], ["x0"])
    for i in range(8):
        g.add("ldrb", ["adr x1, mini_data", f"ldrb w0, [x1, #{g.rng.randint(0, 127)}]"], ["x0"])
    for i in range(6):
        v = g.val()
        off = 8 * g.rng.randint(0, 31)
        g.add("str_ldr_x", ["adr x1, mini_scratch"] + g.li("x2", v) + [f"str x2, [x1, #{off}]", f"ldr x0, [x1, #{off}]"], ["x0"])
    for i in range(6):
        off = g.rng.randint(0, 255)
        g.add("strb_ldr", ["adr x1, mini_scratch"] + g.li("x2", g.val()) + [f"strb w2, [x1, #{off}]", f"ldr x0, [x1, #{off & ~7}]"], ["x0"])
    g.add("sp_str_ldr", g.li("x2", g.val()) + ["sub sp, sp, #16", "str x2, [sp, #8]", "ldr x0, [sp, #8]", "add sp, sp, #16"], ["x0"])


def mini_branch(g):
    for _ in range(6):
        a, b = g.val(), g.val()
        for cond in ("eq", "ne", "cs", "cc", "mi", "pl", "vs", "vc", "hi", "ls", "ge", "lt", "gt", "le"):
            l = g.label()
            g.add(f"b{cond}", g.li("x1", a) + g.li("x2", b) + ["subs x3, x1, x2", "movz x0, #1", f"b.{cond} {l}",
                                                                 "movz x0, #2", f"{l}:"], ["x0"])
    for v in (0, 1, 0x8000000000000000):
        for op in ("cbz", "cbnz"):
            l = g.label()
            g.add(op, g.li("x1", v) + ["movz x0, #1", f"{op} x1, {l}", "movz x0, #2", f"{l}:"], ["x0"])
    l1, l2 = g.label(), g.label()
    g.add("b_forward", ["movz x0, #1", f"b {l1}", "movz x0, #2", f"{l1}:", "add x0, x0, #10"], ["x0"])
    g.add("bl_ret", ["movz x0, #0", f"bl {l2}", "add x0, x0, #100", f"b {l2}_end", f"{l2}:", "add x0, x0, #7", "ret",
                     f"{l2}_end:"], ["x0"])
    l3 = g.label()
    g.add("loop", ["movz x0, #0", "movz x1, #10", f"{l3}:", "add x0, x0, #3", "subs x1, x1, #1", f"b.ne {l3}"], ["x0"])


# ============================================================================ int
def _ops_flags(g, op, dst):
    return g.nzcv() if op.endswith("s") or op in ("cmp", "cmn", "tst") else []


def dp_addsub_imm(g):
    for r, bits in (("x", 64), ("w", 32)):
        for _ in range(8):
            a, imm, sh = g.val(bits), g.rng.randint(0, 4095), g.rng.choice(["", ", lsl #12"])
            for op in ("add", "adds", "sub", "subs"):
                g.add(f"{op}_{r}", g.li(f"{r}1", a) + [f"{op} {r}0, {r}1, #{imm}{sh}"] + _ops_flags(g, op, "x0"),
                      ["x0"] + (["x19"] if op.endswith("s") else []))
            g.add(f"cmn_{r}", g.li(f"{r}1", a) + [f"cmn {r}1, #{imm}"] + g.nzcv(), ["x19"])
    g.add("add_sp", ["mov x1, sp", "sub sp, sp, #0x40", "add x0, sp, #0x18", "add sp, sp, #0x40", "sub x0, x1, x0"], ["x0"])


def dp_addsub_shift(g):
    for r, bits in (("x", 64), ("w", 32)):
        for _ in range(10):
            a, b = g.val(bits), g.val(bits)
            sh, amt = g.rng.choice(["lsl", "lsr", "asr"]), g.rng.randint(0, bits - 1)
            for op in ("add", "adds", "sub", "subs"):
                g.add(f"{op}_{sh}_{r}", g.li(f"{r}1", a) + g.li(f"{r}2", b) + [f"{op} {r}0, {r}1, {r}2, {sh} #{amt}"]
                      + _ops_flags(g, op, "x0"), ["x0"] + (["x19"] if op.endswith("s") else []))
            g.add(f"neg_{r}", g.li(f"{r}2", b) + [f"negs {r}0, {r}2, {sh} #{amt}"] + g.nzcv(), ["x0", "x19"])
            g.add(f"cmp_{r}", g.li(f"{r}1", a) + g.li(f"{r}2", b) + [f"cmp {r}1, {r}2, {sh} #{amt}"] + g.nzcv(), ["x19"])


def dp_addsub_ext(g):
    for _ in range(12):
        a, b = g.val(), g.val()
        ext, amt = g.rng.choice(["uxtb", "uxth", "uxtw", "uxtx", "sxtb", "sxth", "sxtw", "sxtx"]), g.rng.randint(0, 4)
        src = "x2" if ext.endswith("x") else "w2"
        for op in ("add", "adds", "sub", "subs"):
            g.add(f"{op}_{ext}", g.li("x1", a) + g.li("x2", b) + [f"{op} x0, x1, {src}, {ext} #{amt}"] + _ops_flags(g, op, "x0"),
                  ["x0"] + (["x19"] if op.endswith("s") else []))
    for _ in range(4):
        g.add("add_sp_ext", g.li("x2", g.rng.randint(0, 64)) + ["mov x1, sp", "add x0, sp, w2, uxtw #2", "sub x0, x0, x1"], ["x0"])


def dp_adc(g):
    for r, bits in (("x", 64), ("w", 32)):
        for _ in range(8):
            a, b, c1, c2 = g.val(bits), g.val(bits), g.val(bits), g.val(bits)
            for op in ("adc", "adcs", "sbc", "sbcs"):
                g.add(f"{op}_{r}", g.flags_from(c1, c2, bits) + g.li(f"{r}1", a) + g.li(f"{r}2", b) + [f"{op} {r}0, {r}1, {r}2"]
                      + _ops_flags(g, op, "x0"), ["x0"] + (["x19"] if op.endswith("s") else []))
            g.add(f"ngc_{r}", g.flags_from(c1, c2, bits) + g.li(f"{r}2", b) + [f"ngcs {r}0, {r}2"] + g.nzcv(), ["x0", "x19"])


def dp_logic_imm(g):
    for r, bits in (("x", 64), ("w", 32)):
        for _ in range(10):
            a, imm = g.val(bits), random_bitmask(g.rng, bits)
            for op in ("and", "orr", "eor", "ands"):
                g.add(f"{op}_{r}", g.li(f"{r}1", a) + [f"{op} {r}0, {r}1, #{imm:#x}"] + _ops_flags(g, op, "x0"),
                      ["x0"] + (["x19"] if op == "ands" else []))
            g.add(f"tst_{r}", g.li(f"{r}1", a) + [f"tst {r}1, #{imm:#x}"] + g.nzcv(), ["x19"])
        g.add(f"mov_bitmask_{r}", [f"mov {r}0, #{random_bitmask(g.rng, bits):#x}"], ["x0"])


def dp_logic_reg(g):
    for r, bits in (("x", 64), ("w", 32)):
        for _ in range(6):
            a, b = g.val(bits), g.val(bits)
            sh, amt = g.rng.choice(["lsl", "lsr", "asr", "ror"]), g.rng.randint(0, bits - 1)
            for op in ("and", "bic", "orr", "orn", "eor", "eon", "ands", "bics"):
                g.add(f"{op}_{sh}_{r}", g.li(f"{r}1", a) + g.li(f"{r}2", b) + [f"{op} {r}0, {r}1, {r}2, {sh} #{amt}"]
                      + _ops_flags(g, op, "x0"), ["x0"] + (["x19"] if op.endswith("s") else []))
            g.add(f"mvn_{r}", g.li(f"{r}2", b) + [f"mvn {r}0, {r}2, {sh} #{amt}"], ["x0"])
            g.add(f"tst_reg_{r}", g.li(f"{r}1", a) + g.li(f"{r}2", b) + [f"tst {r}1, {r}2"] + g.nzcv(), ["x19"])


def dp_movewide(g):
    for r, hws in (("x", 4), ("w", 2)):
        for _ in range(6):
            imm, hw = g.rng.randint(0, 0xFFFF), g.rng.randrange(hws)
            g.add(f"movz_{r}", [f"movz {r}0, #{imm:#x}, lsl #{16 * hw}"], ["x0"])
            g.add(f"movn_{r}", [f"movn {r}0, #{imm:#x}, lsl #{16 * hw}"], ["x0"])
            g.add(f"movk_{r}", g.li(f"{r}0", g.val()) + [f"movk {r}0, #{imm:#x}, lsl #{16 * hw}"], ["x0"])
    for v in (0, -1, -2, 0x12340000, -0x10001 & 0xFFFFFFFFFFFFFFFF):
        g.add("mov_alias", [f"mov x0, #{v}"], ["x0"])


def dp_bitfield(g):
    for r, bits in (("x", 64), ("w", 32)):
        for _ in range(4):
            a, b = g.val(bits), g.val(bits)
            sh = g.rng.randint(0, bits - 1)
            lsb = g.rng.randint(0, bits - 1)
            width = g.rng.randint(1, bits - lsb)
            for ins in (f"lsl {r}0, {r}1, #{sh}", f"lsr {r}0, {r}1, #{sh}", f"asr {r}0, {r}1, #{sh}",
                        f"ubfx {r}0, {r}1, #{lsb}, #{width}", f"sbfx {r}0, {r}1, #{lsb}, #{width}",
                        f"ubfiz {r}0, {r}1, #{lsb}, #{width}", f"sbfiz {r}0, {r}1, #{lsb}, #{width}",
                        f"sxtb {r}0, w1", f"sxth {r}0, w1", f"uxtb w0, w1", f"uxth w0, w1"):
                g.add(ins.split()[0] + "_" + r, g.li(f"{r}1", a) + [ins], ["x0"])
            for ins in (f"bfi {r}0, {r}1, #{lsb}, #{width}", f"bfxil {r}0, {r}1, #{lsb}, #{width}"):
                g.add(ins.split()[0] + "_" + r, g.li(f"{r}0", b) + g.li(f"{r}1", a) + [ins], ["x0"])
        g.add("sxtw", g.li("x1", g.val()) + ["sxtw x0, w1"], ["x0"])


def dp_extr(g):
    for r, bits in (("x", 64), ("w", 32)):
        for _ in range(8):
            a, b, lsb = g.val(bits), g.val(bits), g.rng.randint(0, bits - 1)
            g.add(f"extr_{r}", g.li(f"{r}1", a) + g.li(f"{r}2", b) + [f"extr {r}0, {r}1, {r}2, #{lsb}"], ["x0"])
            g.add(f"ror_{r}", g.li(f"{r}1", a) + [f"ror {r}0, {r}1, #{lsb}"], ["x0"])


def dp_shiftv(g):
    for r, bits in (("x", 64), ("w", 32)):
        for _ in range(6):
            a, s = g.val(bits), g.rng.choice([0, 1, bits - 1, bits, bits + 5, g.rng.getrandbits(16)])
            for op in ("lsl", "lsr", "asr", "ror"):
                g.add(f"{op}v_{r}", g.li(f"{r}1", a) + g.li(f"{r}2", s) + [f"{op} {r}0, {r}1, {r}2"], ["x0"])


def dp_condsel(g):
    for _ in range(6):
        c1, c2, a, b = g.val(), g.val(), g.val(), g.val()
        for cond in g.rng.sample(CONDS, 5):
            pre = g.flags_from(c1, c2) + g.li("x1", a) + g.li("x2", b)
            for ins in (f"csel x0, x1, x2, {cond}", f"csinc x0, x1, x2, {cond}", f"csinv x0, x1, x2, {cond}",
                        f"csneg x0, x1, x2, {cond}", f"cset x0, {cond}", f"csetm x0, {cond}", f"cinc x0, x1, {cond}",
                        f"cneg w0, w1, {cond}"):
                if ins.startswith(("cset", "cinc", "cneg")) and cond == "al":
                    continue
                g.add(ins.split()[0] + "_" + cond, pre + [ins], ["x0"])


def dp_condcmp(g):
    for _ in range(8):
        c1, c2, a, b = g.val(), g.val(), g.val(), g.val()
        cond, nzcv, imm = g.rng.choice(CONDS), g.rng.randint(0, 15), g.rng.randint(0, 31)
        pre = g.flags_from(c1, c2) + g.li("x1", a) + g.li("x2", b)
        for ins in (f"ccmp x1, x2, #{nzcv}, {cond}", f"ccmn x1, x2, #{nzcv}, {cond}", f"ccmp x1, #{imm}, #{nzcv}, {cond}",
                    f"ccmn w1, #{imm}, #{nzcv}, {cond}", f"ccmp w1, w2, #{nzcv}, {cond}"):
            g.add(ins.split()[0], pre + [ins] + g.nzcv(), ["x19"])


def dp_mul(g):
    for _ in range(8):
        a, b, c = g.val(), g.val(), g.val()
        pre = g.li("x1", a) + g.li("x2", b) + g.li("x3", c)
        for ins in ("mul x0, x1, x2", "madd x0, x1, x2, x3", "msub x0, x1, x2, x3", "mneg x0, x1, x2",
                    "mul w0, w1, w2", "madd w0, w1, w2, w3", "smull x0, w1, w2", "umull x0, w1, w2",
                    "smaddl x0, w1, w2, x3", "umaddl x0, w1, w2, x3", "smsubl x0, w1, w2, x3", "umsubl x0, w1, w2, x3",
                    "smnegl x0, w1, w2", "umnegl x0, w1, w2", "smulh x0, x1, x2", "umulh x0, x1, x2"):
            g.add(ins.split()[0], pre + [ins], ["x0"])


def dp_div(g):
    pairs = [(7, 0), (0, 0), (0x8000000000000000, 0xFFFFFFFFFFFFFFFF), (100, 7), (0xFFFFFFFFFFFFFF9C, 7)]
    pairs += [(g.val(), g.val()) for _ in range(10)]
    for a, b in pairs:
        pre = g.li("x1", a) + g.li("x2", b)
        for ins in ("udiv x0, x1, x2", "sdiv x0, x1, x2", "udiv w0, w1, w2", "sdiv w0, w1, w2"):
            g.add(ins.split()[0], pre + [ins], ["x0"])
    g.add("sdiv_w_overflow", g.li("w1", 0x80000000) + g.li("w2", 0xFFFFFFFF) + ["sdiv w0, w1, w2"], ["x0"])


def dp_bits(g):
    for v in EDGE64[:6] + [g.val() for _ in range(10)]:
        pre = g.li("x1", v)
        for ins in ("clz x0, x1", "cls x0, x1", "rbit x0, x1", "rev x0, x1", "rev16 x0, x1", "rev32 x0, x1",
                    "clz w0, w1", "cls w0, w1", "rbit w0, w1", "rev w0, w1", "rev16 w0, w1"):
            g.add(ins.split()[0], pre + [ins], ["x0"])


def dp_adr(g):
    g.data += ["adr_target0:", "    .quad 0", "    .zero 4000", "adr_target1:", "    .quad 0"]
    g.add("adr_data", ["adr x0, adr_target0", "adr x1, adr_target1", "sub x1, x1, x0"], ["x0", "x1"])
    g.add("adrp_data", ["adrp x0, adr_target1", "adrp x1, adr_target0", "sub x1, x0, x1"], ["x0", "x1"])
    g.add("adrp_add", ["adrp x0, adr_target1", "add x0, x0, :lo12:adr_target1"], ["x0"])


def br_cond(g):
    for _ in range(8):
        a, b = g.val(), g.val()
        for cond in CONDS:
            l = g.label()
            g.add(f"b{cond}", g.flags_from(a, b) + ["mov x0, #1", f"b.{cond} {l}", "mov x0, #2", f"{l}:"], ["x0"])


def br_cbz_tbz(g):
    for v in [0, 1, 0x80000000, 0x100000000] + [g.val() for _ in range(6)]:
        for op, reg in (("cbz", "x1"), ("cbnz", "x1"), ("cbz", "w1"), ("cbnz", "w1")):
            l = g.label()
            g.add(op, g.li("x1", v) + ["mov x0, #1", f"{op} {reg}, {l}", "mov x0, #2", f"{l}:"], ["x0"])
        for bit in g.rng.sample(range(64), 3):
            for op in ("tbz", "tbnz"):
                l = g.label()
                reg = "x1" if bit >= 32 else g.rng.choice(["x1", "w1"])
                g.add(f"{op}{bit}", g.li("x1", v) + ["mov x0, #1", f"{op} {reg}, #{bit}, {l}", "mov x0, #2", f"{l}:"], ["x0"])


def br_indirect(g):
    for i in range(4):
        l, after = g.label(), g.label()
        g.add("br", ["mov x0, #1", f"adr x2, {l}", "br x2", "mov x0, #2", f"{l}:", "add x0, x0, #4"], ["x0"])
        g.add("blr_ret", ["mov x0, #0", f"adr x3, {l}_f", "blr x3", f"b {after}", f"{l}_f:", f"add x0, x0, #{i + 3}",
                          "ret", f"{after}:", "add x0, x0, #100"], ["x0"])
        g.add("ret_reg", ["mov x0, #0", f"adr x4, {l}_r", "ret x4", "mov x0, #9", f"{l}_r:", "add x0, x0, #5"], ["x0"])


def _ls_data(g, n=64):
    g.data += ["ls_data:"] + [f"    .quad {g.rng.getrandbits(64):#018x}" for _ in range(n)] + ["ls_scratch:", "    .zero 1024"]


def ls_basic(g):
    _ls_data(g)
    for _ in range(4):
        o = g.rng.randint(0, 60)
        for ins in (f"ldr x0, [x1, #{8 * o}]", f"ldr w0, [x1, #{4 * o}]", f"ldrh w0, [x1, #{2 * o}]", f"ldrb w0, [x1, #{o}]",
                    f"ldrsb x0, [x1, #{o}]", f"ldrsb w0, [x1, #{o}]", f"ldrsh x0, [x1, #{2 * o}]", f"ldrsh w0, [x1, #{2 * o}]",
                    f"ldrsw x0, [x1, #{4 * o}]"):
            g.add(ins.split()[0], ["adr x1, ls_data", ins], ["x0"])
    for _ in range(4):
        v, o = g.val(), g.rng.randint(0, 100)
        for st, ld in (("str x2", "ldr x0"), ("str w2", "ldr x0"), ("strh w2", "ldr x0"), ("strb w2", "ldr x0")):
            g.add(st.split()[0], ["adr x1, ls_scratch"] + g.li("x2", v) + [f"{st}, [x1, #{8 * o}]", f"{ld}, [x1, #{8 * o}]"], ["x0"])


def ls_index(g):
    # With the MMU off every data access is Device memory, so all accesses here are aligned.
    _ls_data(g)
    for _ in range(6):
        o = g.rng.choice([-248, -16, -8, 8, 16, 24, 248])  # o-4, -o and o+3 must stay within imm9
        base = ["adr x1, ls_data", "add x1, x1, #256"]
        g.add("ldr_pre", base + [f"ldr x0, [x1, #{o}]!", "adr x2, ls_data", "sub x1, x1, x2"], ["x0", "x1"])
        g.add("ldr_post", base + [f"ldr x0, [x1], #{o}", "adr x2, ls_data", "sub x1, x1, x2"], ["x0", "x1"])
        g.add("ldrb_pre", base + [f"ldrb w0, [x1, #{o + 3}]!", "adr x2, ls_data", "sub x1, x1, x2"], ["x0", "x1"])
        g.add("ldur", base + [f"ldur x0, [x1, #{o}]"], ["x0"])
        g.add("ldursw", base + [f"ldursw x0, [x1, #{o - 4}]"], ["x0"])
        g.add("ldurh", base + [f"ldurh w0, [x1, #{o - 2}]"], ["x0"])
        g.add("str_pre_post", ["adr x1, ls_scratch", "add x1, x1, #512"] + g.li("x2", g.val()) +
              [f"str x2, [x1, #{o}]!", f"str x2, [x1], #{-o}", f"ldr x0, [x1, #{o}]", "adr x3, ls_scratch", "sub x1, x1, x3"],
              ["x0", "x1"])
        g.add("stur", ["adr x1, ls_scratch", "add x1, x1, #512"] + g.li("x2", g.val()) +
              [f"stur w2, [x1, #{o - 4}]", f"ldur w0, [x1, #{o - 4}]"], ["x0"])


def ls_regoff(g):
    _ls_data(g)
    for _ in range(6):
        i = g.rng.randint(0, 30)
        pre = (["adr x1, ls_data", "add x1, x1, #256"] + g.li("x2", i) + g.li("x3", (-i) & 0xFFFFFFFFFFFFFFFF)
               + g.li("x6", 8 * i))
        for ins in ("ldr x0, [x1, x6]", "ldr x0, [x1, x2, lsl #3]", "ldr w0, [x1, x2, lsl #2]", "ldrh w0, [x1, x2, lsl #1]",
                    "ldrb w0, [x1, x2]", "ldrb w0, [x1, x3]", "ldr x0, [x1, w2, uxtw #3]", "ldr x0, [x1, w3, sxtw #3]",
                    "ldr x0, [x1, x3, sxtx #3]", "ldrsw x0, [x1, w3, sxtw #2]", "ldrsh x0, [x1, x3, lsl #1]"):
            g.add(ins.split()[0], pre + [ins], ["x0"])
        g.add("str_reg", ["adr x1, ls_scratch"] + g.li("x2", i) + g.li("x4", g.val()) +
              ["str x4, [x1, x2, lsl #3]", "ldr x0, [x1, x2, lsl #3]"], ["x0"])


def ls_pair(g):
    _ls_data(g)
    for _ in range(5):
        o = 8 * g.rng.randint(-8, 8)
        base = ["adr x1, ls_data", "add x1, x1, #256"]
        g.add("ldp_x", base + [f"ldp x0, x2, [x1, #{o}]"], ["x0", "x2"])
        g.add("ldp_w", base + [f"ldp w0, w2, [x1, #{o // 2}]"], ["x0", "x2"])
        g.add("ldpsw", base + [f"ldpsw x0, x2, [x1, #{o // 2}]"], ["x0", "x2"])
        g.add("ldp_pre", base + [f"ldp x0, x2, [x1, #{o}]!", "adr x3, ls_data", "sub x1, x1, x3"], ["x0", "x2", "x1"])
        g.add("ldp_post", base + [f"ldp x0, x2, [x1], #{o}", "adr x3, ls_data", "sub x1, x1, x3"], ["x0", "x2", "x1"])
        g.add("stp_ldp", ["adr x1, ls_scratch", "add x1, x1, #256"] + g.li("x4", g.val()) + g.li("x5", g.val()) +
              [f"stp x4, x5, [x1, #{o}]", f"ldp x0, x2, [x1, #{o}]"], ["x0", "x2"])
    g.add("stp_sp", g.li("x4", g.val()) + g.li("x5", g.val()) + ["stp x4, x5, [sp, #-16]!", "ldp x0, x2, [sp], #16"], ["x0", "x2"])


def ls_literal(g):
    for i in range(8):
        v = g.val()
        lab = f"lit_{i}"
        g.rodata += ["    .balign 8", f"{lab}:", f"    .quad {v:#018x}"]
        g.add("ldr_lit_x", [f"ldr x0, {lab}"], ["x0"])
        g.add("ldr_lit_w", [f"ldr w0, {lab}"], ["x0"])
        g.add("ldrsw_lit", [f"ldrsw x0, {lab}"], ["x0"])


def ls_excl(g):
    _ls_data(g, 16)
    for sz, r in (("", "x"), ("", "w"), ("h", "w"), ("b", "w")):
        g.add(f"ldxr{sz}_{r}", ["adr x1, ls_scratch"] + g.li("x2", g.val()) +
              [f"ldxr{sz} {r}3, [x1]", f"stxr{sz} w4, {r}2, [x1]", "ldr x0, [x1]", "mov x5, x4"], ["x0", "x5", "x3"])
        g.add(f"ldaxr{sz}_{r}", ["adr x1, ls_scratch", "add x1, x1, #64"] + g.li("x2", g.val()) +
              [f"ldaxr{sz} {r}3, [x1]", f"stlxr{sz} w4, {r}2, [x1]", "ldr x0, [x1]", "mov x5, x4"], ["x0", "x5", "x3"])
    g.add("clrex_fail", ["adr x1, ls_scratch", "add x1, x1, #128"] + g.li("x2", 0x1234) +
          ["ldxr x3, [x1]", "clrex", "stxr w4, x2, [x1]", "ldr x0, [x1]", "mov x5, x4"], ["x0", "x5"])
    for ins_ld, ins_st in (("ldar x0, [x1]", "stlr x2, [x1]"), ("ldarb w0, [x1]", "stlrb w2, [x1]"),
                           ("ldarh w0, [x1]", "stlrh w2, [x1]"), ("ldapr x0, [x1]", "stlr x2, [x1]")):
        g.add(ins_ld.split()[0], ["adr x1, ls_scratch", "add x1, x1, #192"] + g.li("x2", g.val()) + [ins_st, ins_ld], ["x0"])
    g.add("ldxp_stxp", ["adr x1, ls_scratch", "add x1, x1, #256"] + g.li("x2", g.val()) + g.li("x3", g.val()) +
          ["ldxp x4, x5, [x1]", "stxp w6, x2, x3, [x1]", "ldp x0, x7, [x1]", "mov x8, x6"], ["x0", "x7", "x8"])


def ls_atomic(g):
    g.data += ["at_data:", "    .zero 512"]
    off = 0
    for op in ("ldadd", "ldclr", "ldeor", "ldset", "ldsmax", "ldsmin", "ldumax", "ldumin", "swp"):
        for sfx in ("", "a", "l", "al"):
            for size, r in (("", "x"), ("", "w"), ("h", "w"), ("b", "w")):
                if g.rng.random() < 0.6:
                    continue
                init, operand = g.val(), g.val()
                g.add(f"{op}{sfx}{size}_{r}", ["adr x1, at_data", f"add x1, x1, #{off}"] + g.li("x2", init) + g.li("x3", operand) +
                      ["str x2, [x1]", f"{op}{sfx}{size} {r}3, {r}4, [x1]", "ldr x0, [x1]", "mov x5, x4"], ["x0", "x5"])
                off = (off + 8) % 512
    for match in (True, False):
        init, cmpv, newv = g.val(), g.val(), g.val()
        if match:
            cmpv = init
        for sfx in ("", "a", "al"):
            g.add(f"cas{sfx}_{'hit' if match else 'miss'}", ["adr x1, at_data", f"add x1, x1, #{off}"] + g.li("x2", init) +
                  g.li("x3", cmpv) + g.li("x4", newv) + ["str x2, [x1]", f"cas{sfx} x3, x4, [x1]", "ldr x0, [x1]", "mov x5, x3"],
                  ["x0", "x5"])
            off = (off + 8) % 512
    g.add("stadd", ["adr x1, at_data", "add x1, x1, #400"] + g.li("x2", 40) + g.li("x3", 2) + ["str x2, [x1]", "stadd x3, [x1]", "ldr x0, [x1]"], ["x0"])


MINI = {"mini_arith": mini_arith, "mini_logic": mini_logic, "mini_move": mini_move, "mini_mem": mini_mem,
        "mini_branch": mini_branch}
INT = {name: fn for name, fn in globals().items()
       if callable(fn) and name.startswith(("dp_", "br_", "ls_")) and not name.startswith("ls_data")}
INT.pop("_ls_data", None)
GROUPS = {"mini": MINI, "int": INT}
