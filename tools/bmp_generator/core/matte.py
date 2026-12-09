r"""Step 1, the matte: how much of each pixel of a picture is the character (1) and how much is background (0).

In order of preference:

  * The picture's own alpha channel, when it has one that is not all solid. It is looked at first (core/alpha.py).
  * A local matting model, when onnxruntime can be imported AND a model file is in the model folder beside the program (model\*.onnx,
    the first by name). Nothing is ever downloaded. It is fed the picture as one 1x3xHxW float32 RGB tensor (0..1, then minus the
    mean and over the std per channel; ImageNet's by default, as U2-Net and IS-Net style models expect) and its first output is read
    as 1x1xHxW, scaled to 0..1 by its own lowest and highest value. A fixed input size is read from the model; a free one is 320. A
    file model\<same name>.json can set {"size": 1024, "mean": [0.5, 0.5, 0.5], "std": [1, 1, 1]}.
  * Otherwise the built in method, which suits renders, screenshots and concept art on a plain or softly graded backdrop: the
    background's colours are read from the picture's edge (a colour that runs along the top, or along two sides, is background; a
    colour only along the bottom is more likely the character cut off there), a smooth gradient is fitted to them too, every pixel
    close to one of them and joined to the edge through such pixels is background, the largest remaining region is the character,
    and its holes are filled, except big ones of clear background colour (the gap between an arm and the body). Edges get a soft
    alpha from the colour distance. The result is then refined in passes by what the backdrop measures (core/cutout.py).

The window's keep and remove brushes paint a layer over the result (0 = as computed, 1 = keep, 2 = remove).
ASCII only.
"""
from __future__ import annotations

import json
import sys
from pathlib import Path

import numpy as np
from PIL import Image

from core import imgops as I

HERE = Path(getattr(sys, "_MEIPASS", Path(__file__).resolve().parent.parent))
WORK = 512                  # the built in method works on a copy this size (longest side), then refines the edge at full size
PROVIDERS = ["DmlExecutionProvider", "CUDAExecutionProvider", "CPUExecutionProvider"]


def model_file():
    d = HERE / "model"
    if not d.is_dir():
        return None
    files = sorted(p for p in d.iterdir() if p.suffix.lower() == ".onnx" and p.is_file())
    return files[0] if files else None


def model_status() -> str:
    """One line for the log: which matting the program will use for a picture without alpha."""
    p = model_file()
    try:
        import onnxruntime  # noqa: F401
        have = True
    except Exception:  # noqa: BLE001
        have = False
    if p is None and not have:
        return "built in (no model file in model\\ and onnxruntime is not installed)"
    if p is None:
        return "built in (onnxruntime is installed but there is no .onnx file in model\\)"
    if not have:
        return "built in (%s is there but onnxruntime is not installed)" % p.name
    return "the local model %s" % p.name


# ---- the local model ----------------------------------------------------------------------------------------------------------
def onnx_matte(rgb: np.ndarray, log=print):
    p = model_file()
    if p is None:
        return None, "no model file"
    try:
        import onnxruntime as ort
    except Exception as e:  # noqa: BLE001
        return None, "onnxruntime is not installed (%s)" % e
    cfg = {}
    side = p.with_suffix(".json")
    if side.is_file():
        try:
            cfg = json.loads(side.read_text(encoding="utf-8"))
        except Exception as e:  # noqa: BLE001
            log("matte: %s could not be read (%s); using the defaults" % (side.name, e))
    have = set(ort.get_available_providers())
    chain = [x for x in PROVIDERS if x in have] or ["CPUExecutionProvider"]
    sess = ort.InferenceSession(str(p), providers=chain)
    inp = sess.get_inputs()[0]
    shape = list(inp.shape)
    hh = shape[2] if len(shape) == 4 and isinstance(shape[2], int) and shape[2] > 0 else None
    ww = shape[3] if len(shape) == 4 and isinstance(shape[3], int) and shape[3] > 0 else None
    size = int(cfg.get("size", 320))
    hh, ww = hh or size, ww or size
    mean = np.array(cfg.get("mean", [0.485, 0.456, 0.406]), dtype=np.float32)
    std = np.array(cfg.get("std", [0.229, 0.224, 0.225]), dtype=np.float32)
    x = np.asarray(Image.fromarray(rgb).resize((ww, hh), Image.BILINEAR), dtype=np.float32) / 255.0
    x = (x - mean) / std
    x = np.transpose(x, (2, 0, 1))[None].astype(np.float32)
    y = np.asarray(sess.run(None, {inp.name: x})[0], dtype=np.float32)
    y = y.reshape(y.shape[-2], y.shape[-1])
    lo, hi = float(y.min()), float(y.max())
    y = (y - lo) / max(hi - lo, 1e-6)
    h, w = rgb.shape[:2]
    m = I.resize(y, w, h, smooth=False)
    keep = I.largest(m > 0.5)
    m = np.clip(m, 0.0, 1.0) * I.dilate(keep, 3)
    return m.astype(np.float32), "the local model %s on %s" % (p.name, sess.get_providers()[0])


