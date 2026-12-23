"""The self test: known models drawn from the five sides an image generator's turnaround shows (front, front-right three quarter,
right profile on top; back, back-right three quarter below), on one flat backdrop in one picture, made into a model again, and
the result measured against what was drawn.

  Models: the BMP generator's made-up character (an A-pose, arms away from the body), and when it is found the default
  skeleton's own model (The Specialists' player.mdl, or the playermodel maker's donor) standing in its standard idle pose with its
  own textures (arms close to the body, a long coat).

  Checks, per model:
    * five figures found on the picture (and the sides the guess gives, told, not checked: the sides are given)
    * the mesh's outline against each figure's, before the self-repair: overlap (intersection over union) at least
      OVERLAP_MIN per view (after it, told: the self-repair moves limbs onto the skeleton and opens gaps on purpose)
    * the volume against the true body's (told; for the closed made-up character checked at least VOLUME_MIN): the visual hull
      is bigger wherever a hollow hides from every view
    * the look against the pictures (the BMP generator's: colour off, bad share, shape off; told)
    * the .mdl: SMAK's check passes, it reads back (core/mdl_read.py) with the made mesh's triangles, the skeleton's bones and
      animations, and its points posed as bound within READBACK_MAX units of the mesh put in
    * the shaping (mg/shape.py): the outlines after it at least OVERLAP_MIN on average, the numbers before and after told
    * the self-repair: the deformation through the key animations no more than before and at most DEFORM_MAX, no open edge
      (hole), every limb bone (upper arm, forearm, hand, thigh, calf, foot, each side) carrying points, and the before and after
      pictures written; the webs, the joints' distances and the pinched edges told
  Pictures with transparency (transparent(), drawn shapes): black under the soft edge never reaches the colours, a haze and specks go,
  a hole eaten into the shirt is filled when it holds a colour and the gaps stay open, a painted checkerboard and a transparent frame
  fall back to the ordinary cut-out, and a set may mix them.
    * the mend in Blender (mg/blmend.py), when Blender is there: it ran, and what it kept is no worse; without Blender (tried by hiding it)
      the model stays as the self-repair left it
    * a mend by area (mg/touch.py), when Blender is there: the areas listed, a picture aimed at one, one area smoothed and the .mdl
      written again, and undo puts every file back byte for byte
    * the repair loop (mg/heal.py): the make's own ran; the made-up character broken on purpose (a torn elbow, an arm on the chest's bones, a
      hole) comes out mended, in more than one step; with crumpled legs and 4 steps allowed it stops at the cap and says STILL BROKEN
    * the whole repair of a finished model (heal.repair), through the command line's own code and through a session with the MCP server:
      the file broken on purpose (no bone controllers, a wrong hit box, triangles facing inward) and the shape (spikes): SMAK's test finds each,
      SMAK mends the file's, Blender the shape's, SMAK's new test proves it; without Blender the shape's stays and it says STILL BROKEN
  And the MCP server answers initialize and tools/list with its tools.
ASCII only.
"""
from __future__ import annotations

import io
import json
import os
import shutil
import tempfile
import time

import numpy as np
from PIL import Image

from mg import paths

paths.bmpgen()
from core import fit as F  # noqa: E402
from core import render as R  # noqa: E402

OVERLAP_MIN = 0.90
DEFORM_MAX = 1.5         # the deformation after the self-repair (mg/deform.py) may be at most this, and no more than before
VOLUME_MIN = 0.70
READBACK_MAX = 0.05
SIDES = ("front", "front-right", "right", "back", "back-right")


def turnaround(sub, textures, path: str, bg=(200, 202, 208), px: float = 480.0):
    """The model drawn unlit from the five sides into one picture, three on top and two below, on one flat backdrop."""
    from core import testmodel as TM
    from mg import views as VW
    H = float(sub.height)
    s = px / H
    P = sub.pos.reshape(-1, 3)
    half = float(np.hypot(P[:, 0], P[:, 1]).max()) * s
    tw, th = int(2 * half + 60), int(px + 80)
    rng = np.random.default_rng(7)
    canvas = np.clip(np.array(bg, np.float64)[None, None] + rng.normal(0, 1.5, (2 * th, 3 * tw, 3)), 0, 255).astype(np.uint8)
    sils = []
    for n, side in enumerate(SIDES):
        rgb, sil = TM.render_unlit(sub, textures, VW.ANGLE[side], s, 0.0, tw / 2.0, th - 40.0, tw, th, bg=bg, noise=1.5, seed=n + 3)
        r, c = divmod(n, 3)
        canvas[r * th:(r + 1) * th, c * tw:(c + 1) * tw] = rgb
        sils.append(sil)
    Image.fromarray(canvas).save(path)
    return sils


def solid(tris: np.ndarray, lo, step: float, shape) -> np.ndarray:
    """Voxels (shape) inside a closed mesh, by the parity of its crossings along +X."""
    nx, ny, nz = shape
    sx = ((tris[:, :, 1] - lo[1]) / step).astype(np.float64)
    sy = ((tris[:, :, 2] - lo[2]) / step).astype(np.float64)
    dx = (tris[:, :, 0] - lo[0]).astype(np.float64) + 1.0
    tog = np.zeros((ny * nz, nx + 1), dtype=np.int32)
    for tid, pidx, b0, b1, b2 in R._frags(sx, sy, dx, ny, nz, lambda a: np.ones(len(a), dtype=bool)):
        x = b0 * dx[tid, 0] + b1 * dx[tid, 1] + b2 * dx[tid, 2] - 1.0
        i0 = np.clip(np.ceil(x / step - 0.5).astype(np.int64), 0, nx)
        np.add.at(tog, (pidx, i0), 1)
    inside = (np.cumsum(tog[:, :nx], axis=1) % 2).astype(bool)        # (nz * ny pixels, nx): pixel = z * ny + y
    return inside.reshape(nz, ny, nx).transpose(2, 1, 0)


