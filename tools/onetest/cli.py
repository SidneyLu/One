"""Command-line interface of onetest."""
import argparse
import os
import subprocess
import sys

from . import config


def cmd_config(args):
    config.print_config(config.Knobs.from_env(), config.Tools())
    return 0


def cmd_xcc(args, rest):
    from . import xcc
    return xcc.main(rest)


def cmd_run(args):
    from . import runner
    return runner.main(args)


def cmd_list(args):
    from . import runner
    return runner.list_tests(args)


def cmd_status(args):
    from . import labs
    return labs.status(args)


def cmd_golden(args):
    from . import runner
    return runner.golden(args)


def cmd_boot(args):
    from . import platform, toolchain
    knobs = config.Knobs.from_env()
    if knobs["NET"] == "netsim":
        print("onetest boot: use `python3 tools/netsim run <topology.json>` for multi-node networks", file=sys.stderr)
        return 2
    try:
        cmd = platform.Platform(knobs).os_cmd(interactive=True, qmp=os.environ.get("ONE_QMP"))
    except toolchain.Unimplemented as e:
        print(f"onetest boot: {e.what} is not available yet; build it first (make os)", file=sys.stderr)
        return 99
    print("+ " + " ".join(cmd), file=sys.stderr)
    if knobs["PLATFORM"] == "qemu":
        print("(QEMU: Ctrl-A X to quit)", file=sys.stderr)
    return subprocess.call(cmd)


def cmd_note(args):
    from . import labs
    return labs.make_note(args.lab)


def cmd_runner(kind, rest):
    """runuser EXE ARGS... / runbare ELF: run with the current knobs (used by lit RUN lines)."""
    from . import platform, toolchain
    knobs = config.Knobs.from_env()
    plat = platform.Platform(knobs)
    try:
        cmd = plat.user_cmd(rest[0], rest[1:]) if kind == "runuser" else plat.baremetal_cmd(rest[0])
    except toolchain.Unimplemented as e:
        print(f"{e.what}: ONE_UNIMPLEMENTED", file=sys.stderr)
        return 99
    return subprocess.call(cmd)


def main(argv):
    if argv and argv[0] == "xcc":
        return cmd_xcc(None, argv[1:])
    if argv and argv[0] in ("runuser", "runbare"):
        return cmd_runner(argv[0], argv[1:])
    if argv and argv[0] == "emu-shim":
        from . import emu_shim
        return emu_shim.main(argv[1:])
    ap = argparse.ArgumentParser(prog="onetest", description="One test runner")
    sub = ap.add_subparsers(dest="cmd", required=True)

    def add_select(p):
        p.add_argument("--lab", help="run the acceptance tests of a lab, e.g. emu-02")
        p.add_argument("--suite", help="test directory under tests/, e.g. cc or isa/int")
        p.add_argument("--filter", help="regular expression on test ids")
        p.add_argument("--all", action="store_true", help="every suite")
        p.add_argument("--ref", action="store_true", help="force every knob to the reference implementation")

    p = sub.add_parser("run", help="run tests")
    add_select(p)
    p.add_argument("-j", "--jobs", type=int, default=os.cpu_count() or 4)
    p.add_argument("-v", "--verbose", action="store_true")
    p.add_argument("--record", action="store_true", help="write golden files / GUI baselines from this run")
    p.set_defaults(func=cmd_run)

    p = sub.add_parser("list", help="list tests")
    add_select(p)
    p.set_defaults(func=cmd_list)

    p = sub.add_parser("status", help="progress of labs and milestones")
    p.add_argument("--run", action="store_true", help="run every lab's tests first")
    p.add_argument("-j", "--jobs", type=int, default=os.cpu_count() or 4)
    p.set_defaults(func=cmd_status)

    p = sub.add_parser("golden", help="regenerate golden data with the reference tools")
    p.add_argument("--suite", help="only this suite")
    p.add_argument("-j", "--jobs", type=int, default=os.cpu_count() or 4)
    p.set_defaults(func=cmd_golden)

    sub.add_parser("config", help="print resolved tools and knobs").set_defaults(func=cmd_config)
    sub.add_parser("boot", help="boot OneOS interactively").set_defaults(func=cmd_boot)
    p = sub.add_parser("note", help="create notes/<track>/<lab>.md from the template")
    p.add_argument("lab")
    p.set_defaults(func=cmd_note)

    args = ap.parse_args(argv)
    try:
        return args.func(args)
    except config.ConfigError as e:
        print(f"onetest: {e}", file=sys.stderr)
        return 2
    except KeyboardInterrupt:
        return 130
