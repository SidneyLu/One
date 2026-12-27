"""guitest command line, for poking at a running VM by hand.

  make run GUI=on ONE_QMP=/tmp/one.qmp          # in one terminal
  python3 tools/guitest --qmp /tmp/one.qmp screendump shot.ppm
  python3 tools/guitest --qmp /tmp/one.qmp type "ls\\n"
  python3 tools/guitest --qmp /tmp/one.qmp key ctrl-alt-t
  python3 tools/guitest --qmp /tmp/one.qmp click 20 750
  python3 tools/guitest compare a.ppm b.ppm [--mask x,y,w,h]
"""
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import guitest  # noqa: E402


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--qmp", help="QMP unix socket of the running VM")
    ap.add_argument("action", choices=["screendump", "type", "key", "click", "compare"])
    ap.add_argument("params", nargs="*")
    ap.add_argument("--mask", action="append", default=[], help="x,y,w,h rectangle ignored by compare")
    args = ap.parse_args()
    if args.action == "compare":
        masks = [tuple(int(v) for v in m.split(",")) for m in args.mask]
        frac = guitest.diff_fraction(args.params[0], args.params[1], masks)
        print(f"{frac:.4%} of pixels differ")
        return 0 if frac == 0 else 1
    if not args.qmp:
        ap.error("--qmp is required")
    q = guitest.QMP(args.qmp)
    if args.action == "screendump":
        q.screendump(args.params[0])
    elif args.action == "type":
        q.type_text(args.params[0].encode().decode("unicode_escape"))
    elif args.action == "key":
        q.combo(args.params[0])
    elif args.action == "click":
        q.click(int(args.params[0]), int(args.params[1]))
    q.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