# ---- the built in method --------------------------------------------------------------------------------------------------------
class Backdrop:
    """The background's colours, read from the picture's edge: a few flat colours and a smooth gradient."""

    def __init__(self, centres: np.ndarray, coef: np.ndarray | None, tol: float):
        self.centres = centres          # (k, 3)
        self.coef = coef                # (6, 3) quadratic in x, y (0..1), or None
        self.tol = tol

    @staticmethod
    def _basis(x, y):
        return np.stack([np.ones_like(x), x, y, x * x, x * y, y * y], axis=-1)

    def distance(self, rgb: np.ndarray, x: np.ndarray, y: np.ndarray) -> np.ndarray:
        """Colour distance of pixels (n, 3) at picture fractions x, y (n,) to the nearest background colour."""
        c = rgb.astype(np.float64)
        d = np.full(len(c), np.inf)
        for k in self.centres:
            d = np.minimum(d, np.sqrt(((c - k) ** 2).sum(axis=1)))
        if self.coef is not None:
            pred = self._basis(x, y) @ self.coef
            d = np.minimum(d, np.sqrt(((c - pred) ** 2).sum(axis=1)))
        return d


def _backdrop(work: np.ndarray, log=print) -> tuple:
    h, w = work.shape[:2]
    b = max(2, int(round(0.012 * max(h, w))))
    yy, xx = np.mgrid[0:h, 0:w]
    sides = {"top": yy < b, "bottom": yy >= h - b, "left": xx < b, "right": xx >= w - b}
    band = sides["top"] | sides["bottom"] | sides["left"] | sides["right"]
    px = work[band].astype(np.float64)
    side_of = {k: v[band] for k, v in sides.items()}
    pick = np.arange(len(px))
    if len(pick) > 6000:
        pick = np.linspace(0, len(px) - 1, 6000).astype(np.int64)
    cen, _ = I.kmeans(px[pick], 4, iters=10)
    lab = np.argmin(((px[:, None, :] - cen[None]) ** 2).sum(axis=2), axis=1)
    keep = []
    for k in range(len(cen)):
        cov = {s: float((lab[m] == k).mean()) if m.any() else 0.0 for s, m in side_of.items()}
        total = float((lab == k).mean())
        if cov["top"] >= 0.15 or sum(v >= 0.08 for v in cov.values()) >= 2 or total >= 0.25:
            keep.append(k)
    if not keep:
        keep = [int(np.argmax(np.bincount(lab, minlength=len(cen))))]
    # merge background colours closer than 6 apart
    centres = []
    for k in keep:
        if all(np.linalg.norm(cen[k] - c) > 6.0 for c in centres):
            centres.append(cen[k])
    centres = np.array(centres)
    isbg = np.isin(lab, keep)
    fx = (xx[band] + 0.5) / w
    fy = (yy[band] + 0.5) / h
    coef = None
    if isbg.sum() >= 30:
        A = Backdrop._basis(fx[isbg], fy[isbg])
        coef, *_ = np.linalg.lstsq(A, px[isbg], rcond=None)
    bd = Backdrop(centres, coef, 0.0)
    dist = bd.distance(px[isbg], fx[isbg], fy[isbg])
    p95 = float(np.percentile(dist, 95)) if len(dist) else 10.0
    bd.tol = float(np.clip(2.2 * p95 + 10.0, 14.0, 70.0))
    return bd, len(centres), p95


