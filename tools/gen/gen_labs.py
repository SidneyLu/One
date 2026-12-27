#!/usr/bin/env python3
"""Render the lab handouts from tools/gen/labs/<track>.py.

Outputs docs/labs/<track>/<id>.md, docs/labs/README.md and docs/labs/labs.json (the lab ->
tests mapping used by `make test LAB=…` and `make status`). Run `make labs-docs` after editing
the data files; the generated Markdown is overwritten.
"""
import json
import os
import runpy

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
DATA = os.path.join(os.path.dirname(__file__), "labs")
OUT = os.path.join(ROOT, "docs", "labs")
TRACKS = {"emu": "C 模拟器 one-emu", "rtl": "SystemVerilog 处理器 one-cpu", "os": "OneOS 内核",
          "net": "计算机网络", "gui": "图形桌面", "tc": "仿 LLVM 编译工具链"}
PHASES = {1: "阶段一：ISA 与工具底座", 2: "阶段二：内核与编译器", 3: "阶段三：向量、系统服务与网络",
          4: "阶段四：桌面与闭环"}
MILESTONES = [
    ("M1", "裸机 Hello", ["emu-01", "emu-02", "emu-03", "emu-04"],
     "参考工具链构建的裸机程序，在 QEMU 和 one-emu 上输出一致"),
    ("M2", "自研汇编与链接", ["tc-01", "tc-02", "tc-03", "tc-04"], "one-mc 加 one-ld 产出的程序能正常运行"),
    ("M3", "第一个内核", ["emu-07", "emu-08", "os-01", "os-02"], "OneOS 在 QEMU 和 one-emu 上启动，并能响应时钟中断"),
    ("M4", "自研编译器", ["tc-06", "tc-07", "tc-08", "tc-09", "tc-10", "tc-11"],
     "经 one-cc、one-opt、one-llc 编译的 C 测试，运行结果与 clang 一致"),
    ("M5", "RTL 锁步对拍", ["emu-05", "rtl-01", "rtl-02", "rtl-03", "rtl-04", "rtl-05"],
     "流水线版 one-cpu 与 one-emu 逐指令一致"),
    ("M6", "OneOS 用户态", ["tc-05", "os-03", "os-04", "os-05", "os-06", "os-07", "os-08"],
     "OneOS 能运行 shell，用户程序全部由自研工具链构建"),
    ("M7", "联网", ["emu-15", "net-01", "net-02", "net-03", "net-04", "net-05", "net-06", "net-07", "net-08"],
     "OneOS 的 httpd 能被 Windows 浏览器访问，两个 OneOS 实例能通过 netsim 互通"),
    ("M8", "SVE2 向量贯通", ["emu-12", "emu-13", "emu-14", "tc-12", "tc-13", "os-09", "rtl-09", "rtl-10"],
     "one-cc 自动向量化的 SVE2 程序在 OneOS 上运行，向量长度从 128 扩展到 2048"),
    ("M9", "图形桌面", ["emu-16", "emu-17", "os-10", "os-11", "os-12", "os-13", "os-14",
                     "gui-01", "gui-02", "gui-03", "gui-04", "gui-05", "gui-06", "gui-07"],
     "OneOS 启动进入图形桌面，终端、文件管理器、编辑器、系统监视器、浏览器、分形演示都能用"),
    ("M10", "全栈闭环与自举", ["tc-14", "rtl-11"],
     "自研工具链构建整个 OneOS，在 one-emu 与 one-cpu 上启动，one-cc 在 OneOS 里自举"),
]


def load(track):
    return runpy.run_path(os.path.join(DATA, f"{track}.py"))["LABS"]


def bullets(items):
    return "\n".join(f"- {x}" for x in items)


def numbered(items):
    return "\n".join(f"{i}. {x}" for i, x in enumerate(items, 1))


def describe_test(t):
    parts = [f"`tests/{t['suite']}`"]
    if t.get("filter"):
        parts.append(f"（筛选 `{t['filter']}`）")
    if t.get("knobs"):
        parts.append("，开关 " + " ".join(f"`{k}={v}`" for k, v in t["knobs"].items()))
    return "".join(parts)


