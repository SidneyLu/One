"""Labs, milestones, progress dashboard and notes."""
import datetime
import json
import os
import time
import unicodedata

from . import config, formats, runner
from .formats import FAIL, PASS, SKIP, TODO

LABS_JSON = os.path.join(config.ROOT, "docs", "labs", "labs.json")
RESULTS_DIR = os.path.join(config.BUILD, "onetest", "labs")
TRACK_NAMES = {"emu": "C 模拟器", "rtl": "SystemVerilog CPU", "os": "OneOS 内核", "net": "计算机网络",
               "gui": "图形桌面", "tc": "仿 LLVM 工具链"}


def load():
    if not os.path.exists(LABS_JSON):
        raise config.ConfigError("docs/labs/labs.json not found")
    with open(LABS_JSON, encoding="utf-8") as f:
        return json.load(f)


def find(lab_id):
    data = load()
    for lab in data["labs"]:
        if lab["id"] == lab_id:
            return lab
    raise config.ConfigError(f"unknown lab {lab_id}")


def run_lab(lab_id, jobs=8, verbose=False, ref=False, quiet=False):
    lab = find(lab_id)
    results = {}
    t0 = time.time()
    for sel in lab.get("tests", []):
        if not os.path.exists(os.path.join(config.TESTS, sel["suite"])):
            if not quiet:
                print(f"{lab_id}: tests/{sel['suite']} does not exist yet, skipped")
            continue
        tests = runner.discover(sel["suite"], sel.get("filter"))
        overrides = {} if ref else sel.get("knobs", {})
        knobs = config.Knobs.from_env(overrides=overrides, ref=ref)
        ctx = formats.Context(knobs, ref_mode=ref)
        label = f"{lab_id} [{sel['suite']}{' ' + ' '.join(f'{k}={v}' for k, v in overrides.items()) if overrides else ''}] "
        res = runner.run_tests(tests, ctx, jobs, verbose, quiet, label=label)
        for tid, r in res.items():
            results[f"{tid}@{knobs.tag(list(overrides))}" if overrides else tid] = r
    if not ref:
        os.makedirs(RESULTS_DIR, exist_ok=True)
        counts = {s: sum(1 for r in results.values() if r.status == s) for s in (PASS, FAIL, TODO, SKIP)}
        with open(os.path.join(RESULTS_DIR, lab_id + ".json"), "w", encoding="utf-8") as f:
            json.dump({"time": time.time(), "seconds": round(time.time() - t0, 1), "counts": counts,
                       "failed": sorted(k for k, r in results.items() if r.status == FAIL)}, f, indent=1)
    return results


def _state(summary, has_tests):
    if not has_tests:
        return "无自动测试", ""
    if summary is None:
        return "未运行", ""
    c = summary["counts"]
    total = sum(c.values())
    if total and c[PASS] + c[SKIP] == total:
        return "完成", "\033[32m"
    if c[FAIL]:
        return "进行中", "\033[31m"
    if c[PASS]:
        return "进行中", "\033[33m"
    return "待完成", "\033[90m"


def _width(s):
    return sum(2 if unicodedata.east_asian_width(ch) in "WF" else 1 for ch in s)


def _pad(s, w):
    if _width(s) > w:
        while _width(s) > w - 1:
            s = s[:-1]
        s += "…"
    return s + " " * max(0, w - _width(s))


def status(args):
    data = load()
    if args.run:
        for lab in data["labs"]:
            if lab.get("tests"):
                print(f"== {lab['id']} {lab['title']}")
                run_lab(lab["id"], jobs=args.jobs, quiet=True)
    tty = os.isatty(1)
    reset = "\033[0m" if tty else ""
    done = {}
    print("One 实验进度（显示上次运行的结果；make status RUN=1 重新运行全部实验）")
    for track in ("emu", "rtl", "os", "net", "gui", "tc"):
        labs = [l for l in data["labs"] if l["track"] == track]
        print(f"\n{track}  {TRACK_NAMES[track]}（{len(labs)} 个实验）")
        for lab in labs:
            path = os.path.join(RESULTS_DIR, lab["id"] + ".json")
            summary = None
            if os.path.exists(path):
                with open(path, encoding="utf-8") as f:
                    summary = json.load(f)
            state, color = _state(summary, bool(lab.get("tests")))
            done[lab["id"]] = state == "完成"
            bar, frac = "", ""
            if summary:
                c = summary["counts"]
                total = sum(c.values()) or 1
                filled = round(10 * (c[PASS] + c[SKIP]) / total)
                bar = "█" * filled + "░" * (10 - filled)
                frac = f"{c[PASS]}/{total}"
                if c[FAIL]:
                    frac += f" ({c[FAIL]} 失败)"
            else:
                bar = "·" * 10
            print(f"  {lab['id']:7} {_pad(lab['title'], 34)} {bar} {_pad(frac, 14)} {color if tty else ''}{state}{reset}")
    print("\n里程碑")
    for m in data.get("milestones", []):
        ok = all(done.get(l, False) for l in m["labs"])
        mark = ("\033[32m✓ 已达成" if tty else "✓ 已达成") if ok else "  未达成"
        print(f"  {m['id']:4} {_pad(m['title'], 22)} {mark}{reset if ok else ''}  ({', '.join(m['labs'])})")
    return 0


def make_note(lab_id):
    lab = find(lab_id)
    path = os.path.join(config.ROOT, "notes", lab["track"], lab_id + ".md")
    if os.path.exists(path):
        print(f"already exists: {os.path.relpath(path, config.ROOT)}")
        return 0
    with open(os.path.join(config.ROOT, "notes", "TEMPLATE.md"), encoding="utf-8") as f:
        text = f.read()
    text = (text.replace("{{id}}", lab_id).replace("{{title}}", lab["title"])
            .replace("{{date}}", datetime.date.today().isoformat())
            .replace("{{doc}}", f"../../docs/labs/{lab['track']}/{lab_id}.md"))
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    print(f"created {os.path.relpath(path, config.ROOT)}")
    return 0
