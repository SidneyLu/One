"""netsim: a UDP-based virtual Ethernet for QEMU / one-emu nodes (docs/spec/net.md §2).

Each node interface talks to one "switch port" (a UDP socket); every datagram carries
exactly one Ethernet frame. Each segment is a learning switch that applies impairments
(loss, delay, jitter, reorder, duplication, rate limit) to frames it delivers, and writes
a pcap file.
"""
import heapq
import http.server
import json
import os
import random
import selectors
import socket
import struct
import threading
import time
import urllib.request

BROADCAST = b"\xff" * 6


class Pcap:
    def __init__(self, path):
        os.makedirs(os.path.dirname(path) or ".", exist_ok=True)
        self.f = open(path, "wb")
        self.f.write(struct.pack("<IHHiIII", 0xA1B2C3D4, 2, 4, 0, 0, 65535, 1))
        self.lock = threading.Lock()

    def write(self, frame):
        t = time.time()
        with self.lock:
            self.f.write(struct.pack("<IIII", int(t), int((t % 1) * 1e6), len(frame), len(frame)) + frame)
            self.f.flush()

    def close(self):
        self.f.close()


class Port:
    """One node interface attached to a segment."""

    def __init__(self, segment, name, sw_port, node_port):
        self.segment, self.name = segment, name
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock.bind(("127.0.0.1", sw_port))
        self.sock.setblocking(False)
        self.peer = ("127.0.0.1", node_port)
        self.tokens, self.last = 0.0, time.time()

    def deliver(self, frame):
        try:
            self.sock.sendto(frame, self.peer)
        except OSError:
            pass  # node not running yet


class Segment:
    def __init__(self, name, params, pcap_path=None, seed=1):
        self.name, self.p = name, params
        self.ports, self.macs = [], {}
        self.pcap = Pcap(pcap_path) if pcap_path else None
        self.rng = random.Random(seed)
        self.stats = {"frames": 0, "dropped": 0}

    def receive(self, src, frame, sched):
        if len(frame) < 14:
            return
        self.stats["frames"] += 1
        if self.pcap:
            self.pcap.write(frame)
        dst, srcmac = frame[0:6], frame[6:12]
        self.macs[srcmac] = src
        if dst != BROADCAST and not dst[0] & 1 and dst in self.macs:
            targets = [self.macs[dst]]
        else:
            targets = [p for p in self.ports if p is not src]
        for t in targets:
            self._impair(t, frame, sched)

    def _impair(self, port, frame, sched):
        p, rng = self.p, self.rng
        if rng.random() < p.get("loss", 0.0):
            self.stats["dropped"] += 1
            return
        delay = p.get("delay_ms", 0) + rng.uniform(0, p.get("jitter_ms", 0))
        if rng.random() < p.get("reorder", 0.0):
            delay += rng.uniform(1, 10 + 2 * p.get("delay_ms", 0))
        rate = p.get("rate_kbps")
        if rate:
            now = time.time()
            bps = rate * 1000 / 8
            port.tokens = min(bps * 0.05, port.tokens + (now - port.last) * bps)
            port.last = now
            port.tokens -= len(frame)
            if port.tokens < 0:
                delay += -port.tokens / bps * 1000
        copies = 2 if rng.random() < p.get("dup", 0.0) else 1
        for _ in range(copies):
            sched(delay / 1000, port, frame)


class Switch:
    """Runs all segments in one thread."""

    def __init__(self):
        self.sel = selectors.DefaultSelector()
        self.segments = {}
        self.queue, self.seq = [], 0
        self.running = False
        self.lock = threading.Lock()

    def add_segment(self, seg):
        self.segments[seg.name] = seg

    def attach(self, seg_name, name, sw_port, node_port):
        seg = self.segments[seg_name]
        port = Port(seg, name, sw_port, node_port)
        seg.ports.append(port)
        self.sel.register(port.sock, selectors.EVENT_READ, port)
        return port

    def _sched(self, delay, port, frame):
        with self.lock:
            self.seq += 1
            heapq.heappush(self.queue, (time.time() + delay, self.seq, port, frame))

    def loop(self):
        self.running = True
        while self.running:
            timeout = 0.05
            with self.lock:
                if self.queue:
                    timeout = max(0.0, min(timeout, self.queue[0][0] - time.time()))
            for key, _ in self.sel.select(timeout):
                port = key.data
                try:
                    frame, _ = port.sock.recvfrom(65536)
                except OSError:
                    continue
                port.segment.receive(port, frame, self._sched)
            now = time.time()
            while True:
                with self.lock:
                    if not self.queue or self.queue[0][0] > now:
                        break
                    _, _, port, frame = heapq.heappop(self.queue)
                port.deliver(frame)

    def start(self):
        self.thread = threading.Thread(target=self.loop, daemon=True)
        self.thread.start()
        return self

    def stop(self):
        self.running = False
        if hasattr(self, "thread"):
            self.thread.join(timeout=2)
        for seg in self.segments.values():
            if seg.pcap:
                seg.pcap.close()


