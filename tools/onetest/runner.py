"""Test discovery and execution."""
import concurrent.futures
import fnmatch
import json
import os
import re
import subprocess
import sys
import time
import traceback

from . import config, formats, toolchain
from .formats import FAIL, PASS, SKIP, TODO

NEVER_SEARCH = {"Inputs", "common", "rt", "baseline", "www", "topologies", "__pycache__"}
COLORS = {PASS: "\033[32m", FAIL: "\033[31m", TODO: "\033[33m", SKIP: "\033[36m"}


class Test:
    def __init__(self, tid, path, cfg):
        self.id, self.path, self.cfg = tid, path, cfg
        base = path[:-len(os.path.splitext(path)[1])] if os.path.isfile(path) else path
        self.expected_path = base + ".expected"

    @property
    def suite(self):
        return self.id.split("/")[0]


def _load_cfg(dirpath, cache):
    if dirpath in cache:
        return cache[dirpath]
    parent = os.path.dirname(dirpath)
    cfg = dict(_load_cfg(parent, cache)) if dirpath != config.TESTS and dirpath.startswith(config.TESTS) else {}
    f = os.path.join(dirpath, "onetest.json")
    if os.path.exists(f):
        with open(f, encoding="utf-8") as fh:
            cfg.update(json.load(fh))
    cache[dirpath] = cfg
    return cfg


def discover(suite=None, pattern=None):
    root = os.path.join(config.TESTS, suite) if suite else config.TESTS
    if not os.path.exists(root):
        if suite is None:
            return []
        raise config.ConfigError(f"no such suite: tests/{suite}")
    cache, tests = {}, []
    if os.path.isfile(root):
        cfg = _load_cfg(os.path.dirname(root), cache)
        tests.append(Test(os.path.relpath(root, config.TESTS).replace(os.sep, "/"), root, cfg))
        return tests
    for dirpath, dirnames, filenames in os.walk(root):
        dirnames[:] = sorted(d for d in dirnames if d not in NEVER_SEARCH and not d.startswith("."))
        cfg = _load_cfg(dirpath, cache)
        fmt = cfg.get("format")
        if not fmt:
            continue
        excludes = cfg.get("exclude", [])
        rel_dir = os.path.relpath(dirpath, config.TESTS).replace(os.sep, "/")
        if cfg.get("unit") == "dir":
            for d in list(dirnames):
                tests.append(Test(f"{rel_dir}/{d}", os.path.join(dirpath, d), cfg))
            dirnames[:] = []
            continue
        suffixes = cfg.get("suffixes", formats.DEFAULT_SUFFIXES[fmt])
        for name in sorted(filenames):
            if name.startswith(".") or name in ("onetest.json", "README.md") or not name.endswith(tuple(suffixes)):
                continue
            tid = f"{rel_dir}/{name}"
            if any(fnmatch.fnmatch(tid, e) for e in excludes):
                continue
            tests.append(Test(tid, os.path.join(dirpath, name), cfg))
    if pattern:
        rx = re.compile(pattern)
        tests = [t for t in tests if rx.search(t.id)]
    return tests


def run_one(ctx, test):
    t0 = time.time()
    try:
        requires = test.cfg.get("requires", [])
        missing = [r for r in requires if not formats._capability(ctx, r)]
        if missing:
            r = formats.Result(SKIP, f"requires {', '.join(missing)}")
        else:
            r = formats.FORMATS[test.cfg["format"]](ctx, test)
    except toolchain.Unimplemented as e:
        r = formats.Result(TODO, f"{e.what} not implemented yet")
    except toolchain.ToolError as e:
        r = formats.Result(FAIL, f"build failed: {os.path.basename(e.cmd[0])}", e.output)
    except config.ConfigError as e:
        r = formats.Result(SKIP, str(e))
    except subprocess.TimeoutExpired:
        r = formats.Result(FAIL, "timeout")
    except Exception as e:  # noqa: BLE001 - report infrastructure bugs as failures
        r = formats.Result(FAIL, f"internal error: {e!r}", traceback.format_exc())
    r.duration = time.time() - t0
    return r


