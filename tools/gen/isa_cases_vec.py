"""Case templates for the fp, neon, sve2 and sve2-vla levels.

Same contract as isa_cases.py: cases only say which registers to record, and gen_isa.py takes the
expected values from QEMU. With the MMU off every access is Device memory, so every address is
aligned to the access size. x20, x21 and x28 belong to the generator.

A store entry may be a register name or ("label", nbytes): gen_isa copies that many bytes from the
label into the result slots. Vector registers are captured as raw lanes, predicates as bytes of
0 or 1 (mov z.b, p/z, #1), so the check stays a plain 64-bit compare.
"""
import isa_cases

F64 = [0x0000000000000000, 0x8000000000000000, 0x3ff0000000000000, 0xbff0000000000000,
       0x4000000000000000, 0x3fe0000000000000, 0x400921fb54442d18, 0x3ff8000000000000,
       0x7ff0000000000000, 0xfff0000000000000, 0x7ff8000000000000, 0x7ff0000000000001,
       0x0010000000000000, 0x0000000000000001, 0x7fefffffffffffff, 0xffefffffffffffff,
       0x3fb999999999999a, 0xc000000000000000, 0x4059000000000000, 0x7ff7ffffffffffff]
F32 = [0x00000000, 0x80000000, 0x3f800000, 0xbf800000, 0x40000000, 0x3f000000, 0x7f800000,
       0xff800000, 0x7fc00000, 0x7f7fffff, 0x00800000, 0x00000001, 0x40490fdb, 0xc0a00000]


def _pair(g, pool, bits):
    return g.rng.choice(pool), g.rng.choice(pool) if g.rng.random() < 0.7 else g.rng.getrandbits(bits)


def _d(g, reg, bits, tmp):
    return g.li(tmp, bits) + [f"fmov {reg}, {tmp}"]


def _s(g, reg, bits, tmp):
    # fmov only moves between s and w, never s and x
    return g.li(tmp, bits & 0xFFFFFFFF) + [f"fmov {reg}, w{tmp[1:]}"]


def _to_x(freg):
    return f"fmov {'w0' if freg.startswith('s') else 'x0'}, {freg}"


def _flags(lines, g):
    return lines + ["mrs x1, fpsr"] , ["x0", "x1"]


def _zd(zn, lanes):
    """Raw little-endian lanes of zN.d into x0.. (at most 8)."""
    lines, stores = [], []
    for i in range(lanes):
        lines += [f"dup z30.d, z{zn}.d[{i}]", f"fmov x{i}, d30"]
        stores.append(f"x{i}")
    return lines, stores


def _store_z(zn, vq):
    lanes = vq * 2
    if lanes <= 8:
        return _zd(zn, lanes)
    return [f"adr x2, vec_scratch", f"str z{zn}, [x2]"], [("vec_scratch", lanes * 8)]


def _scratch(g, size):
    if getattr(g, "_scratch", 0) >= size:
        return
    g.data += ["    .balign 256", "vec_scratch:", f"    .zero {size}"]
    g._scratch = size


def _pred(pn, vq):
    """Predicate as one 0/1 byte per lane, then captured like a vector."""
    lines = [f"mov z31.b, p{pn}/z, #1"]
    extra, stores = _store_z(31, vq)
    return lines + extra, stores


# ---------------------------------------------------------------- fp
def _fp_bin(op, kind):
    def fn(g):
        pool, width, load, dst = (F64, 64, _d, "d") if kind == "d" else (F32, 32, _s, "s")
        for _ in range(6):
            a, b = _pair(g, pool, width)
            lines = ["msr fpsr, xzr"] + load(g, f"{dst}0", a, "x2") + load(g, f"{dst}1", b, "x3")
            lines += [f"{op} {dst}2, {dst}0, {dst}1", _to_x(f"{dst}2")]
            body, stores = _flags(lines, g)
            g.add(f"{op}_{kind}", body, stores)
    return fn


def _fp_fma(op, kind):
    def fn(g):
        pool, width, load, dst = (F64, 64, _d, "d") if kind == "d" else (F32, 32, _s, "s")
        for _ in range(4):
            vals = [_pair(g, pool, width)[0] for _ in range(3)]
            lines = ["msr fpsr, xzr"]
            for i, v in enumerate(vals):
                lines += load(g, f"{dst}{i}", v, f"x{i + 2}")
            lines += [f"{op} {dst}3, {dst}0, {dst}1, {dst}2", _to_x(f"{dst}3")]
            body, stores = _flags(lines, g)
            g.add(f"{op}_{kind}", body, stores)
    return fn


def _fp_un(op, kind):
    def fn(g):
        pool, width, load, dst = (F64, 64, _d, "d") if kind == "d" else (F32, 32, _s, "s")
        for _ in range(5):
            a = g.rng.choice(pool)
            lines = ["msr fpsr, xzr"] + load(g, f"{dst}0", a, "x2") + [f"{op} {dst}1, {dst}0", _to_x(f"{dst}1")]
            body, stores = _flags(lines, g)
            g.add(f"{op}_{kind}", body, stores)
    return fn


def fp_cmp(g):
    for kind, pool, width, load, dst in (("d", F64, 64, _d, "d"), ("s", F32, 32, _s, "s")):
        for op in ("fcmp", "fcmpe"):
            for _ in range(4):
                a, b = _pair(g, pool, width)
                lines = load(g, f"{dst}0", a, "x2") + load(g, f"{dst}1", b, "x3") + [f"{op} {dst}0, {dst}1"] + g.nzcv()
                g.add(f"{op}_{kind}", lines, ["x19"])
            lines = load(g, f"{dst}0", g.rng.choice(pool), "x2") + [f"{op} {dst}0, #0.0"] + g.nzcv()
            g.add(f"{op}_{kind}_zero", lines, ["x19"])
        a, b = _pair(g, pool, width)
        lines = g.li("x4", 5) + g.li("x5", 9) + ["cmp x4, x5"]
        lines += load(g, f"{dst}0", a, "x2") + load(g, f"{dst}1", b, "x3")
        lines += [f"fccmp {dst}0, {dst}1, #0b0100, ne"] + g.nzcv()
        g.add(f"fccmp_{kind}", lines, ["x19"])
        lines = g.li("x4", 3) + ["cmp x4, x4"] + load(g, f"{dst}0", a, "x2") + load(g, f"{dst}1", b, "x3")
        lines += [f"fccmpe {dst}0, {dst}1, #0, eq"] + g.nzcv()
        g.add(f"fccmpe_{kind}", lines, ["x19"])
        lines = g.li("x4", 1) + g.li("x5", 2) + ["cmp x4, x5"]
        lines += load(g, f"{dst}0", a, "x2") + load(g, f"{dst}1", b, "x3")
        lines += [f"fcsel {dst}2, {dst}0, {dst}1, lt", _to_x(f"{dst}2")]
        g.add(f"fcsel_{kind}", lines, ["x0"])


