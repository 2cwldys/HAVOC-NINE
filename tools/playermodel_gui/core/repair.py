"""The self-repair: after a model is made, the tool checks it against the original and fixes what it can by itself, on this computer,
with no AI service and nobody typing prompts.

Every fix is tried on a copy, scored with the look check (core/qa.py: the original and the made model drawn from six sides and compared
pixel by pixel, the head and the body apart), and kept only when the score got better by at least MIN_GAIN. A fix that makes anything
worse is thrown away, so the self-repair can only ever leave a model as good as it found it or better.

Work done by hand in the editors is never overwritten: once the picture is painted by hand ("texture" in Stage.edits) nothing here
bakes it again, and once the mesh is edited by hand ("mesh") nothing cuts it down again.

The fixes, in the order they are tried:
  1. More picture where it is wrong: the faces the look check finds most wrong get more texels in a new layout, and the picture is
     baked again.
  2. A sharper head: when the head is worse than the body, the head gets a bigger share of the picture.
  3. Bake errors: the faces still wrong are baked again from the nearest point of the original, not along the surface's normal (a ray
     can reach the wrong layer where two surfaces lie close, as a sleeve over a glove).
  4. A bigger picture (option, Options.upscale): when the original picture has fewer pixels for a part than the made picture gives it,
     the picture is made bigger first (core/upscale.py: the H9 Upscaler's local AI model when it is there, else built in).
  5. The texture repair model (option, Options.repair_model): the texels of faces still wrong are filled from the picture around them
     (core/inpaint.py).
  6. The shape (option, Options.repair_shape, slow): when the head's outline is off, the mesh is cut down again with more of the
     budget on the head, and with sharp edges held; the better of the two is kept if it beats what there is.
After the fixes the skin and the file are made again from what was kept.

A model whose picture was painted from pictures of the character (core/pictures.py) is checked against those pictures instead, and
its fixes paint it again from them (core/pictures.run_repair).
ASCII only.
"""
from __future__ import annotations

import copy
import time

import numpy as np
from PIL import Image

from core import bake as BK
from core import inpaint as IP
from core import mdl_write as W
from core import qa as Q
from core import texture as T
from core import upscale as UP

MIN_GAIN = 0.01          # a fix must lower the score by at least this share of it to be kept
WRONG = 0.08             # a face with more than this share of bad pixels counts as wrong
MIN_PX = 12              # ... when the look check saw it over at least this many pixels


def head_z(st):
    """The neck height of the original mesh, in its own units: where the look check splits the head from the body."""
    if st.src_neck is None:
        from core import align as A
        from core import decimate as D
        s = st.src
        qp, _, qf = D.quick_reduce(s.pos, s.uv, s.faces, 30000)
        st.src_neck = A.landmarks(qp, qf).neck
    return st.src_neck


def check(st, images: bool = False):
    """The look check of the stage as it is: the original against the cut-down mesh with its finished (palette) picture."""
    s = st.src
    p, u, f = st.dec
    r = Q.compare(s.pos, s.uv, s.faces, np.asarray(s.texture.convert("RGB")), p, u, f, st.tex_rgb, head_z=head_z(st), images=images)
    r["score"] = Q.score(r)
    return r


def _wrong(r, share=WRONG):
    return (r["face_bad"] > share) & (r["face_px"] >= MIN_PX)


def _quiet(msg):
    return None


class _Run:
    def __init__(self, st, opt, log, check_fn=None):
        self.st, self.opt, self.log = st, opt, log
        self.check = check_fn or check
        self.best = st.qa if st.qa is not None else self.check(st)
        self.kept = []

    def attempt(self, name, fn):
        """Runs fn on a copy of the stage; keeps the copy when the look check says it is better."""
        t0 = time.time()
        trial = copy.copy(self.st)
        trial.tuned = dict(self.st.tuned)
        try:
            ok = fn(trial)
        except Exception as e:  # noqa: BLE001  a fix that fails is left out, the model stays as it was
            self.log("self-repair: %s failed (%s); left out" % (name, e))
            return False
        if ok is False:
            return False
        r = self.check(trial)
        gain = (self.best["score"] - r["score"]) / max(self.best["score"], 1e-9)
        took = time.time() - t0
        if gain >= MIN_GAIN:
            self.log("self-repair: %s -- better, kept (score %.4f to %.4f, %.0f s)" % (name, self.best["score"], r["score"], took))
            trial.qa = r
            self.st, self.best = trial, r
            self.kept.append(name)
            return True
        self.log("self-repair: %s -- not better, thrown out (score %.4f to %.4f, %.0f s)" % (name, self.best["score"], r["score"], took))
        return False


def _retexture(opt, **kw):
    from core import build as B

    def fn(t):
        B.stage_texture(t, opt, _quiet, **kw)
    return fn


