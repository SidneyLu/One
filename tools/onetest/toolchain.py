"""The cross toolchain: every stage follows its replacement knob (ref = LLVM, one = yours)."""
import os
import subprocess

from . import config

FEATURE_LEVELS = ("mini", "int", "sys", "fp", "neon", "sve2")

# Code generation limits per ISA feature level (clang flags / llc -mattr).
CLANG_FEATURES = {
    "mini": ["-march=armv9-a", "-mgeneral-regs-only"],
    "int": ["-march=armv9-a", "-mgeneral-regs-only"],
    "sys": ["-march=armv9-a", "-mgeneral-regs-only"],
    "fp": ["-march=armv9-a+nosimd+nosve"],
    "neon": ["-march=armv9-a+nosve"],
    "sve2": ["-march=armv9-a+sve2"],
}
LLC_FEATURES = {
    "mini": "+v9a,-fp-armv8,-neon,-sve",
    "int": "+v9a,-fp-armv8,-neon,-sve",
    "sys": "+v9a,-fp-armv8,-neon,-sve",
    "fp": "+v9a,+fp-armv8,-neon,-sve",
    "neon": "+v9a,+neon,-sve",
    "sve2": "+v9a,+sve2",
}
# The assembler accepts everything; tests decide which instructions they use.
MC_FEATURES = "+v9a,+lse,+fp-armv8,+neon,+sve2"

TRIPLE = {"linux": "aarch64-linux-gnu", "linux-nolibc": "aarch64-linux-gnu",
          "oneos": "aarch64-linux-gnu", "baremetal": "aarch64-none-elf"}
COMMON_CFLAGS = ["-fno-pic", "-fno-pie", "-fno-stack-protector", "-fno-asynchronous-unwind-tables",
                 "-fno-unwind-tables", "-mno-outline-atomics", "-g0"]
USER_IMAGE_BASE = "0x400000"

STAGES = {
    # stage: (knob, one-* binary, reference attribute in config.Tools)
    "fe": ("FE_IMPL", "one-cc", "clang"),
    "opt": ("OPT_IMPL", "one-opt", "opt"),
    "llc": ("LLC_IMPL", "one-llc", "llc"),
    "lli": ("LLI_IMPL", "one-lli", "lli"),
    "mc": ("MC_IMPL", "one-mc", "llvm_mc"),
    "ld": ("LD_IMPL", "one-ld", "ld_lld"),
    "ar": ("AR_IMPL", "one-ar", "llvm_ar"),
    "objdump": ("OBJDUMP_IMPL", "one-objdump", "llvm_objdump"),
    "readelf": ("READELF_IMPL", "one-readelf", "llvm_readelf"),
}


class Unimplemented(Exception):
    """A component you have not implemented yet (placeholder tool, missing kernel, ...)."""

    def __init__(self, what):
        super().__init__(f"{what}: ONE_UNIMPLEMENTED")
        self.what = what


class ToolError(Exception):
    def __init__(self, cmd, returncode, output):
        self.cmd, self.returncode, self.output = cmd, returncode, output
        super().__init__(f"command failed ({returncode}): {' '.join(cmd)}\n{output}")


def run_tool(cmd, cwd=None, timeout=300, input_text=None):
    try:
        p = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True, timeout=timeout,
                           input=input_text, errors="replace")
    except subprocess.TimeoutExpired:
        raise ToolError(cmd, -1, f"timeout after {timeout}s")
    out = p.stdout + p.stderr
    if "ONE_UNIMPLEMENTED" in out or p.returncode == 99:
        raise Unimplemented(os.path.basename(cmd[0]))
    if p.returncode != 0:
        raise ToolError(cmd, p.returncode, out)
    return p