def fp_cvt(g):
    for kind, pool, load, dst in (("d", F64, _d, "d"), ("s", F32, _s, "s")):
        for op in ("fcvtzs", "fcvtzu", "fcvtns", "fcvtnu", "fcvtas", "fcvtau", "fcvtms", "fcvtmu", "fcvtps", "fcvtpu"):
            a = g.rng.choice(pool)
            reg = "x0" if kind == "d" else "w0"
            lines = ["msr fpsr, xzr"] + load(g, f"{dst}0", a, "x2") + [f"{op} {reg}, {dst}0", "mrs x1, fpsr"]
            g.add(f"{op}_{kind}", lines, ["x0", "x1"])
        for op in ("scvtf", "ucvtf"):
            n = g.rng.choice([0, 1, 2, 7, 100, 0x7FFFFFFF, 0xFFFFFFFF])
            lines = g.li("x2", n) + [f"{op} {dst}0, x2", _to_x(f"{dst}0")]
            g.add(f"{op}_{kind}", lines, ["x0"])
    lines = _d(g, "d0", 0x400921fb54442d18, "x2") + ["fcvt s0, d0", "fmov w0, s0"]
    g.add("fcvt_ds", lines, ["x0"])
    lines = _s(g, "s0", 0x40490fdb, "x2") + ["fcvt d0, s0", "fmov x0, d0"]
    g.add("fcvt_sd", lines, ["x0"])


def fp_round(g):
    for op in ("frintn", "frintp", "frintm", "frintz", "frinta", "frintx", "frinti"):
        for kind, pool, load, dst in (("d", F64, _d, "d"), ("s", F32, _s, "s")):
            a = g.rng.choice(pool)
            lines = ["msr fpsr, xzr"] + load(g, f"{dst}0", a, "x2") + [f"{op} {dst}1, {dst}0", _to_x(f"{dst}1"), "mrs x1, fpsr"]
            g.add(f"{op}_{kind}", lines, ["x0", "x1"])


def fp_mem(g):
    g.data += ["    .balign 32", "fp_pool:"] + [f"    .quad {v:#018x}" for v in F64[:8]]
    g.data += ["    .balign 32", "fp_scratch:", "    .zero 64"]
    for i in range(4):
        g.add("ldr_d", ["adr x1, fp_pool", f"ldr d0, [x1, #{8 * i}]", "fmov x0, d0"], ["x0"])
        g.add("ldr_s", ["adr x1, fp_pool", f"ldr s0, [x1, #{4 * i}]", "fmov w0, s0"], ["x0"])
    g.add("ldp_d", ["adr x1, fp_pool", "ldp d0, d1, [x1, #16]", "fmov x0, d0", "fmov x1, d1"], ["x0", "x1"])
    g.add("ldp_q", ["adr x1, fp_pool", "ldp q0, q1, [x1]", "mov x0, v0.d[0]", "mov x1, v0.d[1]",
                    "mov x2, v1.d[0]", "mov x3, v1.d[1]"], ["x0", "x1", "x2", "x3"])
    lines = _d(g, "d0", 0x400921fb54442d18, "x2") + _d(g, "d1", 0xbff0000000000000, "x3")
    lines += ["adr x1, fp_scratch", "stp d0, d1, [x1]", "ldp d2, d3, [x1]", "fmov x0, d2", "fmov x1, d3"]
    g.add("stp_d", lines, ["x0", "x1"])
    lines = _d(g, "d0", 0x3ff0000000000000, "x2") + ["adr x1, fp_scratch", "str d0, [x1, #24]", "ldr d1, [x1, #24]", "fmov x0, d1"]
    g.add("str_d", lines, ["x0"])
    lines = ["adr x1, fp_pool", "ldr q0, [x1, xzr]", "mov x0, v0.d[0]", "mov x1, v0.d[1]"]
    g.add("ldr_q_base", lines, ["x0", "x1"])


def fp_fmov(g):
    for imm in ("1.0", "-1.0", "0.5", "2.0", "-0.125", "31.0"):
        g.add("fmov_imm_d", [f"fmov d0, #{imm}", "fmov x0, d0"], ["x0"])
        g.add("fmov_imm_s", [f"fmov s0, #{imm}", "fmov w0, s0"], ["x0"])
    for v in (0, 1, 0x3FF0000000000000, 0x7FF8000000000000, 0x8000000000000001):
        g.add("fmov_x", _d(g, "d0", v, "x2") + ["fmov x0, d0"], ["x0"])
    g.add("fmov_reg", _d(g, "d1", 0x4000000000000000, "x2") + ["fmov d0, d1", "fmov x0, d0"], ["x0"])
    g.add("fmov_top", g.li("x2", 0x1122334455667788) + ["fmov v0.d[1], x2", "mov x0, v0.d[1]"], ["x0"])