def run(st, opt, log=print):
    """Checks the made model and keeps every fix that makes it look more like the original. The stage is updated in place (its model
    file too, when anything was kept). Returns the list of fixes kept. A model painted from pictures (core/pictures.py) is checked
    against the pictures and repaired there, by the same rules."""
    from core import build as B
    if getattr(st, "pictures", None):
        from core import pictures as PI
        return PI.run_repair(st, opt, log)
    if st.src is None or st.dec is None or st.tex_rgb is None:
        return []
    t0 = time.time()
    st.qa = check(st)
    log(Q.summary(st.qa))
    R = _Run(st, opt, log)
    can_bake = "texture" not in st.edits and "mesh" not in st.edits and len(st.dec[2]) < st.src.tri_count
    if not can_bake:
        log("self-repair: the picture or the mesh was changed by hand, so it is left as it is")
    if can_bake:
        # 1. more picture where it is wrong
        wrong = _wrong(R.best)
        if wrong.any():
            fb = R.best["face_bad"]
            fw = 1.0 + 1.5 * np.clip((fb - WRONG) / 0.3, 0.0, 1.0) * (R.best["face_px"] >= MIN_PX)
            prev = R.st.tuned.get("face_weight")
            if prev is not None and len(prev) == len(fw):
                fw = np.maximum(fw, prev)
            R.attempt("more picture for %d faces that look wrong" % int(wrong.sum()), _retexture(opt, face_weight=fw))
        # 2. a sharper head
        h, b = R.best["head"], R.best["body"]
        if h["bad"] > 1.2 * b["bad"]:
            hd = float(R.st.tuned.get("head_detail", opt.head_detail))
            new = min(4.5, hd * 1.4)
            if new > hd + 0.05:
                def sharper(t, new=new):
                    t.tuned["head_detail"] = new
                    B.stage_texture(t, opt, _quiet)
                R.attempt("a bigger share of the picture for the head (%.1f to %.1f)" % (hd, new), sharper)
        # 3. bake errors: the faces still wrong from the nearest point only
        wrong = _wrong(R.best, 0.2)
        if wrong.any():
            R.attempt("%d faces baked again from the nearest point" % int(wrong.sum()), _retexture(opt, nearest_faces=wrong))
        # 4. a bigger picture
        if opt.upscale:
            s = R.st.src
            p, u, f = R.st.dec
            size = R.st.tex_rgb.shape[0]
            whole, head = UP.ratio(s.pos, s.uv, s.faces, s.texture.size, p, u, f, (size, size), head_z(R.st))
            low = min(x for x in (whole, head) if x is not None)
            log("self-repair: the original picture has %.2f of its pixels per made texel (head %s)"
                % (whole, "%.2f" % head if head is not None else "?"))
            if low < 1.0:
                factor = 2 if low > 0.5 else 4
                big, how = UP.upscale(s.texture, factor, log=log)
                log("self-repair: picture made %d times bigger by %s" % (factor, how))
                R.attempt("the picture made bigger", _retexture(opt, picture=big))
        # 5. the texture repair model
        if opt.repair_model:
            wrong = _wrong(R.best, 0.25)
            if wrong.any():
                def heal(t, wrong=wrong):
                    p, u, f = t.dec
                    size = t.baked.shape[0]
                    owner = BK.texel_faces(u, f, size)
                    hole = (owner >= 0) & wrong[np.maximum(owner, 0)]
                    if not hole.any():
                        return False
                    # pieces come from nearby texels of the model's own faces, never from the gaps or other wrong faces
                    near = hole.copy()
                    for _ in range(24):
                        g = np.pad(near, 1)
                        near = near | g[:-2, 1:-1] | g[2:, 1:-1] | g[1:-1, :-2] | g[1:-1, 2:]
                    src = near & (owner >= 0) & ~hole
                    t.baked = IP.fill(t.baked, hole, src)
                    t.tex_pixels, t.tex_palette, t.tex_rgb = T.prepare(Image.fromarray(t.baked), opt.texture_size, opt.dither, None)
                R.attempt("the texture repair model on %d faces still wrong" % int(wrong.sum()), heal)
    # 6. the shape
    if opt.repair_shape and "mesh" not in st.edits and "texture" not in st.edits:
        h, b = R.best["head"], R.best["body"]
        if h["silhouette"] > max(0.025, 1.3 * b["silhouette"]):
            for name, change in (("more of the triangle budget on the head", {"head_shape": max(1.0, opt.head_shape) * 1.6}),
                                 ("sharp edges held", {"crease": 10.0})):
                o2 = B.Options(**{**opt.__dict__, **change, "auto_repair": False})

                def reshape(t, o2=o2):
                    t.tuned = {k: v for k, v in t.tuned.items() if k in ("picture", "head_detail")}
                    B.stage_decimate(t, o2, _quiet)
                    B.stage_align(t, o2, _quiet)
                    B.stage_texture(t, o2, _quiet)
                    B.stage_skin(t, o2, _quiet)
                    mesh = B.assemble(t.skinned, t.donor, t.tex_pixels.shape[1], t.tex_pixels.shape[0], o2.name)
                    if len(mesh.verts) > W.MAX_VERTS:
                        log("self-repair: cut down again, the model has %d vertices, over the engine's %d; left out" % (len(mesh.verts), W.MAX_VERTS))
                        return False
                R.attempt("the mesh cut down again with %s" % name, reshape)
    if R.kept:
        st2 = R.st
        B.stage_skin(st2, opt, _quiet)
        B.stage_write(st2, opt, _quiet)
        # the caller holds the original stage object: everything the fixes changed goes back into it
        st.__dict__.update(st2.__dict__)
    st.qa = R.best
    log("self-repair: %s in %.0f s. %s" % ("kept " + ", ".join(R.kept) if R.kept else "nothing made it better", time.time() - t0,
                                          Q.summary(R.best)))
    return R.kept
