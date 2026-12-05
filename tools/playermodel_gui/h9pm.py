"""h9pm -- H9 Playermodel Maker on the command line. `h9pm.py --help`; CLI.txt is the manual.

    py -3 h9pm.py make hero.glb --name hero --out D:\\models --path-b
"""
from __future__ import annotations

import sys
from pathlib import Path

HERE = Path(getattr(sys, "_MEIPASS", Path(__file__).resolve().parent))
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))

if __name__ == "__main__":
    from core.cli import main
    sys.exit(main())