def fp_status(g):
    one = _d(g, "d0", 0x3FF0000000000000, "x2")
    zero = _d(g, "d1", 0, "x3")
    nan = _d(g, "d2", 0x7FF8000000000000, "x4")
    big = _d(g, "d3", 0x7FEFFFFFFFFFFFFF, "x5")
    g.add("div0", ["msr fpsr, xzr"] + one + zero + ["fdiv d4, d0, d1", "fmov x0, d4", "mrs x1, fpsr"], ["x0", "x1"])
    g.add("invalid", ["msr fpsr, xzr"] + zero + ["fdiv d4, d1, d1", "fmov x0, d4", "mrs x1, fpsr"], ["x0", "x1"])
    g.add("overflow", ["msr fpsr, xzr"] + big + ["fmul d4, d3, d3", "fmov x0, d4", "mrs x1, fpsr"], ["x0", "x1"])
    g.add("nan_prop", nan + zero + ["fadd d4, d2, d1", "fmov x0, d4"], ["x0"])
    # RMode: 0 nearest, 1 +inf, 2 -inf, 3 toward zero. 1.5 rounds differently in each.
    half = _d(g, "d0", 0x3FF8000000000000, "x2")
    for mode, name in ((0, "rne"), (1, "rp"), (2, "rm"), (3, "rz")):
        bits = mode << 22
        lines = g.li("x6", bits) + ["msr fpcr, x6", "msr fpsr, xzr"] + half
        lines += ["fcvtzs x0, d0", "mrs x1, fpsr", "msr fpcr, xzr"]
        g.add(f"rmode_{name}", lines, ["x0", "x1"])
    lines = g.li("x6", 1 << 24) + ["msr fpcr, x6"] + _d(g, "d0", 1, "x2") + ["fadd d1, d0, d0", "fmov x0, d1", "msr fpcr, xzr"]
    g.add("fz_flush", lines, ["x0"])
    lines = ["mrs x0, fpcr", "msr fpcr, xzr", "mrs x1, fpcr"]
    g.add("fpcr_rw", lines, ["x0", "x1"])


# ---------------------------------------------------------------- neon
def _vload(g, vn, lo, hi):
    return g.li("x2", lo) + g.li("x3", hi) + [f"mov {vn}.d[0], x2", f"mov {vn}.d[1], x3"]


def _vstore(vn, base=0):
    return [f"mov x{base}, {vn}.d[0]", f"mov x{base + 1}, {vn}.d[1]"], [f"x{base}", f"x{base + 1}"]


def _vrand(g):
    return g.rng.getrandbits(64), g.rng.getrandbits(64)


def neon_int(g):
    for arr, op in (("16b", "add"), ("4s", "sub"), ("8h", "mul"), ("4s", "mla"), ("8b", "smax"),
                    ("16b", "umin"), ("8h", "addp"), ("4s", "cmeq"), ("8h", "cmgt"), ("4s", "cmhi"),
                    ("16b", "cmtst"), ("2d", "add"), ("4s", "sshl"), ("8h", "ushl")):
        a, b = _vrand(g), _vrand(g)
        lines = _vload(g, "v0", *a) + _vload(g, "v1", *b) + [f"{op} v2.{arr}, v0.{arr}, v1.{arr}"]
        if op == "mla":
            lines = _vload(g, "v2", 1, 2) + lines
        extra, stores = _vstore("v2")
        g.add(op + "_" + arr, lines + extra, stores)
    for op in ("and", "orr", "eor", "bic", "orn", "bsl", "bit", "bif"):
        a, b, c = _vrand(g), _vrand(g), _vrand(g)
        lines = _vload(g, "v0", *a) + _vload(g, "v1", *b) + _vload(g, "v2", *c)
        lines += [f"{op} v2.16b, v0.16b, v1.16b"]
        extra, stores = _vstore("v2")
        g.add(op, lines + extra, stores)
    a = _vrand(g)
    for op, arr in (("abs", "4s"), ("neg", "8h"), ("clz", "4s"), ("cnt", "16b"), ("rbit", "8b"),
                    ("rev16", "16b"), ("rev32", "8h"), ("rev64", "4s"), ("not", "16b")):
        lines = _vload(g, "v0", *a) + [f"{op} v1.{arr}, v0.{arr}"]
        extra, stores = _vstore("v1")
        g.add(op, lines + extra, stores)
    lines = _vload(g, "v0", *a) + ["cmeq v1.4s, v0.4s, #0"]
    extra, stores = _vstore("v1")
    g.add("cmeq_zero", lines + extra, stores)
    for op, arr, imm in (("shl", "4s", 5), ("sshr", "2d", 3), ("ushr", "8h", 4), ("srshr", "16b", 1), ("urshr", "4s", 7)):
        lines = _vload(g, "v0", *a) + [f"{op} v1.{arr}, v0.{arr}, #{imm}"]
        extra, stores = _vstore("v1")
        g.add(op, lines + extra, stores)
    lines = _vload(g, "v0", 0x0102030405060708, 0x1112131415161718) + ["movi v1.16b, #0x7f", "and v2.16b, v0.16b, v1.16b"]
    extra, stores = _vstore("v2")
    g.add("movi_and", lines + extra, stores)


def neon_widen(g):
    a, b = _vrand(g), _vrand(g)
    ops = [("saddl", "v2.8h, v0.8b, v1.8b"), ("uaddl2", "v2.4s, v0.8h, v1.8h"), ("ssubl", "v2.2d, v0.2s, v1.2s"),
           ("usubl2", "v2.8h, v0.16b, v1.16b"), ("smull", "v2.4s, v0.4h, v1.4h"), ("umull2", "v2.2d, v0.4s, v1.4s"),
           ("smlal", "v2.8h, v0.8b, v1.8b"), ("umlal2", "v2.4s, v0.8h, v1.8h"), ("saddw", "v2.8h, v2.8h, v0.8b"),
           ("uaddw2", "v2.2d, v2.2d, v0.4s"), ("sshll", "v2.2d, v0.2s, #4"), ("ushll2", "v2.4s, v0.8h, #2"),
           ("sxtl", "v2.8h, v0.8b"), ("uxtl2", "v2.4s, v0.8h"), ("shrn", "v2.8b, v0.8h, #4"),
           ("xtn", "v2.4h, v0.4s"), ("sdot", "v2.4s, v0.16b, v1.16b"), ("udot", "v2.2s, v0.8b, v1.8b")]
    for name, shape in ops:
        lines = _vload(g, "v0", *a) + _vload(g, "v1", *b) + _vload(g, "v2", 0, 0) + [f"{name} {shape}"]
        extra, stores = _vstore("v2")
        g.add(name, lines + extra, stores)


