"""guitest against real QEMU: QMP handshake, screendump, PPM comparison and input events."""
import os
import subprocess
import sys
import tempfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "tools", "guitest"))
import guitest  # noqa: E402

tmp = tempfile.mkdtemp(prefix="guitest-")
sock = os.path.join(tmp, "qmp.sock")
qemu = subprocess.Popen(["qemu-system-aarch64", "-M", "virt", "-cpu", "max", "-S", "-display", "none",
                         "-monitor", "none", "-serial", "none", "-global", "virtio-mmio.force-legacy=false",
                         "-device", "virtio-gpu-device,xres=1024,yres=768,bus=virtio-mmio-bus.2",
                         "-device", "virtio-keyboard-device,bus=virtio-mmio-bus.3",
                         "-device", "virtio-tablet-device,bus=virtio-mmio-bus.4",
                         "-qmp", f"unix:{sock},server=on,wait=off"],
                        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
try:
    q = guitest.QMP(sock)
    a, b = os.path.join(tmp, "a.ppm"), os.path.join(tmp, "b.ppm")
    q.screendump(a)
    q.screendump(b)
    w, h, _ = guitest.read_ppm(a)
    assert w > 0 and h > 0, "empty screenshot"
    assert guitest.diff_fraction(a, b) == 0.0, "two screenshots of a paused VM differ"
    assert guitest.diff_fraction(a, b, [(0, 0, 10, 10)]) == 0.0
    q.cmd("cont")  # QEMU only accepts input events while the VM runs
    q.combo("ctrl-alt-t")
    q.type_text("Hello, One!\n")
    q.click(512, 384)
    q.drag((10, 10), (100, 100), steps=3)
    q.cmd("quit")
    print(f"guitest: screendump {w}x{h}, input events accepted")
finally:
    try:
        qemu.wait(timeout=10)
    except subprocess.TimeoutExpired:
        qemu.kill()
