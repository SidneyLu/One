"""Instruction lists for the fp, neon and sve2 encoding/disassembly tests (used by gen_mc.py)."""
import random

R = random.Random(9)


def v():
    return R.randint(0, 31)


def x():
    return f"x{R.randint(0, 30)}"


def many(n, f):
    return [f() for _ in range(n)]


def g_fp():
    out = []
    for p in ("s", "d"):
        out += many(3, lambda: f"{R.choice(['fadd', 'fsub', 'fmul', 'fdiv', 'fnmul', 'fmax', 'fmin', 'fmaxnm', 'fminnm'])} {p}{v()}, {p}{v()}, {p}{v()}")
        out += many(3, lambda: f"{R.choice(['fmadd', 'fmsub', 'fnmadd', 'fnmsub'])} {p}{v()}, {p}{v()}, {p}{v()}, {p}{v()}")
        out += many(3, lambda: f"{R.choice(['fabs', 'fneg', 'fsqrt', 'frintn', 'frintp', 'frintm', 'frintz', 'frinta', 'frintx', 'frinti'])} {p}{v()}, {p}{v()}")
        out += [f"fcmp {p}{v()}, {p}{v()}", f"fcmpe {p}{v()}, #0.0", f"fccmp {p}{v()}, {p}{v()}, #{R.randint(0, 15)}, ne",
                f"fcsel {p}{v()}, {p}{v()}, {p}{v()}, ge", f"fmov {p}{v()}, {p}{v()}", f"fmov {p}{v()}, #{R.choice(['1.0', '-2.5', '0.125', '31.0'])}"]
        for g in ("w", "x"):
            out += [f"{R.choice(['fcvtzs', 'fcvtzu', 'fcvtns', 'fcvtnu', 'fcvtas', 'fcvtau', 'fcvtms', 'fcvtmu', 'fcvtps', 'fcvtpu'])} {g}{v() % 31}, {p}{v()}",
                    f"{R.choice(['scvtf', 'ucvtf'])} {p}{v()}, {g}{v() % 31}"]
    out += ["fcvt d0, s1", "fcvt s2, d3", "fmov x0, d1", "fmov d2, x3", "fmov w4, s5", "fmov s6, w7", "fmov v8.d[1], x9",
            "ldr s0, [x1, #4]", "str d2, [x3, #-8]!", "ldr q4, [x5], #16", "ldur d6, [x7, #-3]", "ldr d8, #256",
            "ldp s0, s1, [x2]", "stp d3, d4, [sp, #-16]!", "ldp q5, q6, [x7, #32]", "ldr q9, [x10, x11, lsl #4]",
            "mrs x0, fpcr", "msr fpcr, x1", "mrs x2, fpsr", "msr fpsr, x3"]
    return out


INT_ARR = ["8b", "16b", "4h", "8h", "2s", "4s"]
ALL_ARR = INT_ARR + ["2d"]


def vv(arr):
    return f"v{v()}.{arr}"