def neon_sat(g):
    a = (0x7F7F7F7F7F7F7F7F, 0x8080808080808080)
    b = (0x0202020202020202, 0x0101010101010101)
    for op, arr in (("sqadd", "16b"), ("uqadd", "16b"), ("sqsub", "8h"), ("uqsub", "4s"),
                    ("sqadd", "4s"), ("uqadd", "2d"), ("sqsub", "8b"), ("uqsub", "8h")):
        lines = ["msr fpsr, xzr"] + _vload(g, "v0", *a) + _vload(g, "v1", *b) + [f"{op} v2.{arr}, v0.{arr}, v1.{arr}", "mrs x4, fpsr"]
        extra, stores = _vstore("v2")
        g.add(op + "_" + arr, lines + extra, stores + ["x4"])
    lines = _vload(g, "v0", 0x01007FFF00018000, 0x7FFFFFFF80000000)
    for name, shape in (("sqxtn", "v1.4h, v0.4s"), ("uqxtn", "v1.2s, v0.2d"), ("sqxtun", "v1.8b, v0.8h"),
                        ("sqxtn2", "v1.8h, v0.4s")):
        body = ["msr fpsr, xzr"] + lines + _vload(g, "v1", 0, 0) + [f"{name} {shape}", "mrs x4, fpsr"]
        extra, stores = _vstore("v1")
        g.add(name, body + extra, stores + ["x4"])


def neon_perm(g):
    a, b = (0x0001020304050607, 0x08090A0B0C0D0E0F), (0x1011121314151617, 0x18191A1B1C1D1E1F)
    base = _vload(g, "v0", *a) + _vload(g, "v1", *b)
    for op, arr in (("zip1", "16b"), ("zip2", "8h"), ("uzp1", "4s"), ("uzp2", "2d"), ("trn1", "8h"), ("trn2", "16b")):
        lines = base + [f"{op} v2.{arr}, v0.{arr}, v1.{arr}"]
        extra, stores = _vstore("v2")
        g.add(op, lines + extra, stores)
    for n in (1, 5, 15):
        lines = base + [f"ext v2.16b, v0.16b, v1.16b, #{n}"]
        extra, stores = _vstore("v2")
        g.add(f"ext_{n}", lines + extra, stores)
    lines = base + ["tbl v2.16b, { v0.16b, v1.16b }, v0.16b"]
    extra, stores = _vstore("v2")
    g.add("tbl", lines + extra, stores)
    lines = base + _vload(g, "v2", 0x1111111111111111, 0) + ["tbx v2.16b, { v0.16b }, v1.16b"]
    extra, stores = _vstore("v2")
    g.add("tbx", lines + extra, stores)


def neon_reduce(g):
    a = _vrand(g)
    ops = [("addv", "b0", "16b"), ("addv", "s0", "4s"), ("smaxv", "h0", "8h"), ("sminv", "s0", "4s"),
           ("umaxv", "b0", "16b"), ("uminv", "h0", "4h"), ("saddlv", "d0", "4s"), ("uaddlv", "s0", "8h")]
    for op, dst, arr in ops:
        lines = _vload(g, "v1", *a) + [f"{op} {dst}, v1.{arr}"]
        if dst.startswith("d"):
            lines += ["fmov x0, d0"]
        elif dst.startswith("s"):
            lines += ["fmov w0, s0"]
        else:
            lines += ["umov w0, v0.b[0]"]
        g.add(op + "_" + arr, lines, ["x0"])


def neon_ldst(g):
    g.data += ["    .balign 64", "neon_pool:"]
    for i in range(16):
        g.data.append(f"    .quad {0x1000 + i:#x}")
    g.data += ["    .balign 64", "neon_scratch:", "    .zero 128"]
    g.add("ld1_16b", ["adr x1, neon_pool", "ld1 { v0.16b }, [x1]", "mov x0, v0.d[0]", "mov x1, v0.d[1]"], ["x0", "x1"])
    lines = ["adr x1, neon_pool", "ld1 { v0.4s, v1.4s }, [x1]", "add x2, x0, x1"]
    # x0 and x1 get overwritten by mov below; compute nothing from them. Just capture both registers.
    lines = ["adr x1, neon_pool", "ld1 { v0.2d, v1.2d }, [x1]", "mov x0, v0.d[0]", "mov x2, v1.d[0]", "mov x3, v1.d[1]"]
    g.add("ld1_two", lines, ["x0", "x2", "x3"])
    lines = ["adr x1, neon_pool", "ld2 { v0.2d, v1.2d }, [x1]", "mov x0, v0.d[0]", "mov x2, v1.d[0]"]
    g.add("ld2", lines, ["x0", "x2"])
    lines = ["adr x1, neon_pool", "ld4 { v0.2d, v1.2d, v2.2d, v3.2d }, [x1]", "mov x0, v0.d[0]", "mov x2, v3.d[0]"]
    g.add("ld4", lines, ["x0", "x2"])
    lines = ["adr x1, neon_pool", "ld1r { v0.4s }, [x1]", "mov x0, v0.d[0]", "mov x2, v0.d[1]"]
    g.add("ld1r", lines, ["x0", "x2"])
    lines = _vload(g, "v0", 0x1112131415161718, 0x2122232425262728)
    lines += ["adr x1, neon_scratch", "st1 { v0.2d }, [x1]", "ldr x0, [x1]", "ldr x2, [x1, #8]"]
    g.add("st1", lines, ["x0", "x2"])
    lines = _vload(g, "v0", 1, 2) + _vload(g, "v1", 3, 4)
    lines += ["adr x1, neon_scratch", "st2 { v0.2d, v1.2d }, [x1]", "ldr x0, [x1]", "ldr x2, [x1, #8]", "ldr x3, [x1, #16]"]
    g.add("st2", lines, ["x0", "x2", "x3"])
    lines = ["adr x1, neon_pool", "ld1 { v0.2d }, [x1], #16", "mov x0, v0.d[0]", "sub x2, x1, x1"]
    # x1 changed; record the pointer delta against the label instead.
    lines = ["adr x2, neon_pool", "mov x3, x2", "ld1 { v0.2d }, [x2], #16", "sub x0, x2, x3", "mov x2, v0.d[0]"]
    g.add("ld1_post", lines, ["x0", "x2"])
    lines = ["adr x1, neon_pool", "ldr q0, [x1, #16]", "ldp q1, q2, [x1, #32]", "mov x0, v0.d[0]", "mov x2, v1.d[1]", "mov x3, v2.d[0]"]
    g.add("ldr_ldp_q", lines, ["x0", "x2", "x3"])