def volume_overlap(true_tris: np.ndarray, made_tris: np.ndarray, step: float) -> float:
    allp = np.concatenate([true_tris.reshape(-1, 3), made_tris.reshape(-1, 3)])
    lo = allp.min(axis=0) - 2 * step
    shape = tuple(int(np.ceil(v)) for v in (allp.max(axis=0) + 2 * step - lo) / step)
    a = solid(true_tris, lo, step, shape)
    b = solid(made_tris, lo, step, shape)
    u = (a | b).sum()
    return float((a & b).sum()) / float(u) if u else 0.0


def _normalised(tris: np.ndarray, height: float) -> np.ndarray:
    """Feet on 0, the middle of the box on x = y = 0, `height` tall."""
    P = tris.reshape(-1, 3).astype(np.float64)
    lo, hi = P.min(axis=0), P.max(axis=0)
    k = height / (hi[2] - lo[2])
    c = np.array([(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, lo[2]])
    return ((P - c) * k).reshape(tris.shape)


SKIN, SHIRT, COAT, LEGS = (205, 150, 120), (236, 236, 232), (150, 40, 40), (40, 60, 130)


def _drawn(side: str, big: int = 4, tank: bool = False):
    """A figure of drawn shapes, 240 x 480: (rgb, how solid 0..1, its white shirt). Gaps between the arms and the body and between the legs.
    tank: with a grey rod on the back, 24 wide and 28 deep."""
    from PIL import ImageDraw
    W, H = 240, 480
    im, al, sh = (Image.new(m, (W * big, H * big), 0) for m in ("RGB", "L", "L"))
    d, a, s = ImageDraw.Draw(im), ImageDraw.Draw(al), ImageDraw.Draw(sh)

    def put(kind, box, col):
        box = [big * x for x in box]
        for q, c in ((d, col), (a, 255)):
            getattr(q, kind)(box, fill=c)

    if side in ("front", "back"):
        put("rectangle", (60, 90, 180, 110), COAT)                      # the shoulders
        put("rectangle", (60, 110, 80, 270), COAT)                      # the arms, joined to the hips by the hands
        put("rectangle", (160, 110, 180, 270), COAT)
        put("rectangle", (60, 255, 180, 275), SKIN)
        put("rectangle", (92, 100, 148, 290), COAT)
        put("rectangle", (92, 280, 114, 450), LEGS)
        put("rectangle", (126, 280, 148, 450), LEGS)
        if side == "front":
            put("rectangle", (106, 130, 134, 220), SHIRT)
            s.rectangle([big * x for x in (106, 130, 134, 220)], fill=255)
    else:
        put("rectangle", (98, 90, 142, 290), COAT)
        put("rectangle", (104, 280, 136, 450), LEGS)
    put("ellipse", (98, 30, 142, 95), SKIN)
    if tank and side != "front":
        put("rectangle", {"back": (108, 130, 132, 240), "right": (70, 130, 98, 240), "left": (142, 130, 170, 240)}[side], (150, 152, 158))
    im, al, sh = (np.asarray(q.resize((W, H), Image.BOX)) for q in (im, al, sh))
    a = al.astype(np.float64) / 255.0
    rgb = np.clip(im / np.maximum(a, 1e-3)[..., None], 0, 255)
    rng = np.random.default_rng(11)
    return np.clip(rgb + rng.normal(0, 1.0, rgb.shape) * (a[..., None] > 0), 0, 255), a, sh > 127


def transparent(result, tmp: str):
    """The cut-out of pictures with transparency, on drawn shapes."""
    from mg import parts as PT
    from mg import views as VW
    sides = ["front", "back", "right"]
    true = {s: _drawn(s) for s in sides}

    def save(side, under, alpha=None, tag="t"):
        """The figure over `under` (a colour or a picture) with that alpha; alpha False: no transparency in the file."""
        rgb, a, _ = true[side]
        u = np.broadcast_to(np.asarray(under, dtype=np.float64), rgb.shape)
        mix = np.clip(rgb * a[..., None] + u * (1.0 - a[..., None]), 0, 255).astype(np.uint8)
        p = os.path.join(tmp, "%s_%s.png" % (tag, side))
        if alpha is False:
            Image.fromarray(mix).save(p)
        else:
            al = np.clip(255.0 * (a if alpha is None else alpha) + 0.5, 0, 255).astype(np.uint8)
            Image.fromarray(np.dstack([mix, al])).save(p)
        return p

    def cut(paths_):
        lines = []
        return VW.from_pictures(paths_, sides, lines.append), "\n".join(lines)

    def overlap(v, a):
        ys, xs = np.nonzero(a > 0.5)
        t_ = a[ys.min():ys.max() + 1, xs.min():xs.max() + 1] > 0.5
        m = v.alpha > 0.5
        ys, xs = np.nonzero(m)
        m = m[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
        h, w = max(m.shape[0], t_.shape[0]), max(m.shape[1], t_.shape[1])
        m, t_ = (np.pad(q, ((0, h - q.shape[0]), (0, w - q.shape[1]))) for q in (m, t_))
        return float((m & t_).sum()) / float((m | t_).sum())

    def worst(vs):
        return min(overlap(v, true[s][1]) for v, s in zip(vs, sides))

    black, green = (cut([save(s, under) for s in sides])[0] for under in ((0, 0, 0), (0, 255, 0)))
    off = max(float(np.abs(p.rgb.astype(np.float64) - q.rgb).max()) for p, q in zip(black, green))
    result(min(worst(black), worst(green)) >= 0.99 and off <= 6.0,
           "transparency with black or a green backdrop under it: outlines %.3f and %.3f, the colours the same to %.0f of 255 at every pixel"
           % (worst(black), worst(green), off))
    rng = np.random.default_rng(3)
    hazy = []
    for s in sides:
        a = true[s][1]
        haze = np.where(a > 0, a, 0.3 * (np.abs(np.arange(240) - 120.0) < 100)[None, :])
        spots = (rng.random(a.shape) > 0.9995) & ~PT._dil(a > 0, 2)        # apart from the figure
        hazy.append(save(s, (0, 0, 0), np.where(spots, 1.0, haze)))
    vs, said = cut(hazy)
    result(worst(vs) >= 0.98 and "haze" in said and "specks" in said, "a haze and specks round the figure: outlines %.3f, said so" % worst(vs))
    shirt = true["front"][2]
    for name, under, fill in (("holds its colour", (250, 250, 250), True), ("was wiped", (0, 0, 0), False)):
        p = [save(s, under, np.where(shirt, 0.0, true[s][1]) if s == "front" else None) for s in sides]
        if not fill:
            im = np.asarray(Image.open(p[0])).copy()
            im[im[:, :, 3] == 0] = 0
            Image.fromarray(im).save(p[0])
        vs, said = cut(p)
        got, want = overlap(vs[0], true["front"][1]), overlap(vs[0], np.where(shirt, 0.0, true["front"][1]))
        result((got if fill else want) >= 0.98 and ("holes in the figure filled" in said) == fill and ("HOLES LEFT" in said) != fill,
               "a shirt eaten by a background remover that %s: %s; outline with the shirt %.3f, without %.3f, the gaps stay open"
               % (name, "filled" if fill else "left out, said so", got, want))
    yy, xx = np.mgrid[0:480, 0:240]
    board = np.where(((yy // 12 + xx // 12) % 2 == 0)[..., None], 255.0, 204.0) * np.ones(3)
    vs, said = cut([save(s, board, False) for s in sides])
    result(worst(vs) >= 0.95 and "painted" in said, "a painted checkerboard without transparency: cut out the ordinary way, outlines %.3f, said so" % worst(vs))
    frame = np.zeros((480, 240))
    frame[12:-12, 12:-12] = 1.0
    vs, said = cut([save(s, (110, 180, 110), frame) for s in sides])
    result(worst(vs) >= 0.97 and "only a frame" in said, "a transparent frame round a picture with a backdrop: cut out the ordinary way, outlines %.3f, said so"
           % worst(vs))
    vs, said = cut([save("front", (0, 0, 0)), save("back", (110, 180, 110), False), save("right", (0, 0, 0))])
    ways = [(v.matte or {}).get("how") for v in vs]
    result(worst(vs) >= 0.97 and ways == ["own", "measured", "own"], "a set that mixes both: %s, outlines %.3f" % (", ".join(str(w) for w in ways), worst(vs)))


def _mcp_round(result):
    from core import mcp_protocol as P
    from mg import mcp
    msgs = [{"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {"protocolVersion": "2025-06-18", "capabilities": {},
                                                                           "clientInfo": {"name": "selftest", "version": "1"}}},
            {"jsonrpc": "2.0", "method": "notifications/initialized"},
            {"jsonrpc": "2.0", "id": 2, "method": "tools/list"}]
    stdin = io.BytesIO(("\n".join(json.dumps(m) for m in msgs) + "\n").encode("ascii"))
    stdout = io.BytesIO()
    P.serve(mcp.tools(tempfile.gettempdir(), None), {"name": "h9modelgen", "version": "1"}, mcp.INSTRUCTIONS, stdin, stdout,
            lambda line: None)
    answers = [json.loads(x) for x in stdout.getvalue().decode("ascii").splitlines() if x.strip()]
    names = sorted(t["name"] for a in answers if a.get("id") == 2 for t in a["result"]["tools"])
    result(names == ["act", "actions", "areas", "finish", "guide", "look", "look_at", "make", "mend", "repair", "report", "test", "undo", "views"], "the MCP server answers initialize and tools/list: %s" % ", ".join(names))


def _mends(tag, r, say, result):
    """The mend of the make r, the same make's without Blender, and a mend by area."""
    from mg import blender as BL
    from mg import pipeline as PL
    from mg import toolkit as TK
    from mg import touch as T
    rr, md, made, bound = r["repair"], r.get("mend") or {}, r["made"], r["bound"]
    if BL.find() is None:
        result(md.get("why") == "no Blender", "%s: no Blender here: the mend was left out and said so (the mends by area are not tested)" % tag)
        return
    g = md.get("rings") or {}
    result("rings" in md and (not md["kept"] or g["after"] < g["before"]), "%s: the mend in Blender: %s" % (
        tag, "%s kept, deformation over every animation %.3f -> %.3f" % (g.get("plan"), g["before"], g["after"]) if md.get("kept") else
        "ran, nothing kept (%s)" % (md.get("why") or "no plan was better")))
    find, lines = BL.find, []
    try:
        BL.find = lambda given=None: None
        m2, b2 = PL._mend({}, rr, made, bound, bound.skel.mdl, r["views"], 2000, os.path.dirname(r["files"]["mdl"]), tag, None, [], lines.append)
    finally:
        BL.find = find
    result(m2 is made and b2 is bound and "no Blender" in " ".join(lines), "%s: with Blender hidden the model stays as it was: %s" % (tag, "; ".join(lines)))
    out = os.path.dirname(r["files"]["mdl"])

    def files():
        return {p: open(p, "rb").read() for p in T._files(out, tag)}
    was = files()
    rows = T.areas(out, tag)
    pic = T.look(out, tag, "left knee", "run")
    r2 = T.mend(out, tag, "left knee", "smooth", 2, log=lambda m: say("      " + m))
    now = files()
    changed = [os.path.splitext(p)[1] for p in was if now.get(p) != was[p]]
    said = T.undo(out, tag)
    result(len(rows) > 20 and os.path.isfile(pic) and os.path.isfile(r2["picture"]) and ".mdl" in changed and files() == was,
           "%s: %d areas (worst: %s %.2f); the left knee smoothed with %s: %s; undone, every file as before (%s)"
           % (tag, len(rows), rows[0][0], rows[0][1], r2["with"], r2["said"], said))
    result(TK.find() is None or r2["with"] == "the Blender toolkit", "%s: the Blender toolkit: %s" % (tag, TK.status()))


def broken_on_purpose(w):
    """A made model (mg/touch.py's Work) with a torn left elbow (its points on either bone at random), the right arm on the chest's bones, and
    a hole in the back; and the number of open edges the hole has."""
    import copy
    from mg import mesh as M
    from mg import touch as T
    made, bound, sk = w.made, copy.copy(w.bound), w.bound.skel
    rng = np.random.default_rng(5)
    wid, first, _ = T.RG.welded(bound.pos, made.faces)
    B = bound.bone.copy()
    elbow = np.nonzero(T.points_of("left elbow", made, bound))[0]
    B[elbow] = np.where(rng.random(len(first))[wid[elbow]] < 0.5, sk.bone("upperarm", "L"), sk.bone("forearm", "L"))
    arm = [b for b in range(len(sk.role)) if str(sk.side[b]) == "R" and sk.kind[b] == "arm"]
    chest = T.points_of("chest", made, bound)
    B[np.isin(B, arm)] = int(np.bincount(bound.bone[chest]).argmax())
    bound.bone = B
    m2 = copy.copy(made)
    back = T.points_of("back", made, bound)
    c = made.pos[back].mean(axis=0)
    near = np.linalg.norm(made.pos[made.faces].mean(axis=1) - (c + [0.0, 3.0, 0.0]), axis=1)
    m2.faces = np.delete(made.faces, np.argsort(near)[:4], axis=0)
    m2.subject = M.subject(m2.name, m2.paint_pos(), m2.uv, m2.faces, m2.size, m2.height)
    bound.faces = m2.faces
    return w.but(m2, bound, w.vparts), M.edges(m2.faces, m2.pos)[0]


def _loop(tag, r, say, result):
    """The repair loop on models broken on purpose: one that can be mended, one that cannot."""
    import copy
    from mg import blender as BL
    from mg import heal as H
    from mg import mesh as M
    from mg import touch as T
    lp = r.get("loop") or {}
    result(bool(lp) and not lp.get("failed"), "%s: the repair loop of the make: %s" % (tag, H.words(lp)[0] if lp and not lp.get("failed") else lp.get("failed")))
    if BL.find() is None:
        say("      %s: no Blender here: the loop's own tests are left out" % tag)
        return
    tell = lambda m: say("      " + m)  # noqa: E731
    out = os.path.dirname(r["files"]["mdl"])
    good = T.Work(r["made"], r["bound"], r["repair"]["after"].vparts, r["views"], 2000, out, tag)
    was = {(f["kind"], f["area"]) for f in H.faults(H.Measured(good))}
    w, edges = broken_on_purpose(good)
    m0 = H.Measured(w)
    kinds = {f["kind"] for f in H.faults(m0)}
    w2, rep = H.run(w, 40, 30.0, tell)          # capped by steps, not by the clock: a busy PC must not change the answer
    m1 = H.Measured(w2)
    # (the made-up figure is a crude one: a few of its areas are over the limits as made, and one just over it after this is no failure)
    left = [f for f in H.faults(m1) if (f["kind"], f["area"]) not in was and not (f["kind"] == "deform" and f["value"] <= 1.15 * f["limit"])]
    result({"hole", "no bone", "deform"} <= kinds and not left and rep["kept"] > 1 and m1.holes == 0 and m1.coverage == 12 and T.fits(w2) is None
           and rep["repaired"] == (not H.faults(m1)),
           "%s broken on purpose (a torn elbow, an arm on the chest's bones, a hole of %d edges): %d steps, %d kept: deformation %.3f -> %.3f, "
           "open edges %d -> %d, limb bones with points %d -> %d%s; it says: %s" % (tag, edges, rep["steps"], rep["kept"], m0.deform, m1.deform, m0.holes, m1.holes,
           m0.coverage, m1.coverage, "; NOT mended: " + ", ".join(f["area"] for f in left) if left else "", H.words(rep)[0]))
    # crumpled legs: no way of the loop's can bring them back
    m3, b3 = copy.copy(r["made"]), copy.copy(r["bound"])
    wid, first, _ = T.RG.welded(b3.pos, m3.faces)
    legs = m3.pos[:, 2] < 0.4 * m3.height
    m3.pos = m3.pos + np.where(legs[:, None], np.random.default_rng(6).normal(0.0, 3.0, (len(first), 3))[wid], 0.0)
    b3.pos = T.RG.to_model(m3.pos, b3.fit.xf)
    m3.subject = M.subject(m3.name, m3.paint_pos(), m3.uv, m3.faces, m3.size, m3.height)
    _, rep = H.run(good.but(m3, b3, good.vparts), 4, 30.0, tell)
    said = H.words(rep)
    result(not rep["repaired"] and rep["stopped"].startswith("the cap of 4 steps") and rep["steps"] == 4 and said[0].startswith("STILL BROKEN") and len(said) > 1
           and any(f["tried"] for f in rep["broken"]), "%s with crumpled legs, 4 steps allowed: it stops and says so: %s" % (tag, " / ".join(x.strip() for x in said[:3])))


def spoil(mdl: str):
    """A written .mdl broken on purpose, byte by byte (so that SMAK does not test its own work): the bone controllers gone, the first hit box a
    hundred units off, and every tenth single triangle turned round. How many were turned."""
    import struct
    b = bytearray(open(mdl, "rb").read())
    i32 = lambda at: struct.unpack_from("<i", b, at)[0]  # noqa: E731
    struct.pack_into("<i", b, 148, 0)                     # numbonecontrollers
    box = i32(160)                                        # hitboxindex: bone, group, min, max
    for k in range(2, 8):
        struct.pack_into("<f", b, box + 4 * k, struct.unpack_from("<f", b, box + 4 * k)[0] + 100.0)
    n = turned = 0
    for p in range(i32(204)):
        part = i32(208) + 76 * p
        for m in range(i32(part + 64)):
            model = i32(part + 72) + 112 * m
            for h in range(i32(model + 72)):
                at = i32(i32(model + 76) + 20 * h + 4)
                while True:
                    c = struct.unpack_from("<h", b, at)[0]
                    at += 2
                    if not c:
                        break
                    if abs(c) == 3:
                        n += 1
                        if n % 10 == 1:
                            b[at:at + 8], b[at + 8:at + 16] = b[at + 8:at + 16], b[at:at + 8]
                            turned += 1
                    at += 8 * abs(c)
    with open(mdl, "wb") as f:
        f.write(b)
    return turned


def _spiky(out, tag):
    """The made model with eight points of the left thigh pulled eight units out, written as a mend writes it."""
    import copy
    from mg import mesh as M
    from mg import touch as T
    w, meta = T.work_of(out, tag)
    made, bound = copy.copy(w.made), copy.copy(w.bound)
    wid, first, _ = T.RG.welded(bound.pos, made.faces)
    on = np.unique(wid[T.points_of("left thigh", made, bound)])
    c = made.pos[first[on]].mean(axis=0)
    out_ = np.zeros((len(first), 3))
    for k in on[np.linspace(0, len(on) - 1, 8).astype(np.int64)]:
        d = (made.pos[first[k]] - c) * (1.0, 1.0, 0.0)
        out_[k] = 8.0 * d / max(np.linalg.norm(d), 1e-6)
    made.pos = made.pos + out_[wid]
    if made.pos_paint is not None:
        made.pos_paint = made.pos_paint + out_[wid]
    bound.pos = T.RG.to_model(made.pos, bound.fit.xf)
    made.subject = M.subject(made.name, made.paint_pos(), made.uv, made.faces, made.size, made.height)
    T.write(w.but(made, bound, w.vparts), meta["skeleton"], lambda m: None)


def _cli(argv):
    """(the exit code, the one JSON object) of `h9modelgen ARGV --json`, by the command line's own code."""
    import contextlib
    from mg import cli
    got, log = io.StringIO(), io.StringIO()
    with contextlib.redirect_stdout(got), contextlib.redirect_stderr(log):
        code = cli.on_model(argv[0], argv[1:] + ["--json"])
    lines = got.getvalue().strip().splitlines()
    return code, json.loads(lines[-1]) if len(lines) == 1 else {"not one object": lines[:3], "log": log.getvalue()[-400:]}


def _flow(tag, r, tmp, say, result):
    """The whole repair of a finished model, by the command line and by the MCP server."""
    from mg import blender as BL
    from mg import smaktest as ST
    from mg import touch as T
    src, out = os.path.dirname(r["files"]["mdl"]), os.path.join(tmp, tag + "_flow")
    shutil.copytree(src, out, ignore=shutil.ignore_patterns("undo_*", "*_check"))
    mdl = os.path.join(out, tag + ".mdl")
    row = lambda d, t: next(x for x in d["tests"] if x["test"] == t)  # noqa: E731
    code, good = _cli(["test", mdl])
    was = {t["test"] for t in good["tests"] if not t["ok"]}
    result(code == (3 if was else 0) and len(good["tests"]) >= 14 and os.path.isfile(good["pictures"][0]) and not was - {"torn", "spikes"},
           "%s: command line, test: exit %d, %d tests%s" % (tag, code, len(good.get("tests", [])), ", not ok as made: " + ", ".join(sorted(was)) if was else ", all ok"))
    # 1. the file broken: SMAK's
    n = spoil(mdl)
    code, bad = _cli(["test", mdl])
    want = {"controllers", "hitboxes", "winding"}
    found = {t["test"] for t in bad["tests"] if not t["ok"]}
    result(code == 3 and want <= found, "%s broken on purpose in the file (no controllers, a hit box off, %d triangles turned): found: %s" % (tag, n, ", ".join(sorted(found - was))))
    code, rep = _cli(["repair", mdl, "--steps", "0"])
    by = {s["action"]: (s["done by"], s["kept"]) for s in rep["steps"]}
    result(all(by.get(a) == ("SMAK", True) for a in ("controllers", "hitboxes", "surface")) and {t["test"] for t in rep["tests"] if not t["ok"]} <= was and code in (0, 3)
           and (code == 0) == rep["finished"], "%s: repaired by SMAK, proven by its new test: %s; exit %d" % (tag, ", ".join("%s %s" % (a, "kept" if k else "undone") for a, (_, k) in by.items()), code))
    # 2. the shape broken: Blender's
    if BL.find() is None:
        say("      %s: no Blender here: the shape's part of the repair is left out" % tag)
        return
    _spiky(out, tag)
    shape = {p: open(p, "rb").read() for p in T._files(out, tag)}
    code, bad = _cli(["test", mdl])
    result(code == 3 and not row(bad, "spikes")["ok"], "%s with spikes on the left thigh: found: %s" % (tag, row(bad, "spikes")["said"]))
    find = BL.find
    try:
        BL.find = lambda given=None: None
        code, rep = _cli(["repair", mdl, "--minutes", "30"])
    finally:
        BL.find = find
    result(code == 3 and not rep["finished"] and any("Blender" in x for x in rep["left out"]) and any(b["kind"] == "spikes" for b in rep["broken"]),
           "%s, Blender hidden: still broken and it says so (exit %d): %s" % (tag, code, "; ".join(rep["left out"])[:120]))
    for p, d in shape.items():
        with open(p, "wb") as f:
            f.write(d)
    code, rep = _cli(["repair", mdl, "--steps", "6", "--minutes", "30"])
    mine = [s for s in rep["steps"] if s["done by"] == "Blender" and s["kept"] and s["for"] == "spikes"]
    result(bool(mine) and row(rep, "spikes")["value"] < row(bad, "spikes")["value"] and row(rep, "spikes")["ok"],
           "%s: mended by Blender, proven by SMAK's new test: %s; %s" % (tag, "; ".join("%s on the %s: %s" % (s["action"], s["where"], s["why"]) for s in mine) or "nothing kept", row(rep, "spikes")["said"]))
    _mcp_flow(tag, out, mdl, say, result)


def _mcp_flow(tag, out, mdl, say, result):
    """A session with the MCP server: the actions listed, the model broken, tested, one action, undone, repaired, reported; a call taken back."""
    import threading
    from core import mcp_protocol as P
    from mg import mcp
    from mg import touch as T
    r, w = os.pipe()
    r2, w2 = os.pipe()
    t = threading.Thread(target=P.serve, args=(mcp.tools(out, None), {"name": "h9modelgen", "version": "1"}, mcp.INSTRUCTIONS, os.fdopen(r, "rb"), os.fdopen(w2, "wb"), lambda m: None), daemon=True)
    t.start()
    ask, hear, n, told = os.fdopen(w, "wb", 0), os.fdopen(r2, "rb"), [0], []

    def send(m):
        ask.write((json.dumps({"jsonrpc": "2.0", **m}) + "\n").encode("ascii"))

    def call(tool, stop=False, **a):
        n[0] += 1
        send({"id": n[0], "method": "tools/call", "params": {"name": tool, "arguments": dict(a, name=mdl) if tool != "actions" else a, "_meta": {"progressToken": n[0]}}})
        while True:
            m = json.loads(hear.readline())
            if m.get("method") == "notifications/progress":
                told.append(m["params"]["message"])
                if stop:                                   # taken back at its first sign of life; a ping shows when the server is through with it
                    stop = False
                    send({"method": "notifications/cancelled", "params": {"requestId": n[0]}})
                    return None
                continue
            if m.get("id") == n[0]:
                c = m["result"]["content"]
                data = [json.loads(x["text"]) for x in c if x["type"] == "text" and x["text"].startswith("{")]
                return {"error": m["result"].get("isError"), "text": c[0].get("text", ""), "data": data[0] if data else None, "pictures": sum(x["type"] == "image" for x in c)}

    def files():
        return {p: open(p, "rb").read() for p in T._files(out, tag)}
    bad = lambda a: {x["test"] for x in a["data"].get("tests", a["data"].get("tests after", [])) if not x["ok"]}  # noqa: E731
    try:
        acts = call("actions")
        names = [x["action"] for x in acts["data"]["actions"]]
        spoil(mdl)
        broken = files()
        a = call("test")
        b = call("act", action="controllers")
        c = call("act", action="rm -rf", area="whole")
        d = call("act", action="smooth", area="left thigh", strength=4000)
        u = call("undo")
        same = files() == broken
        e = call("repair", steps=0)
        f = call("report")
        result("controllers" in names and "ring" in names and "controllers" in bad(a) and a["pictures"] == 1 and "controllers" not in bad(b) and "winding" in bad(b) and same
               and not {"controllers", "hitboxes", "winding"} & bad(e) and f["data"] is not None and len(told) > 3,
               "%s, a session with the MCP server: %d actions listed; broken: %s; act controllers: %s left; undo: every file as before; repair: %s left; %d lines of progress; %s" % (
                   tag, len(names), ", ".join(sorted(bad(a))), ", ".join(sorted(bad(b))), ", ".join(sorted(bad(e))) or "nothing", len(told), u["text"][:60]))
        result(c["error"] and "no such action" in c["text"] and d["error"] and "strength from" in d["text"] and files() != broken, "%s: the MCP server refuses what is not in the table: %s / %s" % (tag, c["text"][:60], d["text"][:60]))
        was = files()
        call("repair", stop=True, steps=5)
        ask.close()                                        # (the server ends what runs, then itself)
        t.join(300)
        result(not t.is_alive() and files() == was, "%s: a repair taken back by the client leaves every file as it was" % tag)
    finally:
        if not ask.closed:
            ask.close()


def _where_seen(made):
    """The made mesh where it stood in the pictures: the Blender body is turned onto the skeleton's pose after its fit, and
    paints (and is measured against the pictures) from where it was."""
    import copy
    if getattr(made, "pos_paint", None) is None:
        return made
    m = copy.copy(made)
    m.pos = made.paint_pos()
    return m


def _one(tag, sub, textures, tmp, say, result, check_volume: bool, game, shape: str = "carve"):
    from mg import pipeline as PL
    from mg import views as VW
    pic = os.path.join(tmp, tag + "_turnaround.png")
    turnaround(sub, textures, pic)
    guess = [v.label for v in VW.from_pictures([pic], None, lambda m: None)]
    say("      %s: the sides guessed without --views: %s (given: %s)" % (tag, ", ".join(guess), ", ".join(SIDES)))
    t0 = time.time()
    quiet = lambda m: say("      " + m)  # noqa: E731
    r = PL.make([pic], os.path.join(tmp, tag), tag, list(SIDES), game=game, log=quiet, shape=shape)
    secs = time.time() - t0
    result(len(r["views"]) == 5, "%s: %d figures found on one picture (%.0f s for the whole make)" % (tag, len(r["views"]), secs))
    from mg import mesh as M
    first = r["repair"]["before"].made if r.get("repair") else _where_seen(r["made"]) if shape == "blender" else r["made"]
    ov = M.silhouette_overlap(first, r["views"])
    result(min(ov) >= OVERLAP_MIN, "%s: the mesh's outline against each picture, before the self-repair: %s (at least %.2f each)"
           % (tag, ", ".join("%s %.3f" % (s, o) for s, o in zip(SIDES, ov)), OVERLAP_MIN))
    sh = r.get("shaping")
    if sh:
        from mg import shape as SHP
        result(sh["after"]["mean"] >= OVERLAP_MIN, "%s: shaping (%s): outlines before %s; after %s"
               % (tag, ", ".join("%s %d voxels" % kv for kv in sh["steps"].items()), SHP.summary(sh["before"]), SHP.summary(sh["after"])))
    if r.get("repair"):
        say("      %s: after the self-repair (which moves limbs onto the skeleton and opens gaps on purpose): %s"
            % (tag, ", ".join("%s %.3f" % (s, o) for s, o in zip(SIDES, r["overlap"]))))
    made = r["made"]
    seen = _where_seen(made) if shape == "blender" else made
    Ht = float(sub.height)
    vol = volume_overlap(_normalised(sub.pos, Ht), _normalised(seen.pos[seen.faces], Ht), Ht / 120.0)
    msg = "%s: volume against the true body %.3f (the visual hull fills hollows no view sees through)" % (tag, vol)
    if check_volume:
        result(vol >= VOLUME_MIN, msg + " (at least %.2f)" % VOLUME_MIN)
    else:
        say("      " + msg + " (told, not checked: the model's mesh is not one closed surface)")
    lk = r["look"]
    say("      %s: look against the pictures: head colour off %.1f, %.1f%% bad, %.1f%% shape off; body colour off %.1f, %.1f%% bad, "
        "%.1f%% shape off" % (tag, lk["head"]["colour"], 100 * lk["head"]["bad"], 100 * lk["head"]["silhouette"], lk["body"]["colour"],
                              100 * lk["body"]["bad"], 100 * lk["body"]["silhouette"]))
    sk, rb, b = r["smak"], r["readback"], r["bound"]
    from core.mdl_read import Mdl
    skm = Mdl.load(r["skeleton"])
    tex = [t for t in sk["textures"] if t.startswith(tag + ".bmp")]
    result(sk["ok"] and not sk["errors"], "%s: SMAK wrote %s and its check passed (%d warnings of its own, %d the skeleton's model has "
           "too); textures %s" % (tag, os.path.basename(r["files"]["mdl"]), len(sk["warnings"]), sk.get("inherited", 0),
                                 ", ".join(sk["textures"])))
    result(rb["tris"] == len(made.faces) and rb["bones"] == skm.nbones and rb["sequences"] == len(skm.sequences)
           and rb["error"] <= READBACK_MAX and bool(tex),
           "%s: the .mdl reads back: %d triangles (made %d), %d bones, %d animations (the skeleton's %d and %d), bound in %s "
           "(outlines overlap %.3f), its points within %.4f units of the mesh put in (at most %.2f)"
           % (tag, rb["tris"], len(made.faces), rb["bones"], rb["sequences"], skm.nbones, len(skm.sequences), b.pose_label,
              b.overlap, rb["error"], READBACK_MAX))
    from mg import body as BD
    if shape == "blender":
        a = r["blender"].scores
        result(a["deform"]["score"] <= DEFORM_MAX and a["holes"] == 0 and a["coverage"] == 12,
               "%s: the Blender body: deformation %.3f (at most %.1f); open edges %d; limb bones with points %d of 12"
               % (tag, a["deform"]["score"], DEFORM_MAX, a["holes"], a["coverage"]))
        say("      %s: webs %d; joints %.2f units off; pinched edges %d" % (tag, a["webs"], BD.joint_mean(a["joints"]), a["pinched"]))
        result(os.path.isfile(r["files"].get("blend", "")), "%s: %s written for hand fixes" % (tag, os.path.basename(r["files"].get("blend", "?"))))
        pv = r.get("previews", [])
        result(len(pv) >= 1 and all(os.path.isfile(x) for x in pv), "%s: %d pictures written (%s)"
               % (tag, len(pv), ", ".join(os.path.basename(x) for x in pv)))
        return r
    rp = r.get("repair")
    if rp is None:
        result(False, "%s: the self-repair did not run" % tag)
        return r
    a, b = rp["after"].scores, rp["before"].scores
    da, db = a["deform"]["score"], b["deform"]["score"]
    result(da <= db + 1e-9 and da <= DEFORM_MAX and a["holes"] == 0 and a["coverage"] == 12,
           "%s: self-repair: deformation %.3f before, %.3f after (at most %.1f); open edges %d; limb bones with points %d of 12; "
           "kept: %s" % (tag, db, da, DEFORM_MAX, a["holes"], a["coverage"], ", ".join(n for n, k, _ in rp["tried"] if k) or "nothing"))
    say("      %s: webs %d before, %d after; joints %.2f units off before, %.2f after; pinched edges %d before, %d after; asymmetry "
        "%.3f before, %.3f after" % (tag, b["webs"], a["webs"], BD.joint_mean(b["joints"]), BD.joint_mean(a["joints"]), b["pinched"],
                                     a["pinched"], b.get("asym", 0.0), a.get("asym", 0.0)))
    pv = r.get("previews", [])
    result(len(pv) >= 5 and all(os.path.isfile(x) for x in pv), "%s: %d before and after pictures written (%s)"
           % (tag, len(pv), ", ".join(os.path.basename(x) for x in pv)))
    _mends(tag, r, say, result)
    if tag == "synthetic":
        _loop(tag, r, say, result)
        _flow(tag, r, tmp, say, result)
    return r


def coloured(result, tmp: str):
    """A strongly coloured backdrop that is lighter in the figure's gaps than round it, and a figure in a colour near it."""
    from mg import views as VW
    B = np.array((48.0, 1.0, 91.0))
    yy, xx = np.mgrid[0:480, 0:240]
    glow = np.exp(-((xx - 120.0) ** 2 + (yy - 200.0) ** 2) / (2 * 45.0 ** 2))[..., None]
    rng = np.random.default_rng(5)
    under = B * (1.0 + 0.45 * glow) + 22.0 * glow + rng.normal(0, 1.0, (480, 240, 3))
    lost, over = [], []
    for tint in (False, True):
        vs = []
        for s in ("front", "back"):
            rgb, a, _ = _drawn(s)
            if tint:                                    # violet cloth, greyer than the backdrop: it stays
                rgb = 0.35 * rgb + 0.65 * np.array((95.0, 70.0, 120.0))
            p = os.path.join(tmp, "hue_%s.png" % s)
            Image.fromarray(np.clip(rgb * a[..., None] + under * (1.0 - a[..., None]), 0, 255).astype(np.uint8)).save(p)
            vs.append((p, a > 0.5))
        got = VW.from_pictures([p for p, _ in vs], ["front", "back"], lambda m: None)
        for v, (_, t) in zip(got, vs):
            t = t[np.ix_(np.nonzero(t.any(axis=1))[0], np.nonzero(t.any(axis=0))[0])]
            m = v.alpha > 0.5
            m = m[np.ix_(np.nonzero(m.any(axis=1))[0], np.nonzero(m.any(axis=0))[0])]
            h, w = max(m.shape[0], t.shape[0]), max(m.shape[1], t.shape[1])
            m, t = (np.pad(q, ((0, h - q.shape[0]), (0, w - q.shape[1]))) for q in (m, t))
            (over if tint else lost).append(float((m & t).sum()) / float((m | t).sum()))
    result(min(lost) >= 0.97 and min(over) >= 0.97, "a violet backdrop that glows in the gaps: outlines %.3f; cloth of a greyer violet stays: %.3f" % (min(lost), min(over)))


def worn(result):
    """A rod on the back: found, cut to its width, and nothing found on the same figure without it."""
    from mg import carve as C
    from mg import views as VW
    from mg import worn as WN
    said, wide = [], {}
    for tank in (True, False):
        vs = []
        for s in ("front", "left", "back", "right"):
            rgb, a, _ = _drawn(s, tank=tank)
            vs.append(VW.measure(VW.View(s, VW.angle_of(s), rgb.astype(np.uint8), a.astype(np.float32))))
        c = C.carve(vs, log=lambda m: None)
        item = WN.find(c, vs, None, 0.85 * c.voxels, said.append)
        if not tank:
            wide["none"] = item is None
            continue
        if item is None:
            wide.update(was=0.0, now=0.0, cut=0)
            continue
        P, k = C.centres(c), int(0.62 * c.voxels)
        F, n = WN.cut(c, item, vs)
        for key, occ in (("was", c.occupancy), ("now", F)):
            on = (occ[:, :, k] > 0) & (P[:, :, k, 1] > item["rear"][k - item["z"][0]] - 3.0)
            wide[key] = float(np.ptp(P[:, :, k, 0][on]) + 1.0) if on.any() else 0.0
        wide["cut"] = n
    true = 24.0 / 420.0 * C.VOXELS
    result(wide["none"] and wide["cut"] > 0 and wide["was"] > 2.0 * true and abs(wide["now"] - true) <= 3.0,
           "a rod on the back: %.1f voxels wide as carved, %.1f after (it is %.1f); without it nothing is found: %s (%s)"
           % (wide["was"], wide["now"], true, wide["none"], said[0].strip() if said else ""))


def run(say=print, work: str | None = None, keep: bool = False, game: str | None = None, shape: str = "carve", only: str | None = None) -> bool:
    """only: synthetic or skeletonmodel, one of the two makes. shape: the body every make here uses (carve, or blender: MakeHuman's base body bound in Blender)."""
    from core import model as MD
    from core import testmodel as TM
    from mg import smak as SK

    good = True

    def result(ok, msg):
        nonlocal good
        good &= bool(ok)
        say(("ok    " if ok else "FAIL  ") + msg)

    tmp = work or tempfile.mkdtemp(prefix="h9modelgen-selftest-")
    os.makedirs(tmp, exist_ok=True)
    t_all = time.time()
    try:
        transparent(result, tmp)
        coloured(result, tmp)
        worn(result)
        miss = SK.available()
        skel = paths.default_skeleton(game)
        result(miss is None and skel is not None, "SMAK %s, node %s, skeleton %s" % (paths.smak(), paths.node(), skel))
        if miss is None and skel is not None:
            pos, faces, uv, part, texs = TM.character(1.3, 256)
            sub = MD.load(TM.write_mdl(os.path.join(tmp, "synthetic.mdl"), pos, faces, uv, part, texs))
            if only != "skeletonmodel":
                _one("synthetic", sub, [s.own for s in sub.slots], tmp, say, result, True, game, shape)
            skm = MD.load(str(skel), pose="seq:1:0")
            if only != "synthetic":
                _one("skeletonmodel", skm, [s.own for s in skm.slots], tmp, say, result, False, game, shape)
        _mcp_round(result)
    finally:
        if not keep and not work:
            shutil.rmtree(tmp, ignore_errors=True)
        else:
            say("files kept in %s" % tmp)
    say("selftest took %.0f s" % (time.time() - t_all))
    say("result: " + ("OK" if good else "FAILED"))
    return good