def g_neon_int():
    out = []
    out += many(8, lambda: (lambda a: f"{R.choice(['add', 'sub', 'cmeq', 'cmgt', 'cmge', 'cmhi', 'cmhs', 'cmtst', 'sshl', 'ushl'])} {vv(a)}, {vv(a)}, {vv(a)}")(R.choice(ALL_ARR)))
    out += many(6, lambda: (lambda a: f"{R.choice(['mul', 'mla', 'mls', 'smax', 'smin', 'umax', 'umin', 'addp', 'sqadd', 'uqadd', 'sqsub', 'uqsub'])} {vv(a)}, {vv(a)}, {vv(a)}")(R.choice(INT_ARR)))
    out += many(4, lambda: (lambda a: f"{R.choice(['abs', 'neg', 'cls', 'clz'])} {vv(a)}, {vv(a)}")(R.choice(INT_ARR)))
    out += many(4, lambda: (lambda a: f"{R.choice(['cmeq', 'cmgt', 'cmge', 'cmle', 'cmlt'])} {vv(a)}, {vv(a)}, #0")(R.choice(ALL_ARR)))
    out += many(4, lambda: f"{R.choice(['and', 'orr', 'eor', 'bic', 'orn', 'bsl', 'bit', 'bif'])} {vv('16b')}, {vv('16b')}, {vv('16b')}")
    out += [f"not {vv('16b')}, {vv('16b')}", f"cnt {vv('8b')}, {vv('8b')}", f"rbit {vv('16b')}, {vv('16b')}",
            f"rev16 {vv('16b')}, {vv('16b')}", f"rev32 {vv('8h')}, {vv('8h')}", f"rev64 {vv('4s')}, {vv('4s')}"]
    out += [f"addv b{v()}, {vv('16b')}", f"addv s{v()}, {vv('4s')}", f"smaxv h{v()}, {vv('8h')}", f"uminv b{v()}, {vv('8b')}",
            f"saddlv d{v()}, {vv('4s')}", f"uaddlv s{v()}, {vv('8h')}"]
    out += [f"shl {vv('4s')}, {vv('4s')}, #{R.randint(0, 31)}", f"sshr {vv('2d')}, {vv('2d')}, #{R.randint(1, 64)}",
            f"ushr {vv('8h')}, {vv('8h')}, #{R.randint(1, 16)}", f"srshr {vv('16b')}, {vv('16b')}, #3",
            f"urshr {vv('4s')}, {vv('4s')}, #7", f"shrn {vv('8b')}, {vv('8h')}, #4", f"rshrn2 {vv('16b')}, {vv('8h')}, #2",
            f"sshll {vv('2d')}, {vv('2s')}, #3", f"ushll2 {vv('4s')}, {vv('8h')}, #0", f"sxtl {vv('8h')}, {vv('8b')}",
            f"uxtl2 {vv('4s')}, {vv('8h')}", f"xtn {vv('4h')}, {vv('4s')}", f"sqxtn2 {vv('8h')}, {vv('4s')}",
            f"uqxtn {vv('2s')}, {vv('2d')}", f"sqxtun {vv('8b')}, {vv('8h')}"]
    out += [f"saddl {vv('8h')}, {vv('8b')}, {vv('8b')}", f"uaddl2 {vv('4s')}, {vv('8h')}, {vv('8h')}",
            f"ssubl {vv('2d')}, {vv('2s')}, {vv('2s')}", f"usubl2 {vv('8h')}, {vv('16b')}, {vv('16b')}",
            f"smull {vv('4s')}, {vv('4h')}, {vv('4h')}", f"umull2 {vv('2d')}, {vv('4s')}, {vv('4s')}",
            f"smlal {vv('8h')}, {vv('8b')}, {vv('8b')}", f"umlal2 {vv('4s')}, {vv('8h')}, {vv('8h')}",
            f"saddw {vv('8h')}, {vv('8h')}, {vv('8b')}", f"uaddw2 {vv('2d')}, {vv('2d')}, {vv('4s')}",
            f"sdot {vv('4s')}, {vv('16b')}, {vv('16b')}", f"udot {vv('2s')}, {vv('8b')}, {vv('8b')}"]
    out += [f"ext {vv('16b')}, {vv('16b')}, {vv('16b')}, #{R.randint(0, 15)}", f"zip1 {vv('4s')}, {vv('4s')}, {vv('4s')}",
            f"zip2 {vv('8h')}, {vv('8h')}, {vv('8h')}", f"uzp1 {vv('16b')}, {vv('16b')}, {vv('16b')}",
            f"uzp2 {vv('2d')}, {vv('2d')}, {vv('2d')}", f"trn1 {vv('8b')}, {vv('8b')}, {vv('8b')}",
            f"trn2 {vv('4h')}, {vv('4h')}, {vv('4h')}", f"tbl {vv('16b')}, {{ v{v()}.16b }}, {vv('16b')}",
            "tbl v0.16b, { v1.16b, v2.16b }, v3.16b", "tbx v4.8b, { v5.16b, v6.16b, v7.16b }, v8.8b"]
    out += [f"dup {vv('4s')}, w{R.randint(0, 30)}", f"dup {vv('16b')}, v{v()}.b[{R.randint(0, 15)}]", f"ins v{v()}.s[{R.randint(0, 3)}], w{R.randint(0, 30)}",
            f"mov v{v()}.d[1], v{v()}.d[0]", f"umov w{R.randint(0, 30)}, v{v()}.h[{R.randint(0, 7)}]",
            f"smov x{R.randint(0, 30)}, v{v()}.b[{R.randint(0, 15)}]", f"mov x{R.randint(0, 30)}, v{v()}.d[1]",
            f"movi {vv('16b')}, #0x{R.randint(0, 255):x}", f"movi {vv('4s')}, #0x{R.randint(0, 255):x}, lsl #8",
            f"mvni {vv('8h')}, #0x{R.randint(0, 255):x}", f"movi v{v()}.2d, #0xff00ff00ff00ff00", f"mov {vv('16b')}, {vv('16b')}"]
    return out


