"""netsim: learning switch, loss, delay and pcap output with fake nodes."""
import os
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sys.exit(subprocess.call([sys.executable, os.path.join(ROOT, "tools", "netsim"), "selftest"]))