def run_tests(tests, ctx, jobs=8, verbose=False, quiet=False, label=""):
    results = {}
    tty = sys.stdout.isatty()
    with concurrent.futures.ThreadPoolExecutor(max_workers=max(1, jobs)) as ex:
        futures = {ex.submit(run_one, ctx, t): t for t in tests}
        for fut in concurrent.futures.as_completed(futures):
            t = futures[fut]
            r = fut.result()
            results[t.id] = r
            if quiet:
                continue
            if r.status == PASS and not verbose:
                if tty:
                    print(f"\r\033[K{len(results)}/{len(tests)} {t.id}", end="", flush=True)
                continue
            color = COLORS[r.status] if tty else ""
            reset = "\033[0m" if tty else ""
            print(f"\r\033[K{color}{r.status:4}{reset} {t.id}  {r.message}" if tty else f"{r.status:4} {t.id}  {r.message}")
            if r.status == FAIL and (verbose or len(tests) == 1) and r.output:
                print("    " + r.output[-3000:].replace("\n", "\n    "))
    if not quiet:
        if tty:
            print("\r\033[K", end="")
        counts = {s: sum(1 for r in results.values() if r.status == s) for s in (PASS, FAIL, TODO, SKIP)}
        total = sum(counts.values())
        print(f"{label}{total} tests: " + ", ".join(f"{counts[s]} {s.lower()}" for s in (PASS, FAIL, TODO, SKIP) if counts[s]))
    return results


def _context(args, overrides=None, record=False):
    knobs = config.Knobs.from_env(ref=getattr(args, "ref", False), overrides=overrides)
    return formats.Context(knobs, ref_mode=getattr(args, "ref", False), record=record)


def main(args):
    record = os.environ.get("RECORD") == "1" or getattr(args, "record", False)
    if args.lab:
        from . import labs
        res = labs.run_lab(args.lab, jobs=args.jobs, verbose=args.verbose, ref=args.ref)
        return 0 if all(r.status in (PASS, SKIP) for r in res.values()) else 1
    if not (args.all or args.suite or args.filter):
        print("onetest run: give --lab ID, --suite NAME, --filter REGEX or --all")
        return 2
    tests = discover(None if args.all else args.suite, args.filter)
    ctx = _context(args, record=record)
    res = run_tests(tests, ctx, args.jobs, args.verbose)
    failed = [t for t, r in res.items() if r.status == FAIL]
    return 1 if failed else 0


def list_tests(args):
    for t in discover(None if args.all else args.suite, args.filter):
        print(f"{t.cfg.get('format', '?'):12} {t.id}")
    return 0


GENERATORS = {  # suite -> generator commands: a script under tools/gen and test directories it updates
    "isa": [["gen_isa.py"]],
    "mc": [["gen_mc.py"], ["autocheck.py", "mc"]],
    "objdump": [["gen_mc.py"], ["autocheck.py", "objdump"]],
    "readelf": [["autocheck.py", "readelf"]],
    "tblgen": [["autocheck.py", "tblgen"]],
    "link": [["autocheck.py", "link"]],
    "emu": [["gen_emu_trace.py"]],
    "ir": [["gen_ir.py"]],
    "cc": [["autocheck.py", "cc/diag"], ["gen_cc_reports.py"]],
}


def golden(args):
    gen_dir = os.path.join(config.ROOT, "tools", "gen")
    suites = [args.suite.split("/")[0]] if args.suite else sorted(GENERATORS)
    done = set()
    for s in suites:
        for script, *dirs in GENERATORS.get(s, []):
            cmd = [sys.executable, os.path.join(gen_dir, script), "--update"] + [os.path.join(config.TESTS, d) for d in dirs]
            if tuple(cmd) in done:
                continue
            done.add(tuple(cmd))
            print(f"== {script} {' '.join(dirs)}".rstrip())
            rc = subprocess.call(cmd)
            if rc != 0:
                return rc
    tests = [t for t in discover(args.suite) if t.cfg.get("format") in ("golden", "os", "net")
             and not t.path.endswith(".json")]
    if tests:
        knobs = config.Knobs.from_env(ref=True)
        ctx = formats.Context(knobs, ref_mode=True, record=True)
        res = run_tests(tests, ctx, args.jobs, label="golden: ")
        if any(r.status == FAIL for r in res.values()):
            return 1
    return 0