def render(lab, track, index):
    lid = lab["id"]
    pre = "、".join(f"[{p}](../{index[p]}/{p}.md)" for p in lab.get("pre", [])) or "无"
    out = [f"# {lid} {lab['title']}", "",
           f"> {TRACKS[track]} · {PHASES[lab['phase']]} · 前置：{pre}", ""]
    out += ["## 目标", "", bullets(lab["goal"]), ""]
    out += ["## 阅读", "", bullets(lab["read"]), ""]
    out += ["## 规格与接口", "", bullets(lab["spec"]), ""]
    out += ["## 建议步骤", "", numbered(lab["steps"]), ""]
    out += ["## 验收", ""]
    if lab.get("tests"):
        out += ["```sh", f"make test LAB={lid}", "```", "", "运行以下测试：", "",
                bullets(describe_test(t) for t in lab["tests"]), ""]
    if lab.get("accept"):
        out += [lab["accept"], ""]
    out += ["## 思考题", "", bullets(lab["think"]), ""]
    if lab.get("extra"):
        out += ["## 拓展", "", lab["extra"], ""]
    out += ["## 笔记", "", f"`make note LAB={lid}` 生成 [notes/{track}/{lid}.md](../../../notes/{track}/{lid}.md)。", ""]
    return "\n".join(out)


def main():
    all_labs, index = [], {}
    for track in TRACKS:
        for lab in load(track):
            index[lab["id"]] = track
            all_labs.append((track, lab))
    for track, lab in all_labs:
        for p in lab.get("pre", []):
            assert p in index, f"{lab['id']}: unknown prerequisite {p}"
        d = os.path.join(OUT, track)
        os.makedirs(d, exist_ok=True)
        with open(os.path.join(d, lab["id"] + ".md"), "w", encoding="utf-8", newline="\n") as f:
            f.write(render(lab, track, index))
    manifest = {
        "labs": [{"id": lab["id"], "track": track, "phase": lab["phase"], "title": lab["title"],
                  "prereqs": lab.get("pre", []), "tests": lab.get("tests", [])} for track, lab in all_labs],
        "milestones": [{"id": m, "title": t, "labs": labs, "description": d} for m, t, labs, d in MILESTONES],
    }
    for m in manifest["milestones"]:
        for lid in m["labs"]:
            assert lid in index, f"{m['id']}: unknown lab {lid}"
    with open(os.path.join(OUT, "labs.json"), "w", encoding="utf-8", newline="\n") as f:
        json.dump(manifest, f, ensure_ascii=False, indent=1)
        f.write("\n")
    lines = ["# 实验讲义索引", "",
             "每篇讲义的结构相同：目标、阅读、规格与接口、建议步骤、验收、思考题。学习顺序见 [roadmap.md](../roadmap.md)。"
             "本目录由 `tools/gen/gen_labs.py` 从 `tools/gen/labs/*.py` 生成，修改讲义请改数据文件后运行 `make labs-docs`。", ""]
    for track, title in TRACKS.items():
        labs = [l for t, l in all_labs if t == track]
        lines += [f"## {track}：{title}（{len(labs)} 个）", "", "| 实验 | 标题 | 阶段 | 前置 |", "|---|---|---|---|"]
        for lab in labs:
            lines.append(f"| [{lab['id']}]({track}/{lab['id']}.md) | {lab['title']} | {lab['phase']} | "
                         f"{'、'.join(lab.get('pre', [])) or '—'} |")
        lines.append("")
    lines += ["## 里程碑", "", "| 里程碑 | 含义 | 需要完成的实验 |", "|---|---|---|"]
    for m, t, labs, d in MILESTONES:
        lines.append(f"| {m} {t} | {d} | {'、'.join(labs)} |")
    lines.append("")
    with open(os.path.join(OUT, "README.md"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines))
    print(f"gen_labs: {len(all_labs)} labs, {len(MILESTONES)} milestones")


if __name__ == "__main__":
    main()