class TapBridge:
    """Connects an existing TAP device (the WSL Linux stack) to a switch port, acting as a node."""

    TUNSETIFF, IFF_TAP, IFF_NO_PI = 0x400454CA, 0x0002, 0x1000

    def __init__(self, dev, sw_port, node_port):
        import fcntl
        self.fd = os.open("/dev/net/tun", os.O_RDWR)
        fcntl.ioctl(self.fd, self.TUNSETIFF, struct.pack("16sH", dev.encode(), self.IFF_TAP | self.IFF_NO_PI))
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock.bind(("127.0.0.1", node_port))
        self.sw = ("127.0.0.1", sw_port)
        for target in (self._tap_to_switch, self._switch_to_tap):
            threading.Thread(target=target, daemon=True).start()

    def _tap_to_switch(self):
        while True:
            self.sock.sendto(os.read(self.fd, 65536), self.sw)

    def _switch_to_tap(self):
        while True:
            os.write(self.fd, self.sock.recv(65536))


def free_udp_port():
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.bind(("127.0.0.1", 0))
    port = s.getsockname()[1]
    s.close()
    return port


def start_topology(path, outdir):
    """Start the switch for a topology file; returns (switch, plan) where plan[node] has
    platform, ports [(switch_port, node_port), ...], macs and the /etc/net.conf text."""
    with open(path, encoding="utf-8") as f:
        topo = json.load(f)
    sw = Switch()
    pcap_base = topo.get("pcap")
    for name, params in topo["segments"].items():
        pcap = os.path.join(outdir, f"{os.path.basename(pcap_base) if pcap_base else 'capture'}-{name}.pcap")
        sw.add_segment(Segment(name, params, pcap))
    plan = {}
    for n, (node, info) in enumerate(sorted(topo["nodes"].items()), 1):
        ports, macs, conf = [], [], []
        for i, iface in enumerate(info["ifs"]):
            sw_port, node_port = free_udp_port(), free_udp_port()
            sw.attach(iface["segment"], f"{node}.if{i}", sw_port, node_port)
            ports.append((sw_port, node_port))
            macs.append(f"52:54:00:00:{n:02x}:{i:02x}")
            if "addr" in iface:
                conf.append(f"if{i} addr {iface['addr']}")
            if "gateway" in iface:
                conf.append(f"if{i} gateway {iface['gateway']}")
        for line in info.get("extra", []):
            conf.append(line)
        plan[node] = {"platform": info.get("platform"), "type": info.get("type", "vm"), "ports": ports,
                      "macs": macs, "net_conf": "\n".join(conf) + "\n"}
        if info.get("type") == "tap":
            plan[node]["bridge"] = TapBridge(info.get("dev", "onetap0"), *ports[0])
    return sw.start(), plan


class _QuietHandler(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass


class HostActions:
    """Host-side steps of network scenarios (docs: tests/net/README.md)."""

    def __init__(self):
        self.servers = []

    def do(self, step):
        kind = step["host"]
        try:
            if kind == "serve_http":
                handler = lambda *a, **kw: _QuietHandler(*a, directory=step["dir"], **kw)  # noqa: E731
                srv = http.server.ThreadingHTTPServer(("127.0.0.1", step["port"]), handler)
                threading.Thread(target=srv.serve_forever, daemon=True).start()
                self.servers.append(srv)
                return True, ""
            if kind == "http_get":
                body = urllib.request.urlopen(step["url"], timeout=step.get("timeout", 10)).read().decode("utf-8", "replace")
                ok = step.get("expect") is None or step["expect"] in body
                return ok, "" if ok else f"{step['url']}: body does not contain {step['expect']!r}"
            if kind == "tcp_echo":
                with socket.create_connection(("127.0.0.1", step["port"]), timeout=step.get("timeout", 10)) as s:
                    s.sendall(step["data"].encode())
                    got = s.recv(65536).decode("utf-8", "replace")
                ok = step.get("expect", step["data"]) in got
                return ok, "" if ok else f"tcp_echo: got {got!r}"
        except OSError as e:
            return False, f"{kind}: {e}"
        return False, f"unknown host action {kind}"
