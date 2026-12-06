"""Step 7, the files: an 8 bit, 256 colour .bmp per texture (the palette made by core.texture: a median cut, then refined so small
colour details keep an entry), the same picture in full colour as a .png, a copy of the .mdl with the new textures put in their slots
(same width and height, its palette replaced), and check pictures (each picture's matte and fit, and a map of which texels were
seen, mirrored or filled). Input files are never written: an output path that is an input path stops the save.

A masked texture (palette index 255 see-through) keeps its see-through texels on index 255 and its colour there; the rest is cut
to 255 colours.
ASCII only.
"""
from __future__ import annotations

import io
import os
import struct

import numpy as np
from PIL import Image

from core import fit as F
from core import texture as TX


def quantize(rgb: np.ndarray, colours: int = 256, dither: bool = False, log=None):
    """(indices (h, w) uint8, palette (colours, 3) uint8) for a picture of any size (core.texture.prepare makes it square)."""
    h, w = rgb.shape[:2]
    img = Image.fromarray(np.ascontiguousarray(rgb.astype(np.uint8)))
    q = img.quantize(colors=colours, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    pal = np.zeros((colours, 3), dtype=np.uint8)
    p = (q.getpalette() or [])[:colours * 3]
    pal.reshape(-1)[:len(p)] = np.array(p, dtype=np.uint8)
    px = rgb.reshape(-1, 3)
    pal = TX.refine_palette(px, pal, log)
    if dither:
        full = np.zeros((256, 3), dtype=np.uint8)
        full[:colours] = pal
        full[colours:] = pal[0]
        pim = Image.new("P", (1, 1))
        pim.putpalette(full.reshape(-1).tolist())
        idx = np.asarray(img.quantize(palette=pim, dither=Image.Dither.FLOYDSTEINBERG), dtype=np.uint8).copy()
        idx = np.minimum(idx, colours - 1)
    else:
        i1, _, _ = TX._nearest2(px, pal)
        idx = i1.reshape(h, w).astype(np.uint8)
    return idx, pal


def to_8bit(rgb: np.ndarray, slot=None, dither: bool = False, log=None):
    """(indices (h, w), palette (256, 3)) ready for a GoldSrc model."""
    if slot is not None and slot.masked and slot.clear is not None and slot.clear.any():
        keep = ~slot.clear
        idx, pal = quantize(rgb, 255, dither, log)
        out = np.where(keep, idx, 255).astype(np.uint8)
        full = np.zeros((256, 3), dtype=np.uint8)
        full[:255] = pal
        full[255] = slot.own[slot.clear][0] if slot.own is not None else (0, 0, 255)
        return out, full
    return quantize(rgb, 256, dither, log)


def bmp_bytes(idx: np.ndarray, pal: np.ndarray) -> bytes:
    h, w = idx.shape
    im = Image.frombytes("P", (w, h), np.ascontiguousarray(idx).tobytes())
    im.putpalette(pal.reshape(-1).tolist())
    buf = io.BytesIO()
    im.save(buf, "BMP")
    return buf.getvalue()


def _same(a: str, b: str) -> bool:
    return os.path.normcase(os.path.abspath(a)) == os.path.normcase(os.path.abspath(b))


def safe_name(s: str) -> str:
    s = os.path.splitext(os.path.basename(s))[0]
    return "".join(c if (c.isalnum() or c in "-_") else "_" for c in s) or "texture"


def plan(sub, result, out_dir: str, name: str, mdl_copy: bool):
    """{kind: path} of everything a save would write."""
    paths = {}
    for t in result.textures:
        s = sub.slots[t.slot]
        stem = name + "_texture" if sub.kind == "mesh" else "%s_%s" % (name, safe_name(s.name))
        paths[("bmp", t.slot)] = os.path.join(out_dir, stem + ".bmp")
        paths[("png", t.slot)] = os.path.join(out_dir, stem + ".png")
    if mdl_copy and sub.kind == "mdl":
        paths["mdl"] = os.path.join(out_dir, name + "_bmpgen.mdl")
        if any(s.in_tfile for s in sub.slots):
            paths["tmdl"] = os.path.join(out_dir, name + "_bmpgenT.mdl")
    return paths


def save(sub, result, out_dir: str, name: str | None = None, inputs=(), mdl_copy: bool = True, dither: bool = False,
         check=None, log=print, eight_out: dict | None = None):
    """Writes the files; returns the list of paths written. check: [(Picture, evened rgb)] to also write check pictures.
    eight_out: a dict that gets {slot: (indices, palette)}, the 8 bit textures as written."""
    name = safe_name(name or sub.name)
    os.makedirs(out_dir, exist_ok=True)
    paths = plan(sub, result, out_dir, name, mdl_copy)
    every_input = [sub.path] + list(inputs)
    if sub.kind == "mdl":
        from core.model import _tfile
        tp = _tfile(sub.path)
        if tp:
            every_input.append(tp)
    for p in paths.values():
        for q in every_input:
            if q and _same(p, q):
                raise ValueError("refusing to write %s: it is one of the input files" % p)
    written = []
    eight = {}
    for t in result.textures:
        s = sub.slots[t.slot]
        idx, pal = to_8bit(t.rgb, s, dither)
        eight[t.slot] = (idx, pal)
        with open(paths[("bmp", t.slot)], "wb") as f:
            f.write(bmp_bytes(idx, pal))
        Image.fromarray(t.rgb).save(paths[("png", t.slot)])
        written += [paths[("bmp", t.slot)], paths[("png", t.slot)]]
    if eight_out is not None:
        eight_out.update(eight)
    if "mdl" in paths:
        written += write_mdl_copy(sub, eight, paths["mdl"], paths.get("tmdl"), log)
    if check:
        cdir = os.path.join(out_dir, name + "_check")
        os.makedirs(cdir, exist_ok=True)
        for k, (p, e) in enumerate(check):
            tag = "%d_%s" % (k + 1, F.side_name(p.fit.angle).replace(" ", ""))
            m = (np.asarray(e, dtype=np.float64) * (0.25 + 0.75 * p.matte[:, :, None])).astype(np.uint8)
            fp = os.path.join(cdir, "matte_%s.png" % tag)
            Image.fromarray(m).save(fp)
            fp2 = os.path.join(cdir, "fit_%s.png" % tag)
            Image.fromarray(F.overlay(p.rgb, p.matte, sub.preview[0], p.fit, ghost=True, nor_tris=sub.preview[1])).save(fp2)
            written += [fp, fp2]
        for t in result.textures:
            fp = os.path.join(cdir, "seen_%s.png" % safe_name(sub.slots[t.slot].name))
            Image.fromarray(source_map(t)).save(fp)
            written.append(fp)
    for p in written:
        log("wrote " + p)
    return written


def source_map(t) -> np.ndarray:
    """The texture tinted by where each texel came from: green seen, blue mirrored, red filled, dark not on the model."""
    g = t.rgb.astype(np.float64) @ np.array([0.299, 0.587, 0.114])
    g = 60.0 + 0.6 * g
    out = np.stack([g, g, g], axis=2) * 0.5
    tint = {1: (60, 230, 90), 2: (70, 130, 255), 3: (255, 70, 60)}
    for k, c in tint.items():
        m = t.source == k
        out[m] = out[m] + np.array(c) * 0.5
    out[t.source == 0] *= 0.35
    return np.clip(out, 0, 255).astype(np.uint8)


def write_mdl_copy(sub, eight: dict, path: str, tpath: str | None, log=print):
    """A copy of the model (and its T file) with the new textures in their slots."""
    from core.model import _tfile
    main = bytearray(open(sub.path, "rb").read())
    tsrc = _tfile(sub.path) if tpath else None
    tdata = bytearray(open(tsrc, "rb").read()) if tsrc else None
    out = []
    for si, (idx, pal) in eight.items():
        s = sub.slots[si]
        buf = tdata if s.in_tfile else main
        hdr_textureindex = struct.unpack_from("<i", buf, 136 + 4 * 12)[0]
        o = hdr_textureindex + 80 * s.index
        flags, w, h, data = struct.unpack_from("<4i", buf, o + 64)
        if (w, h) != idx.shape[::-1]:
            raise ValueError("texture %s is %dx%d in the file but the new one is %dx%d" % (s.name, w, h, idx.shape[1], idx.shape[0]))
        buf[data:data + w * h] = np.ascontiguousarray(idx).tobytes()
        buf[data + w * h:data + w * h + 768] = np.ascontiguousarray(pal.astype(np.uint8)).tobytes()
    with open(path, "wb") as f:
        f.write(bytes(main))
    out.append(path)
    if tdata is not None and tpath:
        with open(tpath, "wb") as f:
            f.write(bytes(tdata))
        out.append(tpath)
    return out
