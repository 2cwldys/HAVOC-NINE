"""H9 BMP Generator -- pictures of a character in, the texture for that character's model out (an 8 bit, 256 colour .bmp).

    py -3 h9bmpgen.py                    the window
    py -3 h9bmpgen.py make --model M --front A.png [--back B.png] ... --out DIR      the whole job without the window (CLI.txt)
    py -3 h9bmpgen.py look --model M --state FILE      a model compared with the pictures of a make --state file
    py -3 h9bmpgen.py --check            say what it found and exit
    py -3 h9bmpgen.py --selftest [--no-window] [--work DIR] [--keep] [--model M.mdl]
                                         render a model with a known texture from the front and the back, make its texture again
                                         from those pictures, compare, exit 0 when it passed

numpy and Pillow are all it needs; onnxruntime is used only when it is installed and a matting model is in the model folder.
Written for Python 3.10 or newer.
"""
from __future__ import annotations

import os
import sys
from pathlib import Path

# numpy's BLAS spins up a thread per core for every small solve; on a busy PC that turns milliseconds into tenths of a second
for _v in ("OPENBLAS_NUM_THREADS", "OMP_NUM_THREADS", "MKL_NUM_THREADS"):
    os.environ.setdefault(_v, "4")

HERE = Path(getattr(sys, "_MEIPASS", Path(__file__).resolve().parent))
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))


class _Tee:
    """The built program is a windowed exe with no console, so --check and --selftest also write their text to a log file."""

    def __init__(self, path: Path):
        self.path = path
        try:
            self.f = open(path, "w", encoding="ascii", errors="replace")
        except OSError:
            self.f = None

    def __call__(self, text=""):
        line = str(text)
        if self.f:
            self.f.write(line + "\n")
            self.f.flush()
        if sys.stdout is not None:
            try:
                print(line, flush=True)
            except Exception:  # noqa: BLE001
                pass

    def close(self):
        if self.f:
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
    for label, path in (("icon", HERE / "h9.ico"), ("banner art", HERE / "h9bg.jpg")):
        say("%-13s: %s %s" % (label, path, "FOUND" if path.is_file() else "MISSING"))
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
    try:
        import onnxruntime
        say("onnxruntime  : %s (optional)" % onnxruntime.__version__)
    except Exception:  # noqa: BLE001
        say("onnxruntime  : not installed (optional; the built in matting is used)")
    from core import cli, fit, generate, matte, model, output, project  # noqa: F401
    say("matting      : " + matte.model_status())
    return 1 if bad else 0


def main() -> int:
    argv = sys.argv[1:]
    if argv and argv[0] == "make":
        from core import cli
        return cli.main(argv[1:])
    if argv and argv[0] == "sheet":
        from core import cli
        return cli.sheet_main(argv[1:])
    if argv and argv[0] == "look":
        from core import cli
        return cli.look_main(argv[1:])
    if argv and argv[0] == "mcp":
        from core import mcp
        return mcp.main(argv[1:])
    import argparse
    ap = argparse.ArgumentParser(description="H9 BMP Generator", epilog="h9bmpgen.py make --help: the command line job")
    ap.add_argument("--check", action="store_true", help="report what is present and exit")
    ap.add_argument("--selftest", action="store_true", help="make a known texture again from rendered pictures, compare, exit")
    ap.add_argument("--no-window", action="store_true", help="with --selftest, skip opening the window")
    ap.add_argument("--work", default=None, help="with --selftest, the folder for its files (default: a new temp folder)")
    ap.add_argument("--keep", action="store_true", help="with --selftest, keep its pictures and results")
    ap.add_argument("--model", default=None, help="with --selftest, also test on this .mdl (its own texture is the known one)")
    ap.add_argument("--advanced", action="store_true", help="open the older window with every option (tabs)")
    args = ap.parse_args(argv)
    if args.check or args.selftest:
        say = _Tee(_log_path("h9bmpgen-selftest.log" if args.selftest else "h9bmpgen-check.log"))
        try:
            if args.check:
                return check(say)
            from core import selftest
            return 0 if selftest.run(say, window=not args.no_window, work=args.work, keep=args.keep, extra_model=args.model) else 1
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
    multiprocessing.freeze_support()
    sys.exit(main())