def neon_dup(g):
    lines = g.li("w2", 0x12345678) + ["dup v0.4s, w2"]
    extra, stores = _vstore("v0")
    g.add("dup_s", lines + extra, stores)
    lines = g.li("x2", 0x0A0B0C0D0E0F1011) + ["mov v0.d[0], x2", "dup v1.16b, v0.b[1]"]
    extra, stores = _vstore("v1")
    g.add("dup_elem", lines + extra, stores)
    lines = _vload(g, "v0", 0x1122334455667788, 0x99AABBCCDDEEFF00)
    lines += ["umov w0, v0.h[1]", "smov x1, v0.b[15]", "mov x2, v0.d[1]", "ins v0.s[1], w0"]
    extra, stores = _vstore("v0", 3)
    g.add("umov_ins", lines + extra, ["x0", "x1", "x2"] + stores)
    lines = ["movi v0.4s, #0x42, lsl #8", "mvni v1.8h, #0x10", "mov v2.16b, v0.16b"]
    e0, s0 = _vstore("v0")
    e1, s1 = _vstore("v1", 2)
    e2, s2 = _vstore("v2", 4)
    g.add("movi_mvni", lines + e0 + e1 + e2, s0 + s1 + s2)


def neon_fp(g):
    for arr, op in (("4s", "fadd"), ("2d", "fsub"), ("4s", "fmul"), ("2d", "fdiv"), ("4s", "fmax"),
                    ("2d", "fmin"), ("4s", "fmaxnm"), ("2d", "fabs"), ("4s", "fneg"), ("2d", "fsqrt")):
        a, b = _vrand(g), _vrand(g)
        lines = ["msr fpsr, xzr"] + _vload(g, "v0", *a) + _vload(g, "v1", *b) + [f"{op} v2.{arr}, v0.{arr}, v1.{arr}", "mrs x4, fpsr"]
        if op in ("fabs", "fneg", "fsqrt"):
            lines = ["msr fpsr, xzr"] + _vload(g, "v0", *a) + [f"{op} v2.{arr}, v0.{arr}", "mrs x4, fpsr"]
        extra, stores = _vstore("v2")
        g.add(op + "_" + arr, lines + extra, stores + ["x4"])
    a = (0x3F80000040000000, 0xBF8000003FC00000)
    lines = _vload(g, "v0", *a) + ["fcmeq v1.4s, v0.4s, #0", "faddp v2.4s, v0.4s, v0.4s", "fmaxv s3, v0.4s"]
    e1, s1 = _vstore("v1")
    e2, s2 = _vstore("v2", 2)
    g.add("fcmp_reduce", lines + e1 + e2 + ["fmov w6, s3"], s1 + s2 + ["x6"])
    lines = _vload(g, "v0", *a) + ["fcvtzs v1.4s, v0.4s", "scvtf v2.4s, v1.4s", "frintp v3.4s, v0.4s"]
    e1, s1 = _vstore("v1")
    e2, s2 = _vstore("v2", 2)
    e3, s3 = _vstore("v3", 4)
    g.add("cvt_round", lines + e1 + e2 + e3, s1 + s2 + s3)
    lines = _vload(g, "v0", 0x3FF0000000000000, 0x4000000000000000) + ["fcvtn v1.2s, v0.2d", "mov x0, v1.d[0]"]
    g.add("fcvtn", lines, ["x0"])


# ---------------------------------------------------------------- sve (VL = 256)
SVE_VQ = 2


def _sve(g):
    g.vq = SVE_VQ
    _scratch(g, 256)


def _splat(g, zn, bits, tmp="x4"):
    return g.li(tmp, bits) + [f"dup z{zn}.d, {tmp}"]


def sve_pred(g):
    _sve(g)
    for form in ("ptrue p0.b", "ptrue p0.h", "ptrue p0.s", "ptrue p0.d", "ptrue p0.s, vl4",
                 "ptrue p0.b, mul3", "ptrues p0.d", "pfalse p0.b"):
        extra, stores = _pred(0, SVE_VQ)
        g.add(form.split()[0] + "_" + form.split(".")[1].split(",")[0], [form] + extra, stores)
    lines = ["ptrue p1.b", "ptrue p2.s", "and p0.b, p1/z, p1.b, p2.b"]
    extra, stores = _pred(0, SVE_VQ)
    g.add("and", lines + extra, stores)
    lines = ["ptrue p1.b", "ptrue p2.h, vl2", "eor p0.b, p1/z, p1.b, p2.b", "not p3.b, p1/z, p0.b"]
    extra, stores = _pred(3, SVE_VQ)
    g.add("eor_not", lines + extra, stores)
    lines = ["ptrue p0.b", "ptrue p1.s", "cntp x0, p0, p1.s", "ptest p0, p1.b"] + g.nzcv()
    g.add("cntp_ptest", lines, ["x0", "x19"])
    lines = ["ptrue p0.b", "index z0.b, #0, #1", "cmpeq p1.b, p0/z, z0.b, #0", "brka p2.b, p0/z, p1.b"]
    extra, stores = _pred(2, SVE_VQ)
    g.add("brka", lines + extra, stores)


def sve_while(g):
    _sve(g)
    for op in ("whilelt", "whilelo", "whilele", "whilels", "whilege", "whilegt", "whilehi", "whilehs"):
        lines = g.li("x4", 2) + g.li("x5", 6) + [f"{op} p0.s, x4, x5"] + g.nzcv()
        extra, stores = _pred(0, SVE_VQ)
        g.add(op, lines + extra, ["x19"] + stores)
    lines = ["adr x4, vec_scratch", "add x5, x4, #32", "whilerw p0.d, x4, x5", "whilewr p1.b, x4, x5",
             "ptrue p2.b", "cntp x7, p2, p1.b"]
    e0, s0 = _pred(0, SVE_VQ)
    g.add("whilerw", lines + e0, ["x7"] + s0)


