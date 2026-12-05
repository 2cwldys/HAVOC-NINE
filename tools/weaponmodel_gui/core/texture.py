"""Step 4, the picture: Meshy's full colour base picture to what a GoldSrc model can hold, 8 bits with a 256 colour palette.

The engine reads a studio model's picture as a palette indexed bitmap, a side of at most 512, and (for the card's sake) a multiple of 8.
ASCII only.
"""
from __future__ import annotations

import io

import numpy as np
from PIL import Image


def prepare(img: Image.Image, size: int = 512, dither: bool = False):
    """Returns (pixels (h, w) uint8 indices, palette (256, 3) uint8, the quantised picture as RGB for display)."""
    size = max(16, min(512, int(size)) // 8 * 8)
    rgb = img.convert("RGB").resize((size, size), Image.LANCZOS)
    q = rgb.quantize(colors=256, method=Image.Quantize.MEDIANCUT,
                     dither=Image.Dither.FLOYDSTEINBERG if dither else Image.Dither.NONE)
    pal = np.zeros((256, 3), dtype=np.uint8)
    p = q.getpalette() or []
    p = p[:768]
    pal.reshape(-1)[:len(p)] = np.array(p, dtype=np.uint8)
    pix = np.asarray(q, dtype=np.uint8).copy()
    return pix, pal, pal[pix]


def bmp_bytes(pixels: np.ndarray, palette: np.ndarray) -> bytes:
    """An 8-bit indexed .bmp, the form studiomdl and every model viewer take."""
    im = Image.fromarray(pixels, mode="P")
    im.putpalette(palette.reshape(-1).tolist())
    buf = io.BytesIO()
    im.save(buf, "BMP")
    return buf.getvalue()
