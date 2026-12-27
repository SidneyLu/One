"""The serial-shell protocol used to run tests inside OneOS, checked against a fake shell."""
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "tools"))
from onetest import oneos  # noqa: E402

FAKE_SHELL = r'''
import sys
sys.stdout.write("OneOS booting...\n$ ")
sys.stdout.flush()
for line in sys.stdin:
    line = line.rstrip("\n")
    sys.stdout.write(line + "\r\n")          # a terminal echoes the command line (with ONLCR)
    if line == "poweroff":
        break
    rc = 0
    for part in (p.strip() for p in line.split(";")):
        if part.startswith("echo "):
            sys.stdout.write(part[5:].strip().strip('"').replace("$?", str(rc)) + "\r\n")
            rc = 0
        elif part.startswith("cd "):
            rc = 0
        elif part == "./prog":
            sys.stdout.write("line1\r\nline2\r\n")
            rc = 3
        elif part == "./partial":
            sys.stdout.write("no newline")
            rc = 0
        elif part == "false":
            rc = 1
    sys.stdout.write("$ ")
    sys.stdout.flush()
'''

s = oneos.Session([sys.executable, "-u", "-c", FAKE_SHELL])
try:
    s.wait_prompt(10)
    assert s.run("cd /test; ./prog", 10) == ("line1\nline2\n", 3)
    assert s.run("false", 10) == ("", 1)
    assert s.run("./partial", 10) == ("no newline", 0)
finally:
    s.close()
print("oneos session protocol: ok")
