#!/usr/bin/env bash
# One environment self-check: tool versions plus real capability probes.
# Exit status is non-zero when a required check fails (warnings do not fail).
set -uo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
TMP=$(mktemp -d /tmp/one-doctor.XXXXXX)
trap 'rm -rf "$TMP"' EXIT
FAILS=0

ok()   { printf '  \033[1;32mOK  \033[0m %s\n' "$*"; }
warn() { printf '  \033[1;33mWARN\033[0m %s\n' "$*"; }
bad()  { printf '  \033[1;31mFAIL\033[0m %s\n' "$*"; FAILS=$((FAILS + 1)); }
section() { printf '\n\033[1m%s\033[0m\n' "$*"; }

llvm_version() {
  local v
  for v in 23 22 21 20 19 18 17 16 15 14; do
    if command -v "clang-$v" >/dev/null 2>&1; then echo "$v"; return; fi
  done
}

need() {  # need <label> <command...>
  local label=$1; shift
  if "$@" >/dev/null 2>&1; then ok "$label"; else bad "$label"; fi
}

section "Tools"
V=$(llvm_version)
if [[ -z "$V" ]]; then
  bad "clang not found"
else
  if [[ "$V" -ge 18 ]]; then ok "LLVM $V (clang-$V)"; else warn "LLVM $V only: run setup to get LLVM >= 18 (opaque pointers by default)"; fi
  LB=/usr/lib/llvm-$V/bin
  for t in clang opt llc lli llvm-mc llvm-objdump llvm-readelf llvm-ar llvm-objcopy FileCheck not count; do
    if [[ -x "$LB/$t" ]]; then ok "$t ($LB)"; else bad "$t missing in $LB"; fi
  done
  if [[ -x "$LB/ld.lld" ]]; then ok "ld.lld"; elif command -v ld.lld >/dev/null; then ok "ld.lld ($(command -v ld.lld))"; else bad "ld.lld missing (apt install lld-$V)"; fi
fi
need "qemu-system-aarch64" command -v qemu-system-aarch64
need "qemu-aarch64 (user mode)" command -v qemu-aarch64
need "aarch64-linux-gnu-gcc (glibc reference)" command -v aarch64-linux-gnu-gcc
need "aarch64-linux-gnu-as/ld/objdump" command -v aarch64-linux-gnu-objdump
if command -v gdb-multiarch >/dev/null; then ok "gdb-multiarch"; else warn "gdb-multiarch missing"; fi
need "make" command -v make
need "cmake" command -v cmake
need "ninja" command -v ninja
need "python3 >= 3.10" python3 -c 'import sys; sys.exit(sys.version_info < (3, 10))'
VERILATOR=""
for c in "$HOME/.local/oss-cad-suite/bin/verilator" "$HOME/.local/verilator/bin/verilator" "$(command -v verilator || true)"; do
  [[ -n "$c" && -x "$c" ]] && { VERILATOR=$c; break; }
done
if [[ -z "$VERILATOR" ]]; then
  bad "verilator not found (bash scripts/setup.sh --user)"
else
  VV=$("$VERILATOR" --version 2>/dev/null | head -1)
  if [[ "$VV" =~ ^Verilator\ ([0-9]+) ]] && [[ ${BASH_REMATCH[1]} -ge 5 ]]; then ok "$VV ($VERILATOR)"; else warn "$VV: Verilator 5 recommended"; fi
