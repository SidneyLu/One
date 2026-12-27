"""Tool discovery and replacement knobs (single source of truth for tests and builds)."""
import dataclasses
import json
import os
import shutil
import subprocess

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
BUILD = os.environ.get("BUILD", os.path.join(ROOT, "build"))
TESTS = os.path.join(ROOT, "tests")

# knob name -> (default, allowed values)
KNOBS = {
    "FE_IMPL": ("ref", ("ref", "one")),
    "OPT_IMPL": ("ref", ("ref", "one")),
    "LLC_IMPL": ("ref", ("ref", "one")),
    "MC_IMPL": ("ref", ("ref", "one")),
    "LD_IMPL": ("ref", ("ref", "one")),
    "LIBC_IMPL": ("ref", ("ref", "one")),
    "AR_IMPL": (None, ("ref", "one")),  # defaults to LD_IMPL
    "LLI_IMPL": ("ref", ("ref", "one")),
    "OBJDUMP_IMPL": ("ref", ("ref", "one")),
    "READELF_IMPL": ("ref", ("ref", "one")),
    "PLATFORM": ("qemu", ("qemu", "emu", "rtl")),
    "USER_RUN": ("qemu", ("qemu", "emu")),
    "GUI": ("off", ("off", "on", "headless")),
    "NET": ("user", ("user", "netsim", "off")),
    "SVE_VL": ("256", None),
}


class ConfigError(Exception):
    pass


@dataclasses.dataclass(frozen=True)
class Knobs:
    values: tuple  # sorted (name, value) pairs

    @staticmethod
    def from_env(env=None, overrides=None, ref=False):
        env = os.environ if env is None else env
        vals = {}
        for name, (default, allowed) in KNOBS.items():
            v = env.get(name, "").strip() or default
            vals[name] = v
        if ref:
            for name in vals:
                if name.endswith("_IMPL"):
                    vals[name] = "ref"
            vals["PLATFORM"] = "qemu"
            vals["USER_RUN"] = "qemu"
        for k, v in (overrides or {}).items():
            if k not in KNOBS:
                raise ConfigError(f"unknown knob {k}")
            vals[k] = str(v)
        if vals["AR_IMPL"] is None:
            vals["AR_IMPL"] = vals["LD_IMPL"]
        for name, (_, allowed) in KNOBS.items():
            if allowed and vals[name] not in allowed:
                raise ConfigError(f"{name}={vals[name]}: expected one of {', '.join(allowed)}")
        return Knobs(tuple(sorted(vals.items())))

    def __getitem__(self, name):
        return dict(self.values)[name]

    def as_dict(self):
        return dict(self.values)

    def with_overrides(self, overrides):
        d = self.as_dict()
        d.update({k: str(v) for k, v in overrides.items()})
        return Knobs.from_env(env={}, overrides=d)

    def is_ref(self, name):
        return self[name] == "ref"

    def tag(self, names):
        """Short string identifying the given knobs, used for artifact caching."""
        return "-".join(f"{n.split('_')[0].lower()}{self[n][0]}" for n in names)


def _which(name):
    return shutil.which(name)


def _llvm_version():
    forced = os.environ.get("LLVM_VERSION")
    if forced:
        return int(forced)
    for v in range(30, 13, -1):
        if os.path.exists(f"/usr/lib/llvm-{v}/bin/clang"):
            return v
    raise ConfigError("no clang found: run scripts/setup.sh")


class Tools:
    """Paths of reference tools and of your one-* tools."""

    def __init__(self):
        self.llvm_version = _llvm_version()
        lb = f"/usr/lib/llvm-{self.llvm_version}/bin"
        self.llvm_bin = lb

        def llvm(name):
            p = os.path.join(lb, name)
            return p if os.path.exists(p) else _which(f"{name}-{self.llvm_version}") or _which(name)

        self.clang = llvm("clang")
        self.opt = llvm("opt")
        self.llc = llvm("llc")
        self.lli = llvm("lli")
        self.llvm_mc = llvm("llvm-mc")
        self.ld_lld = llvm("ld.lld")
        self.llvm_objdump = llvm("llvm-objdump")
        self.llvm_readelf = llvm("llvm-readelf")
        self.llvm_ar = llvm("llvm-ar")
        self.llvm_objcopy = llvm("llvm-objcopy")
        self.llvm_tblgen = llvm("llvm-tblgen")
        self.filecheck = llvm("FileCheck")
        self.llvm_not = llvm("not")
        self.gnu_gcc = _which("aarch64-linux-gnu-gcc")
        self.gnu_as = _which("aarch64-linux-gnu-as")
        self.gnu_ld = _which("aarch64-linux-gnu-ld")
        self.gnu_objdump = _which("aarch64-linux-gnu-objdump")
        self.qemu_system = _which("qemu-system-aarch64")
        self.qemu_user = _which("qemu-aarch64")
        home = os.path.expanduser("~")
        self.verilator = next((p for p in (os.path.join(home, ".local/oss-cad-suite/bin/verilator"),
                                           os.path.join(home, ".local/verilator/bin/verilator"))
                               if os.path.exists(p)), None) or _which("verilator")
        # Your implementations
        self.one_bin = os.path.join(BUILD, "toolchain", "bin")
        self.one_emu = os.path.join(BUILD, "emu", "one-emu")
        self.one_cpu = os.path.join(BUILD, "rtl", "one-cpu-sim")
        self.libc_dir = os.path.join(BUILD, "libc")
        self.libc_include = os.path.join(ROOT, "toolchain", "libc", "include")
        self.kernel = os.path.join(BUILD, "os", "kernel.elf")
        self.fs_img = os.path.join(BUILD, "os", "fs.img")
        self.mkfs = os.path.join(BUILD, "os", "mkfs")

    def one(self, name):
        return os.path.join(self.one_bin, name)

    @property
    def opaque_flags(self):
        """LLVM 14 needs opaque pointers enabled explicitly; 15+ uses them by default."""
        return ["-opaque-pointers"] if self.llvm_version < 15 else []


_PROBE_CACHE = {}


def probe_implemented(cmd):
    """True when a tool exists and is not a placeholder (placeholders exit 99 / print ONE_UNIMPLEMENTED)."""
    key = tuple(cmd)
    if key in _PROBE_CACHE:
        return _PROBE_CACHE[key]
    exe = cmd[0]
    if not (os.path.isfile(exe) and os.access(exe, os.X_OK)):
        _PROBE_CACHE[key] = False
        return False
    try:
        p = subprocess.run(list(cmd), capture_output=True, text=True, timeout=30)
        ok = p.returncode != 99 and "ONE_UNIMPLEMENTED" not in (p.stdout + p.stderr)
    except (OSError, subprocess.TimeoutExpired):
        ok = False
    _PROBE_CACHE[key] = ok
    return ok


def print_config(knobs, tools):
    out = {"knobs": knobs.as_dict(), "llvm_version": tools.llvm_version}
    for k, v in sorted(vars(tools).items()):
        if isinstance(v, (str, type(None))):
            out[k] = v
    print(json.dumps(out, indent=2, ensure_ascii=False))
