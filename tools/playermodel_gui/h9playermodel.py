"""H9 Playermodel Maker -- a Meshy model in, a Specialists 3.0 playermodel out, with a window.

    py -3 h9playermodel.py              the window
    py -3 h9playermodel.py --check      say what it found and exit
    py -3 h9playermodel.py --selftest   make a model from a built in test character, build it both ways, check it, exit
    py -3 h9playermodel.py --licenses   print the licenses of everything that ships with it

Everything it needs is in this folder or in the built program: the donor model (Action Gordon), the viewer, studiomdl. The only
dependencies are numpy and Pillow, which PyInstaller bundles. Written for Python 3.10 or newer.
"""
from __future__ import annotations

import argparse
import os
import sys
from pathlib import Path

HERE = Path(getattr(sys, "_MEIPASS", Path(__file__).resolve().parent))
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))


class _Tee:
    """The built program is a windowed exe with no console, so --check and --selftest also write their text to a log file beside it."""

    def __init__(self, path: Path):
        self.path = path
        self.f = open(path, "w", encoding="ascii", errors="replace")

    def __call__(self, text=""):
        line = str(text)
        self.f.write(line + "\n")
        self.f.flush()
        if sys.stdout is not None:
            try:
                print(line)
            except Exception:  # noqa: BLE001
                pass

    def close(self):
        self.f.close()


def _log_path(name: str) -> Path:
    base = Path(sys.executable).resolve().parent if getattr(sys, "frozen", False) else Path(os.environ.get("TEMP", "."))
    try:
        (base / ".w").write_text("x")
        (base / ".w").unlink()
    except OSError:
        base = Path(os.environ.get("TEMP", "."))
    return base / name


def check(say) -> int:
    bad = 0
    donor = HERE / "model" / "gordon.mdl"
    for label, path in (("donor", donor), ("donor readme", HERE / "model" / "gordon.txt"), ("icon", HERE / "h9.ico"),
                        ("banner art", HERE / "h9bg.jpg")):
        say("%-13s: %s %s" % (label, path, "FOUND" if path.is_file() else "MISSING"))
        bad += not path.is_file()
    try:
        import numpy
        import PIL
        say("numpy        : " + numpy.__version__)
        say("Pillow       : " + PIL.__version__)
    except ImportError as e:
        say("imaging      : MISSING (%s)" % e)
        bad += 1
    try:
        import tkinter
        say("tkinter      : " + str(tkinter.TkVersion))
    except ImportError as e:
        say("tkinter      : MISSING (%s)" % e)
        bad += 1
    from core import export_smd
    exe = export_smd.find_studiomdl()
    say("studiomdl    : %s" % (exe if exe else "not bundled (the direct build still works)"))
    return 1 if bad else 0


def licenses(say) -> int:
    p = HERE / "THIRD_PARTY_LICENSES.txt"
    say(p.read_text(encoding="utf-8", errors="replace") if p.is_file() else "THIRD_PARTY_LICENSES.txt is missing")
    d = HERE / "licenses"
    if d.is_dir():
        say("")
        say("License texts shipped in %s:" % d)
        for f in sorted(d.iterdir()):
            say("  %s (%d bytes)" % (f.name, f.stat().st_size))
    return 0 if p.is_file() else 1


def main() -> int:
    ap = argparse.ArgumentParser(description="H9 Playermodel Maker")
    ap.add_argument("--check", action="store_true", help="report what is present and exit")
    ap.add_argument("--selftest", action="store_true", help="make and check a model from a test character, then exit")
    ap.add_argument("--no-window", action="store_true", help="with --selftest, skip opening the window")
    ap.add_argument("--licenses", action="store_true", help="print the licenses and exit")
    ap.add_argument("--advanced", action="store_true", help="open the older window with every page shown")
    args = ap.parse_args()

    if args.check or args.selftest or args.licenses:
        name = "h9playermodel-selftest.log" if args.selftest else "h9playermodel-check.log"
        say = _Tee(_log_path(name))
        try:
            if args.licenses:
                return licenses(say)
            if args.check:
                return check(say)
            from core import selftest
            return 0 if selftest.run(say, window=not args.no_window) else 1
        except Exception:  # noqa: BLE001
            import traceback
            say(traceback.format_exc())
            return 1
        finally:
            say.close()

    if args.advanced:
        from ui.app import run
    else:
        from ui.simple import run
    run()
    return 0


if __name__ == "__main__":
    import multiprocessing
    multiprocessing.freeze_support()   # the built program starts its job processes from its own exe
    sys.exit(main())
