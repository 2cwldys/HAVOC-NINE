"""The before and after pictures: of the self-repair, drawn by SMAK (its `strip` command: an animation frame by frame; for
walk, run, crouch walk and idle, the model before the self-repair above the model after it, each row labelled), and of the
shaping, picture beside model (picture_beside(): for each view the picture, then the model before and after, each drawn at
the view's exact place with its own texture, unlit).
ASCII only.
"""
from __future__ import annotations

import os
import subprocess

from PIL import Image, ImageDraw

from mg import paths

WANT = ("walk", "run", "crouch walk", "idle")


def _strip(mdl: str, seq: str, out: str, count: int = 5):
    flags = getattr(subprocess, "CREATE_NO_WINDOW", 0) if os.name == "nt" else 0
    cmd = [paths.node(), str(paths.smak() / "bin" / "smak.mjs"), "strip", mdl, "-o", out, "--seq", seq, "--count", str(count),
           "--cols", str(count)]
    p = subprocess.run(cmd, capture_output=True, text=True, encoding="utf-8", errors="replace", creationflags=flags)
    if p.returncode != 0 or not os.path.isfile(out):
        raise RuntimeError("smak strip %s failed: %s" % (seq, (p.stderr or p.stdout or "").strip()[-300:]))


def _label(img: Image.Image, text: str) -> Image.Image:
    bar = 26
    out = Image.new("RGB", (img.width, img.height + bar), (16, 16, 20))
    out.paste(img.convert("RGB"), (0, bar))
    ImageDraw.Draw(out).text((8, 7), text, fill=(255, 210, 120))
    return out


def before_after(before_mdl: str, after_mdl: str, keys: list, out_dir: str, name: str, log=print,
                 labels=("BEFORE the self-repair", "AFTER the self-repair"), tag: str = "") -> list:
    """keys: [(word, sequence number, name, frames)] from mg/deform.py. Returns the pictures written (NAME_preview_TAGWORD.png)."""
    out = []
    for word in WANT:
        seq = next((n for w, _, n, _ in keys if w == word), None)
        if seq is None:
            continue
        a = os.path.join(out_dir, "%s_tmp_before.png" % name)
        b = os.path.join(out_dir, "%s_tmp_after.png" % name)
        try:
            _strip(before_mdl, seq, a)
            _strip(after_mdl, seq, b)
            top = _label(Image.open(a), "%s: %s (%s)" % (labels[0], word, seq))
            bot = _label(Image.open(b), "%s: %s (%s)" % (labels[1], word, seq))
            both = Image.new("RGB", (max(top.width, bot.width), top.height + bot.height), (16, 16, 20))
            both.paste(top, (0, 0))
            both.paste(bot, (0, top.height))
            path = os.path.join(out_dir, "%s_preview_%s%s.png" % (name, tag, word.replace(" ", "")))
            both.save(path)
            out.append(path)
        except Exception as e:  # noqa: BLE001
            log("preview %s: %s" % (word, e))
        finally:
            for t in (a, b):
                if os.path.isfile(t):
                    os.remove(t)
    return out


def side_by_side(before_png: str, after_png: str, out: str, labels=("BEFORE the self-repair", "AFTER the self-repair")) -> str:
    """The two six-view sheets, labelled, the before above the after."""
    top = _label(Image.open(before_png), labels[0])
    bot = _label(Image.open(after_png), labels[1])
    both = Image.new("RGB", (max(top.width, bot.width), top.height + bot.height), (16, 16, 20))
    both.paste(top, (0, 0))
    both.paste(bot, (0, top.height))
    both.save(out)
    return out



SIDE = 720.0           # picture_beside: a view's row is at most this tall (pixels)


def clear_colour(views) -> tuple:
    """Of a few strong colours, the one farthest from every colour the figures have."""
    import numpy as np
    px = np.concatenate([v.rgb[v.alpha > 0.9][::97].astype(np.float64) for v in views])
    best = None
    for c in ((255, 0, 255), (0, 255, 0), (0, 255, 255), (255, 120, 0)):
        d = float(np.percentile(np.linalg.norm(px - np.array(c, dtype=np.float64), axis=1), 0.5))
        if best is None or d > best[0] + 20.0:
            best = (d, c)
    return best[1]


def picture_beside(views, mades: list, labels: list, out: str) -> str:
    """For each view a row: the picture's cut-out, then each made model drawn at that view's place (its texture's own colours, no
    light), labelled, all on a colour no picture of the character has (clear_colour), so an open gap cannot be taken for
    leftover backdrop nor the other way round. mades: core.generate-style Made objects with fits and a subject."""
    import numpy as np

    from mg import paths
    paths.bmpgen()
    from core import testmodel as TM
    rows = []
    bg = clear_colour(views)
    for i, v in enumerate(views):
        h, w = v.alpha.shape
        a = v.alpha[..., None]
        pic = (v.rgb * a + np.array(bg) * (1 - a)).astype(np.uint8)
        cells = [_label(Image.fromarray(pic), "%s: the picture" % v.label)]
        for m, lab in zip(mades, labels):
            ft = m.fits[i]
            sub = m.subject
            rgb, _ = TM.render_unlit(sub, [m.texture], ft.angle, ft.s, ft.theta, ft.tx, ft.ty, w, h, bg=bg, noise=0.0)
            cells.append(_label(Image.fromarray(rgb), lab))
        row = Image.new("RGB", (sum(c.width for c in cells), max(c.height for c in cells)), (16, 16, 20))
        x = 0
        for c in cells:
            row.paste(c, (x, 0))
            x += c.width
        rows.append(row)
    k = min(1.0, SIDE / max(r.height for r in rows))
    rows = [r.resize((max(1, int(r.width * k)), max(1, int(r.height * k))), Image.LANCZOS) for r in rows]
    W = max(r.width for r in rows)
    H = sum(r.height for r in rows)
    sheet = Image.new("RGB", (W, H), (16, 16, 20))
    y = 0
    for r in rows:
        sheet.paste(r, (0, y))
        y += r.height
    sheet.save(out)
    return out