def builtin_matte(rgb: np.ndarray, log=print):
    H, W = rgb.shape[:2]
    k = min(1.0, WORK / float(max(H, W)))
    w, h = max(8, int(round(W * k))), max(8, int(round(H * k)))
    work = np.asarray(Image.fromarray(rgb).resize((w, h), Image.BOX), dtype=np.float64) if k < 1.0 else rgb.astype(np.float64)
    bd, ncol, noise = _backdrop(work, log)
    yy, xx = np.mgrid[0:h, 0:w]
    d = bd.distance(work.reshape(-1, 3), ((xx + 0.5) / w).reshape(-1), ((yy + 0.5) / h).reshape(-1)).reshape(h, w)
    tol = bd.tol
    cand = d < tol
    lab, n = I.label(cand, 4)
    bgmask = np.zeros((h, w), dtype=bool)
    enclosed = np.zeros((h, w), dtype=bool)
    if n:
        edge = I.touching_border(lab)
        is_bg = np.zeros(n + 1, dtype=bool)
        is_bg[edge] = True
        area = np.bincount(lab.reshape(-1), minlength=n + 1)
        dsum = np.bincount(lab.reshape(-1), weights=d.reshape(-1), minlength=n + 1)
        mean_d = dsum / np.maximum(area, 1)
        gap = (~is_bg) & (area >= 0.001 * h * w) & (mean_d < 0.5 * tol)
        gap[0] = False
        is_bg[0] = False
        bgmask = is_bg[lab]
        enclosed = gap[lab]
    fg = ~(bgmask | enclosed)
    if not fg.any():
        return np.zeros((H, W), dtype=np.float32), {"tol": tol, "colours": ncol, "note": "everything looked like background"}
    fg = I.largest(fg, 8)
    fg = I.fill_holes(fg, keep_open=enclosed)
    # soft edges: a band around the outline gets an alpha from how far its colour is from the background
    soft = np.clip((d - 0.5 * tol) / tol, 0.0, 1.0)
    band = I.dilate(fg, 2) & ~I.erode(fg, 2)
    m = np.where(band, np.where(fg, np.maximum(soft, 0.5 * fg), soft * I.dilate(fg, 1)), fg.astype(np.float64))
    if k < 1.0:
        m = I.resize(m.astype(np.float32), W, H, smooth=False).astype(np.float64)
        edge = (m > 0.02) & (m < 0.98)
        ys, xs = np.nonzero(edge)
        if len(ys):
            df = bd.distance(rgb[ys, xs], (xs + 0.5) / W, (ys + 0.5) / H)
            sf = np.clip((df - 0.5 * tol) / tol, 0.0, 1.0)
            m[ys, xs] = np.clip(0.5 * m[ys, xs] + 0.5 * sf, 0.0, 1.0) * (m[ys, xs] > 0.15)
    info = {"tol": tol, "colours": ncol, "noise": noise, "enclosed": int(enclosed.sum() / max(1, k * k))}
    return m.astype(np.float32), info


# ---- the whole step ---------------------------------------------------------------------------------------------------------------
def split_alpha(img: Image.Image):
    """(rgb uint8 (H, W, 3), alpha float (H, W) or None when the picture has no real transparency)."""
    from core import alpha as AL
    if AL.usable(img):
        rgb, a, _ = AL.read(img)
        return AL.solid_colours(rgb, a) if a is not None else (rgb, None)
    if img.mode in ("RGBA", "LA", "PA") or (img.mode == "P" and "transparency" in img.info):
        return np.ascontiguousarray(np.asarray(img.convert("RGBA"))[:, :, :3]), None
    return np.asarray(img.convert("RGB")), None


def make(rgb: np.ndarray, alpha: np.ndarray | None = None, use_model: bool = True, log=print):
    """(matte float32 (H, W) 0..1, how it was made)."""
    if alpha is not None:
        keep = I.largest(alpha > 0.5)
        m = alpha * I.dilate(keep, 2)
        return m.astype(np.float32), "the picture's own alpha"
    if use_model and model_file() is not None:
        try:
            m, how = onnx_matte(rgb, log)
            if m is not None:
                return m, how
            log("matte: the local model was not used: %s" % how)
        except Exception as e:  # noqa: BLE001
            log("matte: the local model failed (%s); using the built in method" % e)
    m, info = builtin_matte(rgb, log)
    how = "built in (%d backdrop colour%s, tolerance %.0f)" % (info["colours"], "" if info["colours"] == 1 else "s", info["tol"])
    from core import cutout as CO
    again = CO.refine(rgb, m)
    if again is None:
        return m, how + "; " + CO.describe(None)
    log("matte: %s" % CO.describe(again.report))
    return again.alpha, how + ", then %d measured pass%s" % (len(again.report["passes"]), "" if len(again.report["passes"]) == 1 else "es")


def combine(auto: np.ndarray, layer: np.ndarray | None) -> np.ndarray:
    """The matte with the brushes applied: layer 1 = keep, 2 = remove, 0 = as computed."""
    if layer is None:
        return auto
    return np.where(layer == 1, 1.0, np.where(layer == 2, 0.0, auto)).astype(np.float32)


def paint(layer: np.ndarray, x: float, y: float, r: float, value: int) -> tuple:
    """Paints a disc of radius r at (x, y) into the brush layer. Returns the changed box (x0, y0, x1, y1)."""
    h, w = layer.shape
    x0, x1 = max(0, int(x - r)), min(w, int(x + r) + 1)
    y0, y1 = max(0, int(y - r)), min(h, int(y + r) + 1)
    if x0 >= x1 or y0 >= y1:
        return (0, 0, 0, 0)
    yy, xx = np.mgrid[y0:y1, x0:x1]
    disc = (xx + 0.5 - x) ** 2 + (yy + 0.5 - y) ** 2 <= r * r
    sub = layer[y0:y1, x0:x1]
    sub[disc] = value
    return (x0, y0, x1, y1)
