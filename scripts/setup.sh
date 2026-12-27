#!/usr/bin/env bash
# One environment setup for Ubuntu 22.04 (WSL2).
#
#   sudo bash scripts/setup.sh --system   apt packages and a recent LLVM (needs root)
#   bash scripts/setup.sh --user          HDL tools under ~/.local (no root)
#
# From Windows: ./one.ps1 setup  (runs both parts; the system part uses `wsl -u root`).
#
# Overrides:
#   LLVM_VERSION=20          install this LLVM version (default: newest available, >= 18)
#   LLVM_APT_MIRROR=URL      apt.llvm.org mirror (default: TUNA when Ubuntu already uses TUNA)
#   HDL_METHOD=oss-cad-suite|source|apt   how to get Verilator 5 (default: oss-cad-suite, falls back to source)
#   VERILATOR_TAG=v5.030     tag used by HDL_METHOD=source
set -euo pipefail

log()  { printf '\033[1;34m[setup]\033[0m %s\n' "$*"; }
warn() { printf '\033[1;33m[setup]\033[0m %s\n' "$*" >&2; }
die()  { printf '\033[1;31m[setup]\033[0m %s\n' "$*" >&2; exit 1; }

CURL=(curl -4 -fsSL --retry 3 --connect-timeout 30)

APT_PACKAGES=(
  build-essential git curl ca-certificates gnupg pkg-config python3 make cmake ninja-build
  gcc-aarch64-linux-gnu libc6-dev-arm64-cross binutils-aarch64-linux-gnu gdb-multiarch
  qemu-system-arm qemu-system-gui qemu-user qemu-user-binfmt qemu-utils
  lld libslirp-dev libsdl2-dev
  unifont console-setup-linux
  tcpdump socat
  iverilog gtkwave
  autoconf flex bison help2man perl ccache zlib1g-dev libfl-dev
)

llvm_mirror() {
  if [[ -n "${LLVM_APT_MIRROR:-}" ]]; then
    echo "$LLVM_APT_MIRROR"
  elif grep -qs 'tuna.tsinghua' /etc/apt/sources.list /etc/apt/sources.list.d/*.list; then
    echo "https://mirrors.tuna.tsinghua.edu.cn/llvm-apt"
  else
    echo "https://apt.llvm.org"
  fi
}

install_llvm() {
  local codename mirror v=""
  codename=$(. /etc/os-release && echo "$VERSION_CODENAME")
  mirror=$(llvm_mirror)
  if [[ -n "${LLVM_VERSION:-}" ]]; then
    v=$LLVM_VERSION
  else
    for cand in 23 22 21 20 19 18; do
      if command -v "clang-$cand" >/dev/null 2>&1; then v=$cand; break; fi
      log "probing LLVM $cand on $mirror"
      if "${CURL[@]}" --max-time 90 -o /dev/null "$mirror/$codename/dists/llvm-toolchain-$codename-$cand/Release"; then
        v=$cand; break
      fi
    done
  fi
  if [[ -z "$v" ]]; then
    warn "no LLVM >= 18 found on $mirror; keeping the distro LLVM 14 (needs -opaque-pointers)"
    return 0
  fi
  if command -v "clang-$v" >/dev/null 2>&1 && [[ -x "/usr/lib/llvm-$v/bin/FileCheck" ]] \
     && command -v "ld.lld-$v" >/dev/null 2>&1; then
    log "LLVM $v already installed"
    return 0
  fi
  log "installing LLVM $v from $mirror"
  if ! "${CURL[@]}" --max-time 120 "$mirror/llvm-snapshot.gpg.key" -o /etc/apt/trusted.gpg.d/apt.llvm.org.asc; then
    "${CURL[@]}" --max-time 120 https://apt.llvm.org/llvm-snapshot.gpg.key -o /etc/apt/trusted.gpg.d/apt.llvm.org.asc
  fi
  echo "deb $mirror/$codename/ llvm-toolchain-$codename-$v main" > "/etc/apt/sources.list.d/llvm-$v.list"
  apt-get update -o Acquire::ForceIPv4=true
  apt-get install -y -o Acquire::ForceIPv4=true "clang-$v" "lld-$v" "llvm-$v" "llvm-$v-tools"
}

system_part() {
  [[ $(id -u) -eq 0 ]] || die "--system needs root: sudo bash scripts/setup.sh --system"
  export DEBIAN_FRONTEND=noninteractive
  log "apt-get install (${#APT_PACKAGES[@]} packages)"
  apt-get update -o Acquire::ForceIPv4=true
  apt-get install -y -o Acquire::ForceIPv4=true "${APT_PACKAGES[@]}"
  install_llvm
  log "system part done"
}

verilator_major() {
  local bin=$1
  "$bin" --version 2>/dev/null | sed -n 's/^Verilator \([0-9]*\)\..*/\1/p'
}

