"""xcc: a gcc-style driver over the knob-controlled toolchain, used by the CMake build.

  xcc [--target linux|linux-nolibc|oneos|baremetal] [--features mini|int|sys|fp|neon|sve2]
      [-c|-S|-E] [-emit-llvm] [-O<n>] [-o out] [-T script] [-e entry] [cflags...] inputs...
  xcc ar <llvm-ar style arguments>
  xcc relocatable -o out.o in1.o in2.o ...
"""
import os
import sys
import tempfile

from . import config, toolchain

SOURCE_EXT = (".c", ".s", ".S", ".ll")


def _fail(msg, code):
    print(f"xcc: {msg}", file=sys.stderr)
    return code


def main(argv):
    try:
        knobs = config.Knobs.from_env()
        tc = toolchain.Toolchain(knobs)
        if argv and argv[0] == "ar":
            tc.archive(argv[1:])
            return 0
        if argv and argv[0] == "relocatable":
            out = argv[argv.index("-o") + 1]
            objs = [a for i, a in enumerate(argv[1:], 1) if a != "-o" and argv[i - 1] != "-o"]
            tc.relocatable(out, objs)
            return 0
        return _drive(tc, argv)
    except toolchain.Unimplemented as e:
        return _fail(f"{e.what}: ONE_UNIMPLEMENTED", 99)
    except toolchain.ToolError as e:
        sys.stderr.write(e.output if e.output.endswith("\n") else e.output + "\n")
        return _fail(f"{os.path.basename(e.cmd[0])} failed", 1)
    except config.ConfigError as e:
        return _fail(str(e), 2)


def _drive(tc, argv):
    target, features, opt, mode, emit_ll = "linux", "int", "2", "link", False
    out = script = entry = None
    cflags, inputs, ldextra = [], [], []
    i = 0
    while i < len(argv):
        a = argv[i]
        nxt = argv[i + 1] if i + 1 < len(argv) else None
        if a == "--target":
            target, i = nxt, i + 1
        elif a.startswith("--target="):
            target = a.split("=", 1)[1]
        elif a == "--features":
            features, i = nxt, i + 1
        elif a in ("-c", "-S", "-E", "-fsyntax-only"):
            mode = a
        elif a in ("-emit-llvm", "--emit-llvm"):
            emit_ll = True
        elif a == "-o":
            out, i = nxt, i + 1
        elif a.startswith("-O"):
            opt = a[2:] or "1"
        elif a == "-T":
            script, i = nxt, i + 1
        elif a == "-e":
            entry, i = nxt, i + 1
        elif a in ("-I", "-D", "-U", "-isystem", "-include"):
            cflags += [a, nxt]
            i += 1
        elif a.startswith("-Wl,"):
            ldextra += a[4:].split(",")
        elif a.startswith("-"):
            cflags.append(a)
        else:
            inputs.append(a)
        i += 1
    if target not in toolchain.TRIPLE:
        raise config.ConfigError(f"unknown --target {target}")
    if features not in toolchain.FEATURE_LEVELS:
        raise config.ConfigError(f"unknown --features {features}")
    if not inputs:
        raise config.ConfigError("no input files")

    def default_out(src, ext):
        return os.path.splitext(os.path.basename(src))[0] + ext

    if mode == "-fsyntax-only":
        for src in inputs:
            toolchain.run_tool(tc.cmd("fe") + tc._fe_flags(target, features, cflags) + ["-fsyntax-only", src])
        return 0
    if mode == "-E":
        for src in inputs:
            tc.preprocess(src, out or "-", target, features, cflags)
        return 0
    if mode in ("-c", "-S"):
        if out and len(inputs) > 1:
            raise config.ConfigError("-o with multiple inputs")
        emit = "obj" if mode == "-c" else ("ll" if emit_ll else "asm")
        ext = {"obj": ".o", "asm": ".s", "ll": ".ll"}[emit]
        for src in inputs:
            dest = out or default_out(src, ext)
            # clang writes `-o -` to its stdout, which the tool runner captures.
            if dest == "-":
                fd, tmp_out = tempfile.mkstemp(prefix="xcc-", suffix=ext)
                os.close(fd)
                try:
                    tc.compile(src, tmp_out, target, features, opt, emit, cflags)
                    with open(tmp_out, encoding="utf-8", errors="replace") as f:
                        sys.stdout.write(f.read())
                finally:
                    if os.path.exists(tmp_out):
                        os.remove(tmp_out)
            else:
                tc.compile(src, dest, target, features, opt, emit, cflags)
        return 0
    with tempfile.TemporaryDirectory(prefix="xcc-") as tmp:
        objs = []
        for n, src in enumerate(inputs):
            if src.endswith(SOURCE_EXT):
                obj = os.path.join(tmp, f"{n}-{default_out(src, '.o')}")
                tc.compile(src, obj, target, features, opt, "obj", cflags)
                objs.append(obj)
            else:
                objs.append(src)
        tc.link(objs, out or "a.out", target, script, entry, ldextra)
    return 0