def sve_count(g):
    _sve(g)
    g.add("cnt", ["cntb x0", "cnth x1", "cntw x2", "cntd x3", "rdvl x4, #1", "rdvl x5, #-1"],
          ["x0", "x1", "x2", "x3", "x4", "x5"])
    lines = g.li("x0", 10) + ["incb x0", "decw x0, vl4", "addvl x1, x0, #2", "addpl x2, x1, #-1"]
    g.add("inc_addvl", lines, ["x0", "x1", "x2"])
    lines = ["ptrue p0.s", "index z0.s, #1, #1", "movz x0, #0", "incp x0, p0.s", "movz x6, #0", "dup z1.d, x6",
             "incd z1.d", "ptrue p1.d"]
    extra, stores = _zd(1, SVE_VQ * 2)
    g.add("incp_incd", lines + extra, ["x0"] + stores)


def sve_int(g):
    _sve(g)
    base = _splat(g, 0, 0x10) + _splat(g, 1, 0x3, "x5")
    for op in ("add", "sub", "mul"):
        lines = ["ptrue p0.d"] + base + [f"{op} z2.d, z0.d, z1.d"]
        extra, stores = _zd(2, 4)
        g.add(op, lines + extra, stores)
    lines = ["ptrue p0.d"] + base + ["add z0.d, p0/m, z0.d, z1.d"]
    extra, stores = _zd(0, 4)
    g.add("add_pred", lines + extra, stores)
    lines = ["ptrue p0.b", "index z0.b, #0, #1", "ptrue p1.s, vl2", "and z0.b, p1/m, z0.b, z0.b"]
    extra, stores = _zd(0, 4)
    g.add("and_merge", lines + extra, stores)
    for op in ("smax", "smin", "umax", "umin", "abs", "neg", "lsl", "lsr", "asr"):
        if op in ("lsl", "lsr", "asr"):
            insn = f"{op} z2.d, z0.d, #3"
        elif op in ("abs", "neg"):
            insn = f"{op} z2.d, p0/m, z0.d"
        else:
            insn = f"{op} z2.d, p0/m, z2.d, z1.d"
        lines = ["ptrue p0.d"] + _splat(g, 0, 0xFFFFFFFFFFFFFFFB) + _splat(g, 1, 5, "x5") + _splat(g, 2, 1, "x6")
        lines += [insn]
        extra, stores = _zd(2, 4)
        g.add(op, lines + extra, stores)
    lines = ["ptrue p0.d"] + _splat(g, 0, 20) + _splat(g, 1, 6, "x5") + ["sdiv z0.d, p0/m, z0.d, z1.d", "udiv z1.d, p0/m, z1.d, z0.d"]
    extra, stores = _zd(0, 4)
    g.add("div", lines + extra, stores)
    lines = ["ptrue p0.s", "index z0.s, #1, #2", "index z1.s, #3, #-1", "cmpeq p1.s, p0/z, z0.s, z1.s",
             "cmpgt p2.s, p0/z, z0.s, #4", "cmplo p3.b, p0/z, z0.b, #10"]
    e1, s1 = _pred(1, SVE_VQ)
    g.add("cmp", lines + e1 + ["ptrue p7.b", "cntp x0, p7, p2.s", "cntp x1, p7, p3.b"], s1 + ["x0", "x1"])
    lines = ["ptrue p0.d"] + _splat(g, 0, 7) + _splat(g, 1, 9, "x5") + ["sel z2.d, p0, z0.d, z1.d"]
    extra, stores = _zd(2, 4)
    g.add("sel", lines + extra, stores)
    lines = ["ptrue p0.s"] + ["index z1.s, #5, #1", "movprfx z0, z1", "add z0.s, p0/m, z0.s, z1.s"]
    extra, stores = _zd(0, 4)
    g.add("movprfx", lines + extra, stores)
    lines = g.li("x4", 0x2222) + ["dup z0.d, x4", "index z1.d, #4, #-2", "mov z2.d, z0.d"]
    extra, stores = _zd(1, 4)
    e2, s2 = _zd(2, 4)
    # second dump reuses x0.., so combine by dumping z1 only and one lane of z2
    g.add("dup_index", lines + extra + ["dup z30.d, z2.d[0]", "fmov x6, d30"], stores + ["x6"])


def sve_reduce(g):
    _sve(g)
    lines = ["ptrue p0.d", "index z0.d, #1, #2", "uaddv d0, p0, z0.d", "smaxv d1, p0, z0.d",
             "uminv d2, p0, z0.d", "eorv d3, p0, z0.d", "fmov x0, d0", "fmov x1, d1", "fmov x2, d2", "fmov x3, d3"]
    g.add("across", lines, ["x0", "x1", "x2", "x3"])
    lines = ["ptrue p0.b", "index z0.b, #0, #1", "andv b0, p0, z0.b", "orv b1, p0, z0.b", "umov w0, v0.b[0]", "umov w1, v1.b[0]"]
    g.add("andv_orv", lines, ["x0", "x1"])


def sve_perm(g):
    _sve(g)
    base = ["index z0.d, #1, #1", "index z1.d, #10, #1"]
    for op in ("zip1", "zip2", "uzp1", "uzp2", "trn1", "trn2"):
        lines = base + [f"{op} z2.d, z0.d, z1.d"]
        extra, stores = _zd(2, 4)
        g.add(op, lines + extra, stores)
    lines = ["index z0.b, #0, #1", "rev z1.b, z0.b", "rev z2.d, z0.d"]
    extra, stores = _zd(1, 4)
    g.add("rev", lines + extra, stores)
    lines = ["ptrue p0.d", "index z0.d, #1, #1", "index z1.d, #9, #-1", "ptrue p1.d, vl2", "compact z2.d, p1, z0.d",
             "splice z0.d, p1, z0.d, z1.d"]
    extra, stores = _zd(2, 4)
    g.add("compact_splice", lines + extra + ["dup z30.d, z0.d[0]", "fmov x6, d30"], stores + ["x6"])
    lines = ["index z0.s, #0, #1", "sunpklo z1.d, z0.s", "uunpkhi z2.d, z0.s"]
    extra, stores = _zd(1, 4)
    g.add("unpk", lines + extra, stores)
    lines = ["ptrue p0.d", "index z0.d, #1, #1", "insr z0.d, x4"] + g.li("x4", 0x55)
    # insr reads x4 after it is set; swap order
    lines = ["ptrue p0.d"] + g.li("x4", 0x55) + ["index z0.d, #1, #1", "insr z0.d, x4", "lasta x10, p0, z0.d", "lastb x11, p0, z0.d"]
    extra, stores = _zd(0, 4)
    g.add("insr_last", lines + extra, ["x10", "x11"] + stores)


