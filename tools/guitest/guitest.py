"""guitest: drive a VM through QMP (docs/spec/qmp.md) and run GUI scenarios (docs/spec/gui-test-hooks.md)."""
import json
import os
import socket
import time

SCREEN_W, SCREEN_H = 1024, 768

# character -> (qcode, needs shift)
CHAR_KEYS = {c: (c, False) for c in "abcdefghijklmnopqrstuvwxyz0123456789"}
CHAR_KEYS.update({c.upper(): (c, True) for c in "abcdefghijklmnopqrstuvwxyz"})
CHAR_KEYS.update({" ": ("spc", False), "\n": ("ret", False), "\t": ("tab", False)})
for plain, shifted, code in (("-", "_", "minus"), ("=", "+", "equal"), ("[", "{", "bracket_left"),
                             ("]", "}", "bracket_right"), ("\\", "|", "backslash"), (";", ":", "semicolon"),
                             ("'", '"', "apostrophe"), (",", "<", "comma"), (".", ">", "dot"), ("/", "?", "slash"),
                             ("`", "~", "grave_accent")):
    CHAR_KEYS[plain], CHAR_KEYS[shifted] = (code, False), (code, True)
for digit, sym in zip("1234567890", "!@#$%^&*()"):
    CHAR_KEYS[sym] = (digit, True)
MODIFIERS = {"ctrl": "ctrl", "alt": "alt", "shift": "shift", "super": "meta_l", "meta": "meta_l"}


class QMP:
    def __init__(self, path, timeout=30):
        deadline = time.time() + timeout
        while True:
            try:
                self.sock = socket.socket(socket.AF_UNIX)
                self.sock.connect(path)
                break
            except OSError:
                if time.time() > deadline:
                    raise
                time.sleep(0.2)
        self.f = self.sock.makefile("rw")
        json.loads(self.f.readline())  # greeting
        self.cmd("qmp_capabilities")

    def cmd(self, name, args=None):
        msg = {"execute": name}
        if args is not None:
            msg["arguments"] = args
        self.f.write(json.dumps(msg) + "\n")
        self.f.flush()
        while True:
            reply = json.loads(self.f.readline())
            if "return" in reply:
                return reply["return"]
            if "error" in reply:
                raise RuntimeError(f"QMP {name}: {reply['error'].get('desc')}")

    def screendump(self, path):
        self.cmd("screendump", {"filename": os.path.abspath(path)})

    def send(self, events):
        self.cmd("input-send-event", {"events": events})

    def key(self, qcode, down):
        self.send([{"type": "key", "data": {"down": down, "key": {"type": "qcode", "data": qcode}}}])

    def combo(self, spec):
        """Press a combination such as "ctrl-alt-t" or "ret"."""
        parts = spec.split("-")
        keys = [MODIFIERS.get(p, p) for p in parts]
        for k in keys:
            self.key(k, True)
        for k in reversed(keys):
            self.key(k, False)

    def type_text(self, text, delay=0.02):
        for ch in text:
            code, shift = CHAR_KEYS[ch]
            if shift:
                self.key("shift", True)
            self.key(code, True)
            self.key(code, False)
            if shift:
                self.key("shift", False)
            time.sleep(delay)

    @staticmethod
    def _abs(x, y):
        return [{"type": "abs", "data": {"axis": "x", "value": round(x * 32767 / (SCREEN_W - 1))}},
                {"type": "abs", "data": {"axis": "y", "value": round(y * 32767 / (SCREEN_H - 1))}}]

    def move(self, x, y):
        self.send(self._abs(x, y))

    def click(self, x, y, button="left"):
        self.send(self._abs(x, y) + [{"type": "btn", "data": {"down": True, "button": button}}])
        self.send([{"type": "btn", "data": {"down": False, "button": button}}])

    def drag(self, start, end, steps=10, button="left"):
        self.send(self._abs(*start) + [{"type": "btn", "data": {"down": True, "button": button}}])
        for i in range(1, steps + 1):
            self.move(start[0] + (end[0] - start[0]) * i / steps, start[1] + (end[1] - start[1]) * i / steps)
            time.sleep(0.02)
        self.send([{"type": "btn", "data": {"down": False, "button": button}}])

    def close(self):
        try:
            self.sock.close()
        except OSError:
            pass


def read_ppm(path):
    with open(path, "rb") as f:
        data = f.read()
    fields, pos = [], 0
    while len(fields) < 4:
        while data[pos:pos + 1].isspace():
            pos += 1
        if data[pos:pos + 1] == b"#":
            pos = data.index(b"\n", pos) + 1
            continue
        end = pos
        while not data[end:end + 1].isspace():
            end += 1
        fields.append(data[pos:end])
        pos = end
    if fields[0] != b"P6" or int(fields[3]) != 255:
        raise ValueError(f"{path}: not an 8-bit binary PPM")
    w, h = int(fields[1]), int(fields[2])
    return w, h, data[pos + 1:pos + 1 + w * h * 3]


def diff_fraction(a, b, masks=()):
    """Fraction of differing pixels between two PPM files, ignoring masked rectangles."""
    wa, ha, pa = read_ppm(a)
    wb, hb, pb = read_ppm(b)
    if (wa, ha) != (wb, hb):
        return 1.0
    masked = bytearray(wa * ha)
    for x, y, w, h in masks:
        for yy in range(max(0, y), min(ha, y + h)):
            masked[yy * wa + max(0, x):yy * wa + min(wa, x + w)] = b"\1" * (min(wa, x + w) - max(0, x))
    counted = diff = 0
    for i in range(wa * ha):
        if masked[i]:
            continue
        counted += 1
        if pa[3 * i:3 * i + 3] != pb[3 * i:3 * i + 3]:
            diff += 1
    return diff / max(1, counted)


def run_steps(spec, serial, qmp, baseline_dir, shots_dir, record=False):
    """Execute a scenario. `serial` provides wait(regex, timeout, start) and buf (see onetest.oneos.Session)."""
    cursor = 0
    os.makedirs(shots_dir, exist_ok=True)
    default_timeout = spec.get("timeout", 120)
    for i, step in enumerate(spec["steps"], 1):
        where = f"step {i} {json.dumps(step, ensure_ascii=False)}"
        if "wait" in step:
            m = serial.wait(step["wait"], step.get("timeout", default_timeout), cursor)
            cursor = m.end()
        elif "send" in step:  # text for the serial console (the shell), e.g. to start a test program
            serial.send(step["send"])
        elif "type" in step:
            qmp.type_text(step["type"])
        elif "key" in step:
            qmp.combo(step["key"])
        elif "click" in step:
            qmp.click(*step["click"], button=step.get("button", "left"))
        elif "drag" in step:
            qmp.drag(*step["drag"])
        elif "move" in step:
            qmp.move(*step["move"])
        elif "sleep" in step:
            time.sleep(step["sleep"] / 1000)
        elif "screenshot" in step:
            name = f"{spec['name']}-{step['screenshot']}.ppm"
            shot = os.path.join(shots_dir, name)
            qmp.screendump(shot)
            time.sleep(0.2)
            base = os.path.join(baseline_dir, name)
            if record:
                os.makedirs(baseline_dir, exist_ok=True)
                with open(shot, "rb") as src, open(base, "wb") as dst:
                    dst.write(src.read())
            elif os.path.exists(base):
                frac = diff_fraction(shot, base, step.get("mask", []))
                if frac > step.get("tolerance", 0.0):
                    return False, f"{where}: {frac:.2%} of pixels differ from the baseline (screenshot: {shot})"
        else:
            return False, f"{where}: unknown step"
    return True, ""
