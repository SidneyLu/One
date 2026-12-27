"""netsim command line.

  python3 tools/netsim run topology.json [--no-boot]   start the switch and boot every OneOS node
  python3 tools/netsim selftest                        check switching, impairments and pcap with fake nodes

A "tap" node attaches the WSL Linux stack as a reference node. Create the TAP device once:
  sudo ip tuntap add dev onetap0 mode tap user $USER && sudo ip link set onetap0 up
and give it an address in the segment, e.g. sudo ip addr add 10.10.0.2/30 dev onetap0.
"""
import argparse
import os
import socket
import struct
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.dirname(HERE))

import netsim  # noqa: E402


def cmd_run(args):
    out = os.path.join(os.path.dirname(os.path.dirname(HERE)), "build", "netsim")
    switch, plan = netsim.start_topology(args.topology, out)
    procs = []
    print(f"netsim: segments up, pcap files in {out}")
    for node, info in plan.items():
        print(f"  {node}: ports {info['ports']} macs {info['macs']}")
        print("    /etc/net.conf: " + info["net_conf"].strip().replace("\n", "; "))
    if not args.no_boot:
        from onetest import config, platform  # noqa: E402
        knobs = config.Knobs.from_env()
        plat = platform.Platform(knobs)
        for node, info in plan.items():
            if info["type"] == "tap":
                continue
            cmd = plat.os_cmd(platform=info["platform"], net="netsim", netsim_ports=info["ports"], mac=info["macs"])
            log = open(os.path.join(out, f"{node}.log"), "w")
            procs.append(subprocess.Popen(cmd, stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT))
            print(f"  booted {node} (serial log: build/netsim/{node}.log)")
        print("note: the nodes boot from the shared build/os/fs.img; write each node's /etc/net.conf yourself, "
              "or use a net scenario test, which builds a private image per node")
    print("Ctrl-C to stop")
    try:
        while True:
            time.sleep(1)
    except KeyboardInterrupt:
        pass
    for p in procs:
        p.kill()
    switch.stop()
    return 0


def _frame(dst, src, payload=b"x" * 50):
    return dst + src + b"\x88\xb5" + payload


def cmd_selftest(args):
    """Fake nodes are plain UDP sockets standing in for QEMU instances."""
    out = "/tmp/netsim-selftest"
    sw = netsim.Switch()
    sw.add_segment(netsim.Segment("lan", {}, os.path.join(out, "lan.pcap")))
    sw.add_segment(netsim.Segment("lossy", {"loss": 0.5}))
    sw.add_segment(netsim.Segment("slow", {"delay_ms": 50}))
    nodes = {}
    for seg, names in (("lan", "abc"), ("lossy", "de"), ("slow", "fg")):
        for n in names:
            swp, nodep = netsim.free_udp_port(), netsim.free_udp_port()
            sw.attach(seg, n, swp, nodep)
            s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            s.bind(("127.0.0.1", nodep))
            s.settimeout(0.3)
            nodes[n] = (s, ("127.0.0.1", swp), bytes([0x52, 0x54, 0, 0, 0, ord(n)]))
    sw.start()

    def send(n, dst_mac, payload=b"x" * 50):
        s, swaddr, mac = nodes[n]
        s.sendto(_frame(dst_mac, mac, payload), swaddr)

    def recv(n):
        try:
            return nodes[n][0].recvfrom(65536)[0]
        except socket.timeout:
            return None

    failures = []
    send("a", netsim.BROADCAST)
    if recv("b") is None or recv("c") is None:
        failures.append("broadcast is not flooded")
    send("b", nodes["a"][2])
    if recv("a") is None:
        failures.append("unicast to a learned MAC is not delivered")
    if recv("c") is not None:
        failures.append("unicast to a learned MAC leaks to other ports")
    got = 0
    for i in range(200):
        send("d", netsim.BROADCAST, struct.pack("<I", i))
    deadline = time.time() + 2
    nodes["e"][0].settimeout(0.2)
    while time.time() < deadline:
        if recv("e") is not None:
            got += 1
    if not 60 <= got <= 140:
        failures.append(f"loss=0.5 delivered {got}/200 frames")
    t0 = time.time()
    send("f", netsim.BROADCAST)
    nodes["g"][0].settimeout(2)
    if recv("g") is None or time.time() - t0 < 0.045:
        failures.append("delay_ms=50 not applied")
    sw.stop()
    with open(os.path.join(out, "lan.pcap"), "rb") as f:
        data = f.read()
    if data[:4] != struct.pack("<I", 0xA1B2C3D4) or len(data) < 24 + 16 * 2:
        failures.append("pcap file malformed")
    for f in failures:
        print("FAIL:", f)
    print("netsim selftest:", "ok" if not failures else f"{len(failures)} failure(s)")
    return 1 if failures else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    p = sub.add_parser("run")
    p.add_argument("topology")
    p.add_argument("--no-boot", action="store_true")
    sub.add_parser("selftest")
    args = ap.parse_args()
    return cmd_run(args) if args.cmd == "run" else cmd_selftest(args)


if __name__ == "__main__":
    sys.exit(main())