def sve_ldst(g):
    _sve(g)
    g.data += ["    .balign 64", "sve_pool:"] + [f"    .quad {0xA000 + i:#x}" for i in range(16)]
    lines = ["ptrue p0.d", "adr x4, sve_pool", "ld1d { z0.d }, p0/z, [x4]"]
    extra, stores = _zd(0, 4)
    g.add("ld1d", lines + extra, stores)
    lines = ["ptrue p0.b", "adr x4, sve_pool", "ld1b { z0.b }, p0/z, [x4]", "ld1rb { z1.b }, p0/z, [x4, #3]"]
    extra, stores = _zd(1, 4)
    g.add("ld1b_rep", lines + extra, stores)
    lines = ["ptrue p0.d", "index z1.d, #0, #1", "adr x4, sve_pool", "ld1d { z0.d }, p0/z, [x4, z1.d, lsl #3]"]
    extra, stores = _zd(0, 4)
    g.add("gather", lines + extra, stores)
    lines = ["ptrue p0.d"] + _splat(g, 0, 0x1234) + ["adr x4, vec_scratch", "st1d { z0.d }, p0, [x4]", "ld1d { z1.d }, p0/z, [x4]"]
    extra, stores = _zd(1, 4)
    g.add("st1d", lines + extra, stores)
    lines = ["ptrue p0.d", "adr x4, sve_pool", "ld1d { z0.d }, p0/z, [x4, #1, mul vl]"]
    extra, stores = _zd(0, 4)
    g.add("ld1d_vl", lines + extra, stores)
    lines = ["ptrue p0.s", "adr x4, sve_pool", "ld2w { z0.s, z1.s }, p0/z, [x4]"]
    extra, stores = _zd(0, 4)
    g.add("ld2w", lines + extra, stores)
    lines = ["ptrue p0.d"] + _splat(g, 2, 0x77) + ["adr x4, vec_scratch", "str z2, [x4]", "ldr z3, [x4]"]
    extra, stores = _zd(3, 4)
    g.add("str_z", lines + extra, stores)


def sve_ffr(g):
    _sve(g)
    lines = ["setffr", "rdffr p0.b"]
    extra, stores = _pred(0, SVE_VQ)
    g.add("set_rd", lines + extra, stores)
    # A fault on the first active element is a real exception. Put element 0 in the last
    # mapped doubleword of RAM (128M at 0x40000000) so only the later lanes fault into FFR.
    lines = ["setffr", "ptrue p0.d"] + g.li("x4", 0x47FFFFF8) + ["ldff1d { z0.d }, p0/z, [x4]", "rdffr p1.b"]
    extra, stores = _pred(1, SVE_VQ)
    g.add("ldff1_span", lines + extra, stores)
    lines = ["ptrue p0.d", "adr x4, vec_scratch", "setffr", "ldff1d { z0.d }, p0/z, [x4]", "rdffr p1.b"]
    extra, stores = _zd(0, 4)
    e2, s2 = _pred(1, SVE_VQ)
    g.add("ldff1_ok", lines + extra + e2, stores + s2)
    lines = ["ptrue p2.b", "wrffr p2.b", "rdffr p0.b"]
    extra, stores = _pred(0, SVE_VQ)
    g.add("wrffr", lines + extra, stores)


def sve2_int(g):
    _sve(g)
    base = ["index z0.b, #1, #3", "index z1.b, #5, #-1"]
    for op, shape in (("saddlb", "z2.h, z0.b, z1.b"), ("saddlt", "z2.h, z0.b, z1.b"),
                      ("uaddlb", "z2.s, z0.h, z1.h"), ("smullb", "z2.s, z0.h, z1.h"),
                      ("smullt", "z2.d, z0.s, z1.s"), ("umullb", "z2.h, z0.b, z1.b"),
                      ("sqxtnb", "z2.b, z0.h"), ("uqxtnb", "z2.h, z0.s"), ("shrnb", "z2.b, z0.h, #4")):
        lines = base + [f"{op} {shape}"]
        extra, stores = _zd(2, 4)
        g.add(op, lines + extra, stores)
    lines = ["ptrue p0.b"] + base + ["sqadd z0.b, p0/m, z0.b, z1.b", "uqadd z1.b, p0/m, z1.b, z0.b"]
    extra, stores = _zd(0, 4)
    g.add("qadd", lines + extra, stores)
    lines = ["index z0.s, #1, #1", "index z1.s, #2, #2", "sqdmulh z2.s, z0.s, z1.s", "sqrdmulh z3.s, z0.s, z1.s"]
    extra, stores = _zd(2, 4)
    g.add("qdmulh", lines + extra, stores)
    lines = _splat(g, 0, 0x1122334455667788) + _splat(g, 1, 0x0F0F0F0F0F0F0F0F, "x5") + _splat(g, 2, 0xFF00FF00FF00FF00, "x6")
    lines += ["eor3 z0.d, z0.d, z1.d, z2.d", "bcax z1.d, z1.d, z2.d, z0.d", "bsl z2.d, z2.d, z0.d, z1.d"]
    extra, stores = _zd(0, 4)
    g.add("logic3", lines + extra, stores)
    lines = ["ptrue p0.b", "index z0.b, #0, #1", "index z1.b, #0, #2", "match p1.b, p0/z, z0.b, z1.b", "histcnt z2.s, p0/z, z0.s, z1.s"]
    extra, stores = _pred(1, SVE_VQ)
    g.add("match_hist", lines + extra, stores)
    lines = ["index z0.b, #1, #1", "index z1.b, #2, #3", "saba z0.b, z0.b, z1.b", "cadd z1.h, z1.h, z0.h, #90"]
    extra, stores = _zd(0, 4)
    g.add("saba_cadd", lines + extra, stores)


