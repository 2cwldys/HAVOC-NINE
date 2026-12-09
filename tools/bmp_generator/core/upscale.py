"""A figure enlarged a little before the textures are painted from it, so small figures (a turnaround's, a few hundred pixels tall)
give sharper textures.

The H9 Upscaler's model (tools\\upscaler_gui: 4xLSDIRplus) does it when that tool sits beside this one with its .venv and model; it
runs as its own program (h9upscale.py upscale ... --scale 2), so this tool needs no onnxruntime. Without it: a Lanczos enlargement
with a light unsharp mask. The alpha is always enlarged with Lanczos. A figure is enlarged at most to MAX_SIDE on its longest side
(the size a picture is worked on, core/cli.py MAX_PICTURE) and only when that is at least MIN_GAIN times its size. ASCII only.
"""
from __future__ import annotations

import glob
import os
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter

HERE = Path(getattr(sys, "_MEIPASS", Path(__file__).resolve().parent.parent))
UPSCALER = HERE.parent / "upscaler_gui"
MAX_SIDE = 1600
MIN_GAIN = 1.2


def _upscaler():
    py = UPSCALER / ".venv" / ("Scripts/python.exe" if os.name == "nt" else "bin/python")
    script = UPSCALER / "h9upscale.py"
    model = UPSCALER / "model" / "4xLSDIRplus.onnx"
    return (str(py), str(script)) if py.is_file() and script.is_file() and model.is_file() else None


def status() -> str:
    return "the H9 Upscaler's model (%s)" % UPSCALER if _upscaler() else "Lanczos (the H9 Upscaler is not beside this tool)"


def _ai(rgb: np.ndarray, scale: int, log):
    tool = _upscaler()
    if tool is None:
        return None
    with tempfile.TemporaryDirectory(prefix="h9bmpgen_up_") as d:
        src = os.path.join(d, "figure.png")
        out = os.path.join(d, "out")
        Image.fromarray(rgb).save(src)
        flags = 0x08000000 if os.name == "nt" else 0   # CREATE_NO_WINDOW: no console window pops up
        try:
            r = subprocess.run([tool[0], tool[1], "upscale", src, "--scale", str(scale), "--out", out, "-q"],
                               capture_output=True, text=True, timeout=900, creationflags=flags)
        except (OSError, subprocess.TimeoutExpired) as e:
            log("upscale: the H9 Upscaler did not run (%s); Lanczos instead" % e)
            return None
        files = sorted(glob.glob(os.path.join(out, "**", "*.*"), recursive=True))
        if r.returncode != 0 or not files:
            tail = (r.stderr or r.stdout or "").strip().splitlines()[-1:] or ["no output"]
            log("upscale: the H9 Upscaler failed (%s); Lanczos instead" % tail[0])
            return None
        return np.asarray(Image.open(files[0]).convert("RGB"))


def upscale(rgb: np.ndarray, alpha: np.ndarray | None, log=print, scale: int = 2):
    """(rgb, alpha) enlarged up to `scale` times (never past MAX_SIDE); returned unchanged when the gain would be under MIN_GAIN."""
    h, w = rgb.shape[:2]
    gain = min(float(scale), MAX_SIDE / float(max(h, w)))
    if gain < MIN_GAIN:
        return rgb, alpha
    tw, th = max(1, int(round(w * gain))), max(1, int(round(h * gain)))
    big = _ai(rgb, scale, log)
    how = "the H9 Upscaler's model"
    if big is None:
        big = np.asarray(Image.fromarray(rgb).resize((tw, th), Image.LANCZOS)
                         .filter(ImageFilter.UnsharpMask(radius=1.2, percent=60, threshold=2)))
        how = "Lanczos"
    elif big.shape[:2] != (th, tw):
        big = np.asarray(Image.fromarray(big).resize((tw, th), Image.LANCZOS))
    a = None
    if alpha is not None:
        a = np.asarray(Image.fromarray(alpha.astype(np.float32), mode="F").resize((tw, th), Image.LANCZOS))
        a = np.clip(a, 0.0, 1.0).astype(np.float32)
    log("upscale: %dx%d to %dx%d (%s)" % (w, h, tw, th, how))
    return np.ascontiguousarray(big), a
