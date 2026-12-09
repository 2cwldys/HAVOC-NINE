"""The stock TS playermodel the textures are made for: Action Gordon (model\\gordon.mdl, Morfeo's model for The Specialists, the
same file the H9 Playermodel Maker bundles; licenses\\). It carries the TS skeleton every TS playermodel shares, so the textures
made for it lay the character's views where a TS model wants them. ASCII only.
"""
from __future__ import annotations

import sys
from pathlib import Path

HERE = Path(getattr(sys, "_MEIPASS", Path(__file__).resolve().parent.parent))
NAME = "Action Gordon (the stock TS playermodel)"


def path() -> str:
    p = HERE / "model" / "gordon.mdl"
    if not p.is_file():
        raise FileNotFoundError("the stock TS model is missing: %s (copy tools\\playermodel_gui\\model\\gordon.mdl there)" % p)
    return str(p)


def present() -> bool:
    return (HERE / "model" / "gordon.mdl").is_file()