find_verilator() {
  local c
  for c in "$HOME/.local/oss-cad-suite/bin/verilator" "$HOME/.local/verilator/bin/verilator" "$(command -v verilator || true)"; do
    if [[ -n "$c" && -x "$c" ]] && [[ "$(verilator_major "$c")" -ge 5 ]] 2>/dev/null; then
      echo "$c"; return 0
    fi
  done
  return 1
}

install_oss_cad_suite() {
  local api url tgz="$HOME/.cache/one/oss-cad-suite.tgz"
  mkdir -p "$HOME/.local" "$HOME/.cache/one"
  log "querying the latest OSS CAD Suite release"
  api=$("${CURL[@]}" --max-time 120 https://api.github.com/repos/YosysHQ/oss-cad-suite-build/releases/latest) || return 1
  url=$(printf '%s' "$api" | python3 -c '
import json, sys
d = json.load(sys.stdin)
print(next(a["browser_download_url"] for a in d["assets"]
           if a["name"].startswith("oss-cad-suite-linux-x64-") and a["name"].endswith(".tgz")))') || return 1
  log "downloading $url (several hundred MB)"
  curl -4 -fL --retry 3 --connect-timeout 30 -o "$tgz" "$url" || return 1
  rm -rf "$HOME/.local/oss-cad-suite"
  tar -xzf "$tgz" -C "$HOME/.local"
  rm -f "$tgz"
  [[ -x "$HOME/.local/oss-cad-suite/bin/verilator" ]]
}

install_verilator_source() {
  local tag=${VERILATOR_TAG:-v5.030} src="$HOME/.cache/one/verilator-src" prefix="$HOME/.local/verilator"
  log "building Verilator $tag from source into $prefix"
  rm -rf "$src"
  git clone --depth 1 --branch "$tag" https://github.com/verilator/verilator "$src"
  (cd "$src" && autoconf && ./configure --prefix="$prefix" && make -j"$(nproc)" && make install)
  rm -rf "$src"
}

user_part() {
  [[ $(id -u) -ne 0 ]] || warn "--user is meant for your normal account (tools go to ~/.local)"
  local v
  if v=$(find_verilator); then
    log "Verilator 5 found: $v"
  else
    case "${HDL_METHOD:-oss-cad-suite}" in
      oss-cad-suite) install_oss_cad_suite || { warn "OSS CAD Suite download failed, building Verilator from source"; install_verilator_source; } ;;
      source) install_verilator_source ;;
      apt) warn "HDL_METHOD=apt: using the distro Verilator 4.038 (old, some RTL labs may not work)" ;;
      *) die "unknown HDL_METHOD=${HDL_METHOD}" ;;
    esac
  fi
  log "user part done; run 'bash scripts/doctor.sh' to verify"
}

case "${1:-}" in
  --system) system_part ;;
  --user) user_part ;;
  *) echo "usage: sudo bash scripts/setup.sh --system && bash scripts/setup.sh --user"; exit 2 ;;
esac