def g_neon_fp():
    out = []
    for a in ("2s", "4s", "2d"):
        out += many(2, lambda: f"{R.choice(['fadd', 'fsub', 'fmul', 'fdiv', 'fmla', 'fmls', 'fmax', 'fmin', 'fmaxnm', 'fminnm', 'faddp'])} {vv(a)}, {vv(a)}, {vv(a)}")
        out += many(2, lambda: f"{R.choice(['fabs', 'fneg', 'fsqrt', 'frintn', 'frintz', 'frintm', 'fcvtzs', 'fcvtzu', 'scvtf', 'ucvtf'])} {vv(a)}, {vv(a)}")
        out += [f"{R.choice(['fcmeq', 'fcmgt', 'fcmge'])} {vv(a)}, {vv(a)}, {vv(a)}", f"fcmeq {vv(a)}, {vv(a)}, #0.0"]
    out += [f"fmaxv s{v()}, {vv('4s')}", f"fminv s{v()}, {vv('4s')}", f"fmaxnmv s{v()}, {vv('4s')}", f"faddp d{v()}, {vv('2d')}",
            f"fcvtl {vv('2d')}, {vv('2s')}", f"fcvtl2 {vv('2d')}, {vv('4s')}", f"fcvtn {vv('2s')}, {vv('2d')}",
            f"fmul {vv('4s')}, {vv('4s')}, v{v() % 16}.s[{R.randint(0, 3)}]", f"fmla {vv('2d')}, {vv('2d')}, v{v()}.d[1]",
            f"fmov {vv('4s')}, #1.0", f"fmov {vv('2d')}, #-0.5"]
    return out


def g_neon_ldst():
    return ["ld1 { v0.16b }, [x0]", "ld1 { v1.4s, v2.4s }, [x1], #32", "ld1 { v3.2d, v4.2d, v5.2d }, [x2], x3",
            "ld1 { v6.8h, v7.8h, v8.8h, v9.8h }, [sp]", "st1 { v10.16b }, [x4], #16", "st1 { v11.2s, v12.2s }, [x5]",
            "ld2 { v0.8h, v1.8h }, [x0]", "ld3 { v2.16b, v3.16b, v4.16b }, [x1], #48", "ld4 { v5.4s, v6.4s, v7.4s, v8.4s }, [x2]",
            "st2 { v0.4s, v1.4s }, [x3], #32", "st3 { v9.8b, v10.8b, v11.8b }, [x4]", "st4 { v12.2d, v13.2d, v14.2d, v15.2d }, [x5], x6",
            "ld1r { v16.4s }, [x7]", "ld1r { v17.16b }, [x8], #1", "ld1 { v18.s }[2], [x9]", "st1 { v19.d }[1], [x10], #8",
            "ldr q20, [x11, #4080]", "str q21, [x12, #-16]!", "ldp q22, q23, [x13], #64", "stp q24, q25, [sp, #-32]!"]


def z(t=None):
    return f"z{v()}" + (f".{t}" if t else "")


def p(t=None, lim=15):
    return f"p{R.randint(0, lim)}" + (f".{t}" if t else "")


T4 = ["b", "h", "s", "d"]


def destructive(op, t):
    """Predicated destructive form: the destination is also the first source."""
    n = v()
    return f"{op} z{n}.{t}, p{R.randint(0, 7)}/m, z{n}.{t}, {z(t)}"