class Toolchain:
    def __init__(self, knobs, tools=None):
        self.knobs = knobs
        self.tools = tools or config.Tools()

    # ---- tool resolution -------------------------------------------------
    def impl(self, stage):
        return self.knobs[STAGES[stage][0]]

    def cmd(self, stage):
        knob, one_name, ref_attr = STAGES[stage]
        if self.knobs[knob] == "one":
            path = self.tools.one(one_name)
            if not config.probe_implemented([path, "--version"]):
                raise Unimplemented(one_name)
            return [path]
        path = getattr(self.tools, ref_attr)
        if not path:
            raise config.ConfigError(f"reference tool for {stage} not found: run scripts/setup.sh")
        return [path] + (self.tools.opaque_flags if stage in ("opt", "llc", "lli") else [])

    def all_ref(self, *stages):
        return all(self.impl(s) == "ref" for s in stages)

    # ---- compilation -----------------------------------------------------
    def _include_flags(self, target):
        if target == "oneos" or (target == "linux" and self.knobs["LIBC_IMPL"] == "one"):
            # No headers yet means the lab has not been started; a wrong header is a real failure.
            if not os.path.exists(os.path.join(self.tools.libc_include, "stdio.h")):
                raise Unimplemented("one-libc")
            flags = ["-nostdinc", "-isystem", self.tools.libc_include]
            if self.impl("fe") == "ref":
                res = subprocess.run([self.tools.clang, "-print-resource-dir"], capture_output=True,
                                     text=True).stdout.strip()
                flags += ["-isystem", os.path.join(res, "include")]
            return flags
        if target in ("baremetal", "linux-nolibc"):
            return ["-ffreestanding"]
        return []

    def _fe_flags(self, target, features, cflags):
        return (["--target=" + TRIPLE[target]] + CLANG_FEATURES[features] + COMMON_CFLAGS
                + self._include_flags(target) + list(cflags))

    def compile(self, src, out, target="linux-nolibc", features="int", opt="2", emit="obj", cflags=()):
        """src (.c/.ll/.s/.S) -> out; emit is obj, asm or ll."""
        ext = os.path.splitext(src)[1]
        if ext == ".s":
            return self.assemble(src, out)
        if ext == ".S":
            pre = out + ".i.s"
            self.preprocess(src, pre, target, features, cflags)
            return self.assemble(pre, out)
        opt = str(opt)
        staged = os.environ.get("ONE_FORCE_STAGED") == "1"  # exercise the per-stage pipeline with LLVM tools
        if ext == ".c" and emit != "ll" and self.all_ref("fe", "opt", "llc", "mc") and not staged:
            flag = {"obj": "-c", "asm": "-S"}[emit]
            run_tool(self.cmd("fe") + self._fe_flags(target, features, cflags) + [f"-O{opt}", flag, src, "-o", out]
                     + self._sve_tailfold(features, opt))
            return out
        ll = src
        if ext == ".c":
            ll = out + ".fe.ll" if emit != "ll" or opt != "0" else out
            self.emit_ir(src, ll, target, features, cflags)
        if opt != "0":
            optimized = out if emit == "ll" else out + ".opt.ll"
            # The flag is an LLVM cl::opt of the loop vectorizer. one-opt is expected to
            # predicate sve2 loops itself, so it must not be handed an -mllvm option.
            fold = self._sve_tailfold(features, opt) if self.impl("opt") == "ref" else []
            run_tool(self.cmd("opt") + [f"-passes=default<O{opt}>", "-S", ll, "-o", optimized] + fold)
            ll = optimized
        if emit == "ll":
            return out
        asm = out if emit == "asm" else out + ".s"
        run_tool(self.cmd("llc") + [f"-O{opt}", "-mtriple=" + TRIPLE[target], "-mattr=" + LLC_FEATURES[features],
                                    "-relocation-model=static", ll, "-o", asm])
        if emit == "asm":
            return out
        return self.assemble(asm, out)

    def _sve_tailfold(self, features, opt):
        # tests/cc/vector requires a whilelo loop. LLVM only emits that when the
        # vectorizer predicates the tail instead of using an unpredicated ptrue body.
        if features == "sve2" and str(opt) != "0":
            return ["-mllvm", "-tail-folding-policy=prefer-fold-tail"]
        return []

    def emit_ir(self, src, out, target, features, cflags=()):
        extra = ["-Xclang", "-disable-O0-optnone"] if self.impl("fe") == "ref" else []
        if self.impl("fe") == "ref" and self.tools.llvm_version < 15:
            extra += ["-Xclang", "-opaque-pointers"]
        run_tool(self.cmd("fe") + self._fe_flags(target, features, cflags)
                 + ["-O0", "-S", "-emit-llvm"] + extra + [src, "-o", out])
        return out

    def preprocess(self, src, out, target, features, cflags=()):
        run_tool(self.cmd("fe") + self._fe_flags(target, features, cflags) + ["-E", "-P", src, "-o", out])
        return out

    def assemble(self, src, out, triple="aarch64-none-elf"):
        run_tool(self.cmd("mc") + ["-triple=" + triple, "-mattr=" + MC_FEATURES, "-filetype=obj", src, "-o", out])
        return out

    # ---- linking ---------------------------------------------------------
    def link(self, objs, out, target="linux-nolibc", script=None, entry=None, extra=()):
        objs = list(objs)
        if target == "linux" and self.knobs["LIBC_IMPL"] == "ref":
            if self.impl("ld") != "ref":
                raise config.ConfigError("LD_IMPL=one cannot link glibc; use LIBC_IMPL=one or a freestanding target")
            run_tool([self.tools.clang, "--target=" + TRIPLE[target], "-fuse-ld=lld", "-static", "-no-pie"]
                     + objs + list(extra) + ["-o", out])
            return out
        ld = self.cmd("ld")
        if target == "baremetal":
            args = (["-T", script] if script else []) + (["-e", entry] if entry else [])
            run_tool(ld + args + list(extra) + objs + ["-o", out])
            return out
        args = ["-static", "-e", entry or "_start", f"--image-base={USER_IMAGE_BASE}"]
        if target == "oneos" or (target == "linux" and self.knobs["LIBC_IMPL"] == "one"):
            crt = os.path.join(self.tools.libc_dir, "crt1.o")
            libc = os.path.join(self.tools.libc_dir, "libc.a")
            if not (os.path.exists(crt) and os.path.exists(libc)):
                raise Unimplemented("one-libc")
            objs = [crt] + objs + [libc]
        run_tool(ld + args + list(extra) + objs + ["-o", out])
        return out

    def relocatable(self, out, objs):
        run_tool(self.cmd("ld") + ["-r", "-o", out] + list(objs))
        return out

    def archive(self, args):
        run_tool(self.cmd("ar") + list(args))