def sve_fp(g):
    _sve(g)
    a = _splat(g, 0, 0x3FF0000000000000)      # 1.0
    b = _splat(g, 1, 0x4000000000000000, "x5")  # 2.0
    for op in ("fadd", "fsub", "fmul"):
        lines = ["msr fpsr, xzr", "ptrue p0.d"] + a + b + [f"{op} z2.d, z0.d, z1.d"]
        extra, stores = _zd(2, 4)
        g.add(op, lines + extra, stores)
    for op in ("fdiv", "fmax", "fmin"):
        # these forms are predicated and destructive
        lines = ["msr fpsr, xzr", "ptrue p0.d"] + a + b + [f"{op} z0.d, p0/m, z0.d, z1.d"]
        extra, stores = _zd(0, 4)
        g.add(op, lines + extra, stores)
    lines = ["msr fpsr, xzr", "ptrue p0.d"] + a + b + ["fadd z0.d, p0/m, z0.d, z1.d", "fabs z1.d, p0/m, z1.d", "fsqrt z3.d, p0/m, z1.d"]
    extra, stores = _zd(3, 4)
    g.add("pred_abs_sqrt", lines + extra, stores)
    lines = ["ptrue p0.d"] + a + b + ["fcmeq p1.d, p0/z, z0.d, z1.d", "fcmgt p2.d, p0/z, z1.d, z0.d"]
    extra, stores = _pred(1, SVE_VQ)
    g.add("fcmp", lines + extra + ["ptrue p7.b", "cntp x0, p7, p2.d"], stores + ["x0"])
    lines = ["ptrue p0.d", "index z0.d, #1, #1", "scvtf z1.d, p0/m, z0.d", "fcvtzs z2.d, p0/m, z1.d"]
    extra, stores = _zd(1, 4)
    g.add("cvt", lines + extra, stores)
    lines = ["ptrue p0.d", "index z0.d, #1, #1", "faddv d0, p0, z0.d", "fmaxv d1, p0, z0.d", "fadda d2, p0, d2, z0.d"]
    # d2 must be initialised before fadda
    lines = ["ptrue p0.d"] + _splat(g, 0, 0x3FF0000000000000) + ["index z1.d, #1, #1", "faddv d0, p0, z1.d",
             "fmaxv d1, p0, z1.d", "movz x4, #0", "fmov d2, x4", "fadda d2, p0, d2, z1.d",
             "fmov x0, d0", "fmov x1, d1", "fmov x2, d2"]
    g.add("reduce", lines, ["x0", "x1", "x2"])
    lines = ["fdup z0.d, #1.5", "ptrue p0.d", "fcpy z1.d, p0/m, #2.0"]
    extra, stores = _zd(0, 4)
    g.add("fdup", lines + extra, stores)


# ---------------------------------------------------------------- sve2-vla (same code, three vector lengths)
def _vla(vq):
    def fn(g):
        g.vq = vq
        _scratch(g, max(256, vq * 16))
        lines = ["ptrue p0.d", "index z0.d, #1, #1", "index z1.d, #3, #2", "add z2.d, z0.d, z1.d"]
        extra, stores = _store_z(2, vq)
        g.add("add", lines + extra, stores)
        lines = ["ptrue p0.d", "index z0.d, #1, #1", "uaddv d0, p0, z0.d", "fmov x0, d0", "cntb x1", "rdvl x2, #1"]
        g.add("reduce_cnt", lines, ["x0", "x1", "x2"])
        lines = g.li("x4", 0) + g.li("x5", 9) + ["whilelt p0.b, x4, x5", "ptrue p1.b", "cntp x0, p1, p0.b"]
        g.add("while", lines, ["x0"])
        lines = ["ptrue p0.b", "index z0.d, #4, #1", "adr x4, vec_scratch", "st1b { z0.b }, p0, [x4]",
                 "ld1b { z1.b }, p0/z, [x4]"]
        extra, stores = _store_z(1, vq)
        g.add("mem", lines + extra, stores)
    return fn


def _bind():
    out = {}
    for op in ("fadd", "fsub", "fmul", "fdiv", "fnmul", "fmax", "fmin", "fmaxnm", "fminnm"):
        out[f"fp_{op}"] = _fp_bin(op, "d")
    # single precision shares the groups above? Keep the suite to one file per family instead.
    return out


def fp_arith(g):
    for op in ("fadd", "fsub", "fmul", "fdiv", "fnmul"):
        _fp_bin(op, "d")(g)
        _fp_bin(op, "s")(g)


def fp_fma(g):
    for op in ("fmadd", "fmsub", "fnmadd", "fnmsub"):
        _fp_fma(op, "d")(g)
        _fp_fma(op, "s")(g)


def fp_unary(g):
    for op in ("fabs", "fneg", "fsqrt"):
        _fp_un(op, "d")(g)
        _fp_un(op, "s")(g)


def fp_minmax(g):
    for op in ("fmax", "fmin", "fmaxnm", "fminnm"):
        _fp_bin(op, "d")(g)
        _fp_bin(op, "s")(g)


GROUPS = {
    "fp": {"fp_arith": fp_arith, "fp_fma": fp_fma, "fp_unary": fp_unary, "fp_minmax": fp_minmax, "fp_cmp": fp_cmp,
           "fp_cvt": fp_cvt, "fp_round": fp_round, "fp_mem": fp_mem, "fp_fmov": fp_fmov, "fp_status": fp_status},
    "neon": {"neon_int": neon_int, "neon_widen": neon_widen, "neon_sat": neon_sat, "neon_perm": neon_perm,
             "neon_reduce": neon_reduce, "neon_ldst": neon_ldst, "neon_dup": neon_dup, "neon_fp": neon_fp},
    "sve2": {"sve_pred": sve_pred, "sve_while": sve_while, "sve_count": sve_count, "sve_int": sve_int,
             "sve_reduce": sve_reduce, "sve_perm": sve_perm, "sve_ldst": sve_ldst, "sve_ffr": sve_ffr,
             "sve2_int": sve2_int, "sve_fp": sve_fp},
    "sve2-vla": {f"vla_vq{vq}": _vla(vq) for vq in (1, 4, 16)},
}