def g_sve_int():
    out = []
    out += [f"ptrue {p(t)}" for t in T4] + [f"ptrue p{R.randint(0, 15)}.s, vl{R.choice([1, 2, 4, 8, 16])}", "ptrues p0.b", "pfalse p1.b",
                                             f"ptrue {p('d')}, mul3"]
    out += many(6, lambda: f"{R.choice(['whilelt', 'whilelo', 'whilele', 'whilels', 'whilege', 'whilegt', 'whilehi', 'whilehs'])} {p(R.choice(T4))}, {x()}, {x()}")
    out += [f"whilerw {p('s')}, {x()}, {x()}", f"whilewr {p('b')}, {x()}, {x()}", f"ptest p{R.randint(0, 15)}, {p('b')}"]
    out += many(4, lambda: f"{R.choice(['and', 'bic', 'eor', 'orr', 'ands', 'eors', 'orrs', 'sel'])} {p('b')}, p{R.randint(0, 15)}/z, {p('b')}, {p('b')}")
    out += [f"not {p('b')}, p{R.randint(0, 15)}/z, {p('b')}", "pfirst p1.b, p2, p1.b",
            "pnext p3.s, p10, p3.s", f"brka {p('b')}, p{R.randint(0, 15)}/z, {p('b')}",
            f"brkb {p('b')}, p{R.randint(0, 15)}/m, {p('b')}", f"cntp {x()}, p{R.randint(0, 15)}, {p('h')}",
            "rdffr p0.b", "rdffr p1.b, p2/z", "setffr", "wrffr p3.b"]
    out += [f"cnt{t} {x()}" for t in "bhwd"] + [f"cntw {x()}, all, mul #{R.randint(1, 16)}", f"incb {x()}", f"decw {x()}, vl4",
                                                f"incd {z('d')}", f"decp {x()}, {p('s')}", f"incp {z('h')}, p{R.randint(0, 15)}.h",
                                                f"addvl {x()}, sp, #{R.randint(-32, 31)}", f"addpl sp, {x()}, #3", f"rdvl {x()}, #{R.randint(-32, 31)}"]
    for t in T4:
        out.append(f"{R.choice(['add', 'sub'])} {z(t)}, {z(t)}, {z(t)}")
        out.append(destructive(R.choice(['add', 'sub', 'mul', 'smax', 'smin', 'umax', 'umin', 'and', 'orr', 'eor', 'bic',
                                         'lsl', 'lsr', 'asr']), t))
    out += [f"mla {z('s')}, p{R.randint(0, 7)}/m, {z('s')}, {z('s')}", f"mls {z('h')}, p{R.randint(0, 7)}/m, {z('h')}, {z('h')}",
            f"abs {z('b')}, p{R.randint(0, 7)}/m, {z('b')}", f"neg {z('d')}, p{R.randint(0, 7)}/m, {z('d')}",
            destructive("sdiv", "s"), destructive("udiv", "d"),
            f"lsl {z('s')}, {z('s')}, #{R.randint(0, 31)}", f"asr {z('h')}, {z('h')}, #{R.randint(1, 16)}",
            "add z4.s, z4.s, #231", "sub z5.d, z5.d, #231, lsl #8",
            "and z6.d, z6.d, #0xff00", "mul z7.b, z7.b, #-93"]
    out += [f"{R.choice(['cmpeq', 'cmpne', 'cmpgt', 'cmpge', 'cmphi', 'cmphs'])} {p(t)}, p{R.randint(0, 7)}/z, {z(t)}, {z(t)}" for t in T4]
    out += [f"cmplt p{R.randint(0, 15)}.s, p{R.randint(0, 7)}/z, {z('s')}, #{R.randint(-16, 15)}", f"cmplo p1.b, p2/z, z3.b, #100"]
    out += [f"sel {z('s')}, p{R.randint(0, 15)}, {z('s')}, {z('s')}", "movprfx z0, z1\nadd z0.s, p0/m, z0.s, z2.s", "movprfx z3.s, p1/z, z4.s\nmul z3.s, p1/m, z3.s, z5.s",
            f"dup {z('s')}, w{R.randint(0, 30)}", f"dup {z('d')}, #{R.randint(-128, 127)}", f"dup {z('b')}, z{v()}.b[{R.randint(0, 63)}]",
            f"mov {z('h')}, #0x{R.randint(0, 127):x}", f"index {z('s')}, #{R.randint(-16, 15)}, #{R.randint(-16, 15)}",
            f"index {z('d')}, {x()}, {x()}", f"cpy {z('s')}, p{R.randint(0, 7)}/m, w{R.randint(0, 30)}", f"mov {z()}.d, {z()}.d"]
    out += [f"{R.choice(['uaddv', 'saddv'])} d{v()}, p{R.randint(0, 7)}, {z('s')}", f"smaxv s{v()}, p{R.randint(0, 7)}, {z('s')}",
            f"uminv b{v()}, p{R.randint(0, 7)}, {z('b')}", f"andv h{v()}, p{R.randint(0, 7)}, {z('h')}",
            f"orv d{v()}, p{R.randint(0, 7)}, {z('d')}", f"eorv s{v()}, p{R.randint(0, 7)}, {z('s')}"]
    out += [f"{R.choice(['zip1', 'zip2', 'uzp1', 'uzp2', 'trn1', 'trn2'])} {z(t)}, {z(t)}, {z(t)}" for t in T4]
    out += [f"rev {z('s')}, {z('s')}", f"tbl {z('b')}, {{ {z('b')} }}, {z('b')}", f"tbx {z('h')}, {z('h')}, {z('h')}",
            "ext z8.b, z8.b, z9.b, #117", "splice z10.s, p2, z10.s, z11.s",
            f"compact {z('s')}, p{R.randint(0, 7)}, {z('s')}", f"sunpklo {z('h')}, {z('b')}", f"uunpkhi {z('d')}, {z('s')}",
            f"insr {z('s')}, w{R.randint(0, 30)}", f"lasta w{R.randint(0, 30)}, p{R.randint(0, 7)}, {z('s')}",
            f"lastb {x()}, p{R.randint(0, 7)}, {z('d')}", "clasta z12.h, p4, z12.h, z13.h",
            "clastb w0, p1, w0, z2.b"]
    return out