fi
if pkg-config --exists slirp 2>/dev/null; then ok "libslirp $(pkg-config --modversion slirp)"; else bad "libslirp-dev missing"; fi
if pkg-config --exists sdl2 2>/dev/null; then ok "SDL2 $(pkg-config --modversion sdl2)"; else bad "libsdl2-dev missing"; fi
if ls /usr/share/unifont/unifont.hex* >/dev/null 2>&1; then ok "Unifont"; else warn "Unifont missing (apt install unifont)"; fi
if ls /usr/share/consolefonts/*Terminus16* >/dev/null 2>&1; then ok "Terminus PSF font"; else warn "Terminus PSF font missing (apt install console-setup-linux)"; fi
if [[ -e /proc/sys/fs/binfmt_misc/qemu-aarch64 ]]; then ok "binfmt qemu-aarch64 (exec of AArch64 binaries)"; else warn "binfmt for qemu-aarch64 not registered"; fi
if [[ -n "${WAYLAND_DISPLAY:-}${DISPLAY:-}" ]]; then ok "display available (WSLg)"; else warn "no DISPLAY/WAYLAND_DISPLAY: GUI windows will not show"; fi

[[ -n "$V" ]] || { echo; echo "doctor: $FAILS failure(s)"; exit 1; }
LB=/usr/lib/llvm-$V/bin
LLD=$LB/ld.lld; [[ -x "$LLD" ]] || LLD=$(command -v ld.lld || command -v aarch64-linux-gnu-ld)

section "Capabilities"
# 1. SVE2 in user mode
cat > "$TMP/sve2.s" <<'EOF'
    .text
    .globl _start
_start:
    ptrue   p0.s
    mov     z0.s, #1
    mov     z1.s, #2
    sqadd   z0.s, p0/m, z0.s, z1.s
    uaddv   d2, p0, z0.s
    fmov    x3, d2
    cntw    x4
    add     x5, x4, x4, lsl #1
    cmp     x3, x5
    b.ne    1f
    mov     x0, #1
    adr     x1, msg
    mov     x2, #8
    mov     x8, #64
    svc     #0
    mov     x0, #0
    mov     x8, #93
    svc     #0
1:  mov     x0, #1
    mov     x8, #93
    svc     #0
msg: .ascii "sve2-ok\n"
EOF
if "$LB/llvm-mc" -triple=aarch64-linux-gnu -mattr=+sve2 -filetype=obj "$TMP/sve2.s" -o "$TMP/sve2.o" 2>"$TMP/err" \
   && "$LLD" -static -e _start "$TMP/sve2.o" -o "$TMP/sve2" 2>>"$TMP/err" \
   && [[ "$(qemu-aarch64 -cpu max "$TMP/sve2" 2>>"$TMP/err")" == "sve2-ok" ]]; then
  ok "SVE2 program runs on qemu-aarch64 -cpu max"
else
  bad "SVE2 user-mode probe: $(head -3 "$TMP/err")"
fi

# 2. Bare-metal semihosting on QEMU virt (output + exit code)
cat > "$TMP/bare.s" <<'EOF'
    .text
    .globl _start
_start:
    mov     x0, #4
    adr     x1, msg
    hlt     #0xf000
    adr     x1, block
    mov     x0, #0x18
    hlt     #0xf000
1:  b       1b
    .balign 8
block: .quad 0x20026, 7
msg: .asciz "baremetal-ok\n"
EOF
if "$LB/llvm-mc" -triple=aarch64-none-elf -filetype=obj "$TMP/bare.s" -o "$TMP/bare.o" 2>"$TMP/err" \
   && "$LLD" -Ttext=0x40080000 -e _start "$TMP/bare.o" -o "$TMP/bare.elf" 2>>"$TMP/err"; then
  out=$(timeout 20 qemu-system-aarch64 -M virt,gic-version=2 -cpu max -m 128M -display none -monitor none -serial none \
        -chardev stdio,id=sh0 -semihosting-config enable=on,target=native,chardev=sh0 -kernel "$TMP/bare.elf" 2>>"$TMP/err")
  rc=$?
  if [[ "$out" == "baremetal-ok" && $rc -eq 7 ]]; then ok "bare-metal semihosting on QEMU virt (output and exit code)"; else bad "bare-metal probe: out='$out' rc=$rc $(head -2 "$TMP/err")"; fi
else
  bad "bare-metal probe build: $(head -3 "$TMP/err")"
fi

# 3. virtio-gpu screendump and 4. slirp port forwarding, both through QMP
python3 - "$TMP" <<'EOF' && ok "virtio-gpu headless screendump via QMP" || bad "virtio-gpu screendump probe"
import json, os, socket, subprocess, sys, time
tmp = sys.argv[1]
sock, ppm = os.path.join(tmp, "qmp.sock"), os.path.join(tmp, "shot.ppm")
p = subprocess.Popen(["qemu-system-aarch64", "-M", "virt", "-cpu", "max", "-S", "-display", "none",
                      "-monitor", "none", "-serial", "none",
                      "-device", "virtio-gpu-device,xres=1024,yres=768",
                      "-qmp", f"unix:{sock},server=on,wait=off"],
                     stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
try:
    for _ in range(100):
        if os.path.exists(sock):
            break
        time.sleep(0.1)
    s = socket.socket(socket.AF_UNIX)
    s.connect(sock)
    f = s.makefile("rw")
    f.readline()
    for cmd in ({"execute": "qmp_capabilities"}, {"execute": "screendump", "arguments": {"filename": ppm}}):
        f.write(json.dumps(cmd) + "\n"); f.flush()
        while True:
            r = json.loads(f.readline())
            if "return" in r or "error" in r:
                break
        if "error" in r:
            sys.exit(1)
    f.write('{"execute": "quit"}\n'); f.flush()
    with open(ppm, "rb") as img:
        sys.exit(0 if img.read(2) == b"P6" else 1)
finally:
    try:
        p.wait(timeout=5)
    except subprocess.TimeoutExpired:
        p.kill()
EOF

python3 - <<'EOF' && ok "slirp user networking with host port forwarding" || bad "slirp probe"
import socket, subprocess, sys, time
port = 18000 + (int(time.time()) % 1000)
p = subprocess.Popen(["qemu-system-aarch64", "-M", "virt", "-cpu", "max", "-S", "-display", "none",
                      "-monitor", "none", "-serial", "none",
                      "-netdev", f"user,id=n0,hostfwd=tcp:127.0.0.1:{port}-:80",
                      "-device", "virtio-net-device,netdev=n0"],
                     stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
try:
    for _ in range(50):
        try:
            socket.create_connection(("127.0.0.1", port), timeout=1).close()
            sys.exit(0)
        except OSError:
            time.sleep(0.2)
    sys.exit(1)
finally:
    p.kill()
EOF

echo
if [[ $FAILS -eq 0 ]]; then
  printf '\033[1;32mdoctor: all required checks passed\033[0m\n'
else
  printf '\033[1;31mdoctor: %d required check(s) failed\033[0m\n' "$FAILS"
  exit 1
fi
