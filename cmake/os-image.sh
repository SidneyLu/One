#!/bin/bash
# Stage the OneOS rootfs and, once mkfs is real, pack build/os/fs.img.
set -euo pipefail
ART=$1
ROOT=$2
ROOTFS="$ART/os/rootfs"
mkdir -p "$ROOTFS/etc" "$ROOTFS/share/fonts"
zcat /usr/share/consolefonts/Uni2-Terminus16.psf.gz > "$ROOTFS/share/fonts/terminus16.psf" 2>/dev/null || true
zcat /usr/share/unifont/unifont.hex.gz > "$ROOTFS/share/fonts/unifont.hex" 2>/dev/null || true
if [[ -d "$ROOT/os/rootfs-overlay" ]]; then
    cp -rf "$ROOT/os/rootfs-overlay/." "$ROOTFS/"
fi
if "$ART/os/mkfs" --version >/dev/null 2>&1; then
    "$ART/os/mkfs" -o "$ART/os/fs.img" --size 64M "$ROOTFS"
else
    echo "OneOS image: mkfs not implemented yet (docs/labs/os/os-07.md), skipping"
fi