def g_sve2_int():
    out = []
    for t in T4:
        out.append(destructive(R.choice(['sqadd', 'uqadd', 'sqsub', 'uqsub', 'srshl', 'urshl', 'addp', 'smaxp', 'umaxp']), t))
    out += [f"saddlb {z('h')}, {z('b')}, {z('b')}", f"saddlt {z('s')}, {z('h')}, {z('h')}", f"uaddlb {z('d')}, {z('s')}, {z('s')}",
            f"uaddlt {z('h')}, {z('b')}, {z('b')}", f"smullb {z('s')}, {z('h')}, {z('h')}", f"smullt {z('d')}, {z('s')}, {z('s')}",
            f"umullb {z('h')}, {z('b')}, {z('b')}", f"umullt {z('s')}, {z('h')}, {z('h')}", f"shrnb {z('b')}, {z('h')}, #4",
            f"shrnt {z('h')}, {z('s')}, #8", f"sqxtnb {z('b')}, {z('h')}", f"sqxtnt {z('s')}, {z('d')}", f"uqxtnb {z('h')}, {z('s')}",
            f"uqxtnt {z('b')}, {z('h')}", f"sqdmulh {z('s')}, {z('s')}, {z('s')}", f"sqrdmulh {z('h')}, {z('h')}, {z('h')}",
            "eor3 z27.d, z27.d, z22.d, z4.d", "bcax z8.d, z8.d, z9.d, z29.d",
            "bsl z29.d, z29.d, z28.d, z31.d", f"match p{R.randint(0, 15)}.b, p{R.randint(0, 7)}/z, {z('b')}, {z('b')}",
            f"nmatch p{R.randint(0, 15)}.h, p{R.randint(0, 7)}/z, {z('h')}, {z('h')}", f"histcnt {z('s')}, p{R.randint(0, 7)}/z, {z('s')}, {z('s')}",
            f"histseg {z('b')}, {z('b')}, {z('b')}", f"saba {z('s')}, {z('s')}, {z('s')}", f"uaba {z('b')}, {z('b')}, {z('b')}",
            f"sadalp {z('h')}, p{R.randint(0, 7)}/m, {z('b')}", f"uadalp {z('d')}, p{R.randint(0, 7)}/m, {z('s')}",
            "cadd z17.s, z17.s, z26.s, #90", "cadd z13.h, z13.h, z25.h, #270",
            "tbl z0.b, { z1.b, z2.b }, z3.b"]
    return out


