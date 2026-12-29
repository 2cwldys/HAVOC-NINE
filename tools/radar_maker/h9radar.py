"""H9 Radar Maker -- a map's overview for the Strategy radar, the commander's minimap and the MAP tab, from the map itself.

    H9RadarMaker.exe                      the window: drop .bsp or .map files on it, or browse for them
    H9RadarMaker.exe <maps>               the window, with those maps loaded (dropping maps on the exe in Explorer does this)
    h9radar.exe make <maps> [options]     the command line, no window (CLI.txt)
    h9radar.exe <maps> [options]          the same
    h9radar.exe describe <map> [--json]   the map in words: its levels, what lies over what, the ways between them, named places (AGENTS.md)
    --check                               say what it found and exit
    --selftest                            make, draw and check two small maps, then exit (what proves a built copy works)

From source: run.cmd / run.sh (the window), or python h9radar.py make <maps> (setup.cmd makes the .venv first).
Written for Python 3.10 or newer; numpy and Pillow are all it needs, and PyInstaller bundles both.
"""
from __future__ import annotations

import sys
from pathlib import Path

HERE = Path(getattr(sys, "_MEIPASS", Path(__file__).resolve().parent))
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))


def windowed() -> bool:
    """The window program (H9RadarMaker.exe, pythonw), not the console one (h9radar.exe, python)."""
    exe = Path(sys.executable).stem.lower()
    if getattr(sys, "frozen", False):
        return exe != "h9radar"
    return exe == "pythonw" or sys.stdout is None


def main() -> int:
    args = sys.argv[1:]
    if args and args[0] == "--check":
        import numpy
        import PIL
        print("numpy  :", numpy.__version__)
        print("Pillow :", PIL.__version__)
        try:
            import tkinter
            print("tkinter:", tkinter.TkVersion)
        except ImportError:
            print("tkinter: MISSING (the window cannot open; the command line still works)")
        from core.bspfile import find_game
        from core.overview import PROGRAM
        print("game   :", find_game(PROGRAM) or "not found near this program (--game names it)")
        return 0
    if args and args[0] == "--selftest":
        from core.selftest import run
        return 0 if run() else 1
    if args and args[0] == "describe":
        from core.describe import main as describe_main
        return describe_main(args[1:])
    if args and args[0] == "make":
        from core.cli import main as cli_main
        return cli_main(args[1:])
    files = [a for a in args if not a.startswith("-")]
    if args and not windowed():
        from core.cli import main as cli_main
        return cli_main(args)
    from ui.app import run
    run(files)
    return 0


if __name__ == "__main__":
    sys.exit(main())
