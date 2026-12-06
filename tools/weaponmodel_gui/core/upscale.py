"""Making the model's base picture bigger before it is baked, when the picture is too small for the made model: a toggle, off unless
chosen (Options.upscale), and kept only when the look check says the result got better.

Too small means: some part of the made model (the face, as the layout gives the head more room) has more texels in the 512 picture than
the original picture had for the same part, so the bake can only repeat pixels there. ratio() measures it.

Two ways, the better first:
  1. The H9 Upscaler beside this tool (tools/upscaler_gui): its local AI model (4xLSDIRplus.onnx on ONNX Runtime, the graphics card
     when there is one), run as its own program with its own Python, so this tool takes on no dependency. H9_UPSCALER may name its
     H9Upscaler.exe or h9upscale.py. Nothing leaves the computer.
  2. Built in: a Lanczos enlargement and a light unsharp mask. It invents nothing; it keeps edges crisp through the bake.
numpy + Pillow only. ASCII only.
"""
from __future__ import annotations

import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter

HERE = Path(__file__).resolve().parents[1]
NO_WINDOW = 0x08000000 if os.name == "nt" else 0       # a console window must not flash up on the desktop


def _tri_area2(p):
    """Twice the areas of (k, 3, 2) triangles."""
    return np.abs((p[:, 1, 0] - p[:, 0, 0]) * (p[:, 2, 1] - p[:, 0, 1]) - (p[:, 1, 1] - p[:, 0, 1]) * (p[:, 2, 0] - p[:, 0, 0]))


def ratio(src_pos, src_uv, src_faces, src_size, new_pos, new_uv, new_faces, new_size, zcut=None):
    """Texels of the original picture per texel of the made one, for the whole model and for the part at or above zcut (the head):
    (whole, head). Under 1 the made picture asks for more detail than the original has there."""
    sw, sh = src_size
    nw, nh = new_size

    def texels(pos, uv, faces, w, h, sel):
        if sel is not None:
            faces = faces[sel]
        p = np.asarray(uv)[faces] * np.array([w, h], dtype=np.float64)
        return 0.5 * float(_tri_area2(p).sum())

    out = []
    for part in ("whole", "head"):
        ssel = nsel = None
        if part == "head":
            if zcut is None:
                out.append(None)
                continue
            ssel = np.asarray(src_pos)[src_faces][:, :, 2].mean(axis=1) >= zcut
            nsel = np.asarray(new_pos)[new_faces][:, :, 2].mean(axis=1) >= zcut
            if not ssel.any() or not nsel.any():
                out.append(None)
                continue
        a = texels(src_pos, src_uv, src_faces, sw, sh, ssel)
        b = texels(new_pos, new_uv, new_faces, nw, nh, nsel)
        out.append(a / max(b, 1e-9))
    return tuple(out)


def find_upscaler():
    """The command that runs the H9 Upscaler, or None."""
    env = os.environ.get("H9_UPSCALER", "").strip()
    cands = []
    if env:
        cands.append(Path(env))
    roots = [HERE.parent / "upscaler_gui", Path(sys.executable).resolve().parent.parent / "H9Upscaler",
             Path(sys.executable).resolve().parent / "H9Upscaler"]
    for r in roots:
        cands += [r / "H9Upscaler.exe", r / "build" / "dist" / "H9Upscaler" / "H9Upscaler.exe", r / "dist" / "H9Upscaler" / "H9Upscaler.exe",
                  r / "h9upscale.py"]
    for c in cands:
        if not c.is_file():
            continue
        if c.suffix.lower() == ".exe":
            return [str(c)]
        if c.suffix.lower() == ".py":
            for py in (c.parent / ".venv" / "Scripts" / "python.exe", c.parent / ".venv" / "bin" / "python"):
                if py.is_file():
                    return [str(py), str(c)]
    return None


def _builtin(img: Image.Image, factor: int) -> Image.Image:
    big = img.convert("RGB").resize((img.width * factor, img.height * factor), Image.LANCZOS)
    return big.filter(ImageFilter.UnsharpMask(radius=1.2, percent=60, threshold=2))


def upscale(img: Image.Image, factor: int = 2, fidelity: float = 0.5, log=print, allow_ai: bool = True):
    """(the picture factor times bigger, how it was done). The picture is never made bigger than 8192 on a side."""
    factor = int(max(2, min(4, factor)))
    while factor > 1 and max(img.width, img.height) * factor > 8192:
        factor -= 1
    if factor < 2:
        return img.convert("RGB"), "already as big as it may get"
    cmd = find_upscaler() if allow_ai else None
    if cmd:
        tmp = Path(tempfile.mkdtemp(prefix="h9pm_up_"))
        try:
            src = tmp / "picture.png"
            img.convert("RGB").save(src)
            out = tmp / "out"
            out.mkdir()
            r = subprocess.run(cmd + ["upscale", str(src), "--scale", str(factor), "--fidelity", "%.2f" % fidelity, "--out", str(out), "-q"],
                               capture_output=True, text=True, timeout=1800, creationflags=NO_WINDOW)
            got = sorted(out.rglob("*.png")) + sorted(out.rglob("*.tga"))
            if r.returncode == 0 and got:
                big = Image.open(got[0]).convert("RGB")
                big.load()
                if big.size == (img.width * factor, img.height * factor):
                    return big, "the H9 Upscaler's AI model (x%d, fidelity %.2f)" % (factor, fidelity)
                log("upscale: the H9 Upscaler gave %dx%d, not %dx%d; using the built-in way" % (big.width, big.height, img.width * factor, img.height * factor))
            else:
                log("upscale: the H9 Upscaler did not run (%s); using the built-in way" % ((r.stderr or r.stdout or "no output").strip().splitlines()[-1:] or ["?"])[0][:160])
        except Exception as e:  # noqa: BLE001  any failure falls back to the built-in way
            log("upscale: the H9 Upscaler failed (%s); using the built-in way" % e)
        finally:
            shutil.rmtree(tmp, ignore_errors=True)
    return _builtin(img, factor), "built in: Lanczos x%d and an unsharp mask" % factor