def g_sve_fp():
    out = []
    for t in ("h", "s", "d"):
        acc = v()
        out += [destructive(R.choice(['fadd', 'fsub', 'fmul', 'fdiv', 'fmax', 'fmin', 'fmaxnm', 'fminnm']), t),
                f"{R.choice(['fmla', 'fmls', 'fnmla', 'fnmls'])} {z(t)}, p{R.randint(0, 7)}/m, {z(t)}, {z(t)}",
                f"{R.choice(['fmad', 'fmsb'])} {z(t)}, p{R.randint(0, 7)}/m, {z(t)}, {z(t)}",
                f"{R.choice(['fadd', 'fsub', 'fmul'])} {z(t)}, {z(t)}, {z(t)}",
                f"{R.choice(['fabs', 'fneg', 'fsqrt', 'frintn', 'frintz', 'frintm'])} {z(t)}, p{R.randint(0, 7)}/m, {z(t)}",
                f"{R.choice(['fcmeq', 'fcmne', 'fcmgt', 'fcmge', 'fcmuo'])} p{R.randint(0, 15)}.{t}, p{R.randint(0, 7)}/z, {z(t)}, {z(t)}",
                f"{R.choice(['faddv', 'fmaxv', 'fminv', 'fmaxnmv', 'fminnmv'])} {t}{v()}, p{R.randint(0, 7)}, {z(t)}",
                f"fadda {t}{acc}, p{R.randint(0, 7)}, {t}{acc}, {z(t)}"]
    out += [f"fcmlt p1.s, p2/z, z3.s, #0.0", f"fcmle p4.d, p5/z, z6.d, #0.0", f"fcvt z0.s, p1/m, z2.d", f"fcvt z3.d, p4/m, z5.s",
            f"fcvtzs z6.s, p7/m, z8.s", f"fcvtzu z9.d, p2/m, z10.d", f"scvtf z11.s, p3/m, z12.s", f"ucvtf z13.d, p4/m, z14.d",
            f"fdup z15.s, #1.0", f"fcpy z16.d, p5/m, #-2.0", f"fmov z17.s, #0.5", f"fadd z18.s, p0/m, z18.s, #0.5"]
    return out


def g_sve_ldst():
    return ["ld1b { z0.b }, p0/z, [x0]", "ld1h { z1.h }, p1/z, [x1, #3, mul vl]", "ld1w { z2.s }, p2/z, [x2, x3, lsl #2]",
            "ld1d { z3.d }, p3/z, [x4, x5, lsl #3]", "ld1sb { z4.s }, p4/z, [x6]", "ld1sh { z5.d }, p5/z, [x7, #-2, mul vl]",
            "ld1sw { z6.d }, p6/z, [x8]", "st1b { z7.b }, p7, [x9]", "st1h { z8.h }, p0, [x10, #7, mul vl]",
            "st1w { z9.s }, p1, [x11, x12, lsl #2]", "st1d { z10.d }, p2, [sp]", "ld1rb { z11.b }, p3/z, [x13, #63]",
            "ld1rw { z12.s }, p4/z, [x14, #4]", "ld1rd { z13.d }, p5/z, [x15]", "ld1rqb { z14.b }, p6/z, [x16]",
            "ld1rqw { z15.s }, p7/z, [x17, #16]", "ldff1b { z16.b }, p0/z, [x18, x19]", "ldff1w { z17.s }, p1/z, [x20]",
            "ldnf1w { z18.s }, p2/z, [x21, #1, mul vl]", "ld1w { z19.s }, p3/z, [x22, z23.s, sxtw #2]",
            "ld1d { z20.d }, p4/z, [z21.d, #8]", "ld1w { z22.s }, p5/z, [x23, z24.s, uxtw]", "st1w { z25.s }, p6, [x26, z27.s, sxtw #2]",
            "st1d { z28.d }, p7, [z29.d]", "ld2w { z0.s, z1.s }, p0/z, [x0]", "ld3b { z2.b, z3.b, z4.b }, p1/z, [x1, #3, mul vl]",
            "ld4d { z5.d, z6.d, z7.d, z8.d }, p2/z, [x2]", "st2h { z9.h, z10.h }, p3, [x3]", "st4w { z11.s, z12.s, z13.s, z14.s }, p4, [x4]",
            "ldr z0, [x0]", "ldr z1, [x1, #5, mul vl]", "str z2, [sp, #-1, mul vl]", "ldr p0, [x2]", "str p1, [x3, #7, mul vl]",
            "prfw pldl1keep, p0, [x0]"]


GROUPS = {"fp": {"scalar": g_fp}, "neon": {"int": g_neon_int, "fp": g_neon_fp, "ldst": g_neon_ldst},
          "sve2": {"int": g_sve_int, "sve2": g_sve2_int, "fp": g_sve_fp, "ldst": g_sve_ldst}}
