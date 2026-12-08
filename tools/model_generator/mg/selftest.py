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
  And the MCP server answers initialize and tools/list with its four tools.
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
    result(names == ["guide", "look", "make", "views"], "the MCP server answers initialize and tools/list: %s" % ", ".join(names))


def _one(tag, sub, textures, tmp, say, result, check_volume: bool, game):
    from mg import pipeline as PL
    from mg import views as VW
    pic = os.path.join(tmp, tag + "_turnaround.png")
    turnaround(sub, textures, pic)
    guess = [v.label for v in VW.from_pictures([pic], None, lambda m: None)]
    say("      %s: the sides guessed without --views: %s (given: %s)" % (tag, ", ".join(guess), ", ".join(SIDES)))
    t0 = time.time()
    quiet = lambda m: say("      " + m)  # noqa: E731
    r = PL.make([pic], os.path.join(tmp, tag), tag, list(SIDES), game=game, log=quiet)
    secs = time.time() - t0
    result(len(r["views"]) == 5, "%s: %d figures found on one picture (%.0f s for the whole make)" % (tag, len(r["views"]), secs))
    from mg import mesh as M
    first = r["repair"]["before"].made if r.get("repair") else r["made"]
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
    Ht = float(sub.height)
    vol = volume_overlap(_normalised(sub.pos, Ht), _normalised(made.pos[made.faces], Ht), Ht / 120.0)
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
    rp = r.get("repair")
    if rp is None:
        result(False, "%s: the self-repair did not run" % tag)
        return r
    from mg import body as BD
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
    return r


def run(say=print, work: str | None = None, keep: bool = False, game: str | None = None) -> bool:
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
        miss = SK.available()
        skel = paths.default_skeleton(game)
        result(miss is None and skel is not None, "SMAK %s, node %s, skeleton %s" % (paths.smak(), paths.node(), skel))
        if miss is None and skel is not None:
            pos, faces, uv, part, texs = TM.character(1.3, 256)
            sub = MD.load(TM.write_mdl(os.path.join(tmp, "synthetic.mdl"), pos, faces, uv, part, texs))
            _one("synthetic", sub, [s.own for s in sub.slots], tmp, say, result, True, game)
            skm = MD.load(str(skel), pose="seq:1:0")
            _one("skeletonmodel", skm, [s.own for s in skm.slots], tmp, say, result, False, game)
        _mcp_round(result)
    finally:
        if not keep and not work:
            shutil.rmtree(tmp, ignore_errors=True)
        else:
            say("files kept in %s" % tmp)
    say("selftest took %.0f s" % (time.time() - t_all))
    say("result: " + ("OK" if good else "FAILED"))
    return good
