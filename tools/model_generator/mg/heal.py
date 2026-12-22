"""The repair loop: a made model mended place by place until nothing is broken, or until it has to say what still is.

    1  measure   every area of the body (mg/touch.py AREAS) over the sweep's poses of every animation, the holes, the webs between arm and
                 body, the turned triangles, whether every limb bone has points, crumpled places, and the outline against the pictures
    2  pick      the worst thing over its LIMITS
    3  mend      the next way for it that was not tried yet (WAYS), in Blender where the way needs it
    4  measure again: the step is kept only when that thing is better and nothing else is worse, the pictures included; else it is undone
                 and the next way is tried
    and again, until nothing is over the limits, or every way was tried on what is left, or the cap (steps, minutes) is reached

run(work, ...) -> (the Work, the report). words(report): REPAIRED, NOTHING BROKEN or STILL BROKEN, where, and what was tried. A model that is
still broken is never called finished. The limits are the game's own hand-made models', measured the same way. ASCII only.
"""
from __future__ import annotations

import os
import time

import numpy as np

from mg import blmend as BLM
from mg import body as BD
from mg import mesh as M
from mg import touch as T

STEPS = 40             # tries at most
MINUTES = 3.0          # ... and minutes
# the deformation an area may have, over the sweep's poses: what nine in ten of 21 hand-made models of the game stay under there, and a
# quarter more (the same measure on their own meshes and bones), and never under 0.40, what those models have as a whole. An area of fewer
# than LEAST points is not judged alone
LIMITS = {"head": 0.45, "face": 0.40, "neck": 0.80, "chest": 0.75, "back": 0.80, "belly": 0.80, "pelvis": 0.70, "crotch": 1.10, "shoulder": 1.05,
          "upper arm": 1.40, "elbow": 0.60, "forearm": 0.60, "wrist": 0.40, "hand": 0.50, "hip": 0.80, "thigh": 0.85, "knee": 0.45, "shin": 0.50,
          "ankle": 0.40, "foot": 0.40}
LEAST = 8
TURNED = 0.02          # of the surface, the share turned over in the poses, on average (those models: at most 0.017)
FOLDED = 0.35          # of an area's edges, the share folded sharper than 100 degrees as it stands (FOLDED_ALL: of the whole body's)
FOLDED_ALL = 0.15
OUTLINE = 0.85         # the least the body's outline must agree with every picture's: below it the shape itself is wrong
WEBS = 15              # as mg/checks.py
WEBS_FREE = 12         # ... and this many more for an arm that hung on the chest and gets its bones back (it had none: it never moved)
GAIN = 0.03            # the least a step must take off what it is for (a share)
MORE = 0.05            # what another area over its limit may rise by, at most ...
PAY = 0.5              # ... unless all such rises together are at most this share of what the area under repair gained (and the whole is no worse)
LOOK_MORE, OUTLINE_LESS = 0.05, 0.008      # all steps together: the look may rise by this share, the mean outline fall by this
LIMB_ROLES = (("upperarm", "upper arm"), ("forearm", "forearm"), ("hand", "hand"), ("thigh", "thigh"), ("calf", "shin"), ("foot", "foot"))
JOINTS_OF = {"upper arm": ("shoulder", "elbow"), "forearm": ("elbow", "wrist"), "hand": ("wrist",), "thigh": ("hip", "knee"), "shin": ("knee", "ankle"), "foot": ("ankle",)}
WAYS = {"hole": (("holes", None),), "no bone": (("limb", None),),
        "crumpled": (("smooth", 4), ("spikes", 5), ("smooth", 15)), "outline": (),
        "webs": (("part", None), ("seams", None), ("smooth", 3)),
        "deform": (("ring", None), ("seams", None), ("one", None), ("smooth", 2), ("spikes", 3), ("ring", 0.8), ("smooth", 8))}
NEEDS_BLENDER = ("holes", "part", "ring", "smooth", "spikes")


class Measured:
    """Everything the loop decides by, of one Work."""

    def __init__(self, w: T.Work):
        made, bound, sk = w.made, w.bound, w.bound.skel
        s = self.s = w.judge()
        self.deform, self.turned, self.webs, self.coverage = s["deform"]["score"], s["deform"]["flip_area"], s["webs"], s["coverage"]
        self.on = {}
        for a in T.AREAS[1:]:
            try:
                on = T.points_of(a, made, bound)
            except (ValueError, TypeError):
                continue
            if on[s["meas"].first].sum() >= LEAST:
                self.on[a] = on
        self.area = {a: T._of(s, on, bound) for a, on in self.on.items()}
        self.open = _open_points(made)
        self.holes = M.edges(made.faces, made.pos)[0]
        first = s["meas"].first
        self.bare = [("%s %s" % ("left" if side == "L" else "right", word)) for side in "LR" for role, word in LIMB_ROLES
                     if sk.bone(role, side) is not None and int((bound.bone[first] == sk.bone(role, side)).sum()) < 5]
        self.web = BD.web_faces(bound, sk)
        self._paint = None
        self.w = w
        e, sharp, length = _folds(made)
        self.folded_all = float(length[sharp].sum() / max(length.sum(), 1e-9))
        self.folded = {}
        for a, on in self.on.items():
            m = on[e].any(axis=1)
            if m.sum() >= 20:
                self.folded[a] = float(length[m & sharp].sum() / max(length[m].sum(), 1e-9))
        self.outlines = M.silhouette_overlap(made, w.views)

    def paint(self):
        if self._paint is None:
            self._paint = (M.look(self.w.made)["score"], float(np.mean(self.outlines)))
        return self._paint


def limit(area: str) -> float:
    a = area.replace("left ", "").replace("right ", "")
    return LIMITS.get(a, 1.0)


def _open_points(made):
    wid, first, _ = T.RG.welded(made.pos, made.faces)
    f = wid[made.faces]
    e = np.sort(np.concatenate([f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]]), axis=1)
    u, n = np.unique(e, axis=0, return_counts=True)
    bad = np.unique(u[n == 1])
    return np.isin(wid, bad)


def _folds(made):
    """(the edges between two triangles, as made points, which are folded sharper than 100 degrees, their lengths)."""
    wid, first, _ = T.RG.welded(made.pos, made.faces)
    f = wid[made.faces]
    P = made.pos[first]
    n = np.cross(P[f[:, 1]] - P[f[:, 0]], P[f[:, 2]] - P[f[:, 0]])
    n /= np.maximum(np.linalg.norm(n, axis=1), 1e-9)[:, None]
    e = np.sort(np.concatenate([f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]]), axis=1)
    of = np.tile(np.arange(len(f)), 3)
    o = np.lexsort((e[:, 1], e[:, 0]))
    e, of = e[o], of[o]
    two = np.nonzero((e[1:] == e[:-1]).all(axis=1))[0]
    c = np.einsum("ij,ij->i", n[of[two]], n[of[two + 1]])
    return first[e[two]], c < -0.17, np.linalg.norm(P[e[two, 0]] - P[e[two, 1]], axis=1)


def _where(m: Measured, on) -> str:
    """The area most of these points are in, the smallest of the ones that hold as many."""
    best = max(((int((a_on & on).sum()), -int(a_on.sum()), a) for a, a_on in m.on.items()), default=None)
    return best[2] if best and best[0] else "whole"


def faults(m: Measured) -> list:
    """[{"kind", "area", "value", "limit", "what"}], the worst first; [] when nothing is broken."""
    out = []
    if m.holes:
        out.append((1000.0 + m.holes, "hole", _where(m, m.open), m.holes, 0, "%d open edges" % m.holes))
    for a in m.bare:
        out.append((500.0, "no bone", a, 0, 5, "its bone moves no points"))
    if m.webs > WEBS:
        on = np.zeros(len(m.w.made.pos), dtype=bool)
        on[np.unique(m.w.made.faces[m.web])] = True
        side = np.array([str(x) for x in m.w.bound.skel.side])[m.w.bound.bone[on]]
        a = "left upper arm" if (side == "L").sum() >= (side == "R").sum() else "right upper arm"
        out.append((100.0 + m.webs, "webs", a, m.webs, WEBS, "%d triangles join the arm to the body" % m.webs))
    low = int(np.argmin(m.outlines)) if len(m.outlines) else None
    if low is not None and m.outlines[low] < OUTLINE:
        out.append((90.0, "outline", "whole", float(m.outlines[low]), OUTLINE,
                    "the body does not fit the %s picture's outline (%.2f, at least %.2f)" % (m.w.views[low].label, m.outlines[low], OUTLINE)))
    sharp = [(20.0 + v / FOLDED, "crumpled", a, v, FOLDED, "crumpled: %.0f%% of its edges folded sharply, at most %.0f%%" % (100 * v, 100 * FOLDED))
             for a, v in m.folded.items() if v > FOLDED]
    if m.folded_all > FOLDED_ALL and not sharp and m.folded:
        a = max(m.folded, key=m.folded.get)
        sharp.append((20.0, "crumpled", a, m.folded_all, FOLDED_ALL, "the body is crumpled: %.0f%% of its edges folded sharply, at most %.0f%%" % (
            100 * m.folded_all, 100 * FOLDED_ALL)))
    out += sharp
    over = [(v / limit(a), "deform", a, v, limit(a), "deformation %.2f, at most %.2f" % (v, limit(a))) for a, v in m.area.items() if v > limit(a)]
    if m.turned > TURNED and not over and m.area:
        a = max(m.area, key=lambda k: m.area[k] / limit(k))
        over.append((m.turned / TURNED, "turned", a, m.turned, TURNED, "%.1f%% of the surface turns over, at most %.1f%%" % (100 * m.turned, 100 * TURNED)))
    out += over
    out.sort(key=lambda r: -r[0])
    return [dict(zip(("kind", "area", "value", "limit", "what"), r[1:])) for r in out]


def ways(f: dict, blender: bool) -> list:
    """[(what to do, on which area, how much)] for a fault, in the order they are tried."""
    out = []
    for op, amount in WAYS["deform" if f["kind"] == "turned" else f["kind"]]:
        if op in NEEDS_BLENDER and not blender:
            continue
        if op != "ring":
            out.append((op, f["area"], amount))
            continue
        side, _, part = f["area"].partition(" ")
        if side not in ("left", "right"):
            joints = [("%s %s" % (s, j)) for j in (("shoulder",) if side in ("chest", "back") else ("hip",) if side in ("pelvis", "crotch", "belly") else ())
                      for s in ("left", "right")]
        else:
            joints = ["%s %s" % (side, j) for j in ((part,) if part in BLM.CUTS else JOINTS_OF.get(part, ()))]
        out += [("ring", j, amount) for j in joints]
    return out


def _say(way) -> str:
    return "%s%s %s" % (way[0], "" if way[2] is None else " %g" % way[2], way[1])


def _better(f, a: Measured, b: Measured, first: Measured) -> tuple:
    """(whether a, after the step for the fault f, is to be kept over b, why)."""
    k, area = f["kind"], f["area"]
    bad = []
    if k == "hole":
        gain, said = a.holes < b.holes, "open edges %d -> %d" % (b.holes, a.holes)
    elif k == "no bone":
        gain, said = len(a.bare) < len(b.bare), "limb bones without points %d -> %d" % (len(b.bare), len(a.bare))
    elif k == "webs":
        gain, said = a.webs < b.webs, "webs %d -> %d" % (b.webs, a.webs)
    elif k == "crumpled":
        v0, v1 = b.folded.get(area, 0.0), a.folded.get(area, 0.0)
        gain, said = v1 < v0 * (1.0 - GAIN), "folded edges there %.0f%% -> %.0f%%" % (100 * v0, 100 * v1)
    elif k == "turned":
        gain, said = a.turned < b.turned * (1.0 - GAIN), "turned %.2f%% -> %.2f%%" % (100 * b.turned, 100 * a.turned)
    else:
        v = a.area.get(area)
        gain, said = v is not None and v < b.area[area] * (1.0 - GAIN), "deformation there %.2f -> %s" % (b.area[area], "%.2f" % v if v is not None else "no points left")
    if not gain:
        return False, said
    # an arm that begins to move stretches where it stood still: a limb that gets its bone back may cost some deformation elsewhere, which the
    # next steps are for
    free = k == "no bone"
    if a.holes > b.holes:
        bad.append("open edges %d -> %d" % (b.holes, a.holes))
    if len(a.bare) > len(b.bare):
        bad.append("a limb bone lost its points")
    if a.webs > max(b.webs, WEBS) + (WEBS_FREE if free else 0):
        bad.append("webs %d -> %d" % (b.webs, a.webs))
    if a.folded_all > b.folded_all + 0.01:
        bad.append("folded edges %.1f%% -> %.1f%%" % (100 * b.folded_all, 100 * a.folded_all))
    if a.turned > b.turned + (0.02 if free else 5e-4):
        bad.append("turned %.2f%% -> %.2f%%" % (100 * b.turned, 100 * a.turned))
    if a.deform > b.deform * 1.005 + (0.15 if free else 0.02 if k == "hole" else 0.0):
        bad.append("deformation %.3f -> %.3f" % (b.deform, a.deform))
    if not free:
        rise = {x: v - b.area[x] for x, v in a.area.items() if x != area and x in b.area and v > limit(x) and v > b.area[x] + MORE}
        won = b.area[area] - a.area[area] if k == "deform" else 0.0
        if sum(rise.values()) > PAY * won:                 # a joint's stretch goes to its neighbours when it is mended; less of it than it was is a gain
            bad += ["%s %.2f -> %.2f" % (x, b.area[x], a.area[x]) for x in rise]
    if not bad:
        (la, oa), (l0, o0) = a.paint(), first.paint()
        if la > l0 * (1.0 + LOOK_MORE):
            bad.append("look %.3f, was %.3f" % (la, l0))
        if oa < o0 - OUTLINE_LESS:
            bad.append("outlines %.4f, were %.4f" % (oa, o0))
    return not bad, said + (("; worse: " + ", ".join(bad[:3])) if bad else "")


def _numbers(m: Measured) -> dict:
    l, o = m.paint()
    return {"deformation": round(m.deform, 4), "turned %": round(100 * m.turned, 3), "webs": int(m.webs), "open edges": int(m.holes),
            "limb bones with points": int(m.coverage), "look": round(l, 4), "outlines": round(o, 4)}


def run(w: T.Work, steps: int = STEPS, minutes: float = MINUTES, log=print):
    """(the Work, mended or as it was, {"repaired", "broken", "stopped", "steps", "kept", "tried", "before", "after", "seconds"})."""
    from mg import blender as BL
    t0 = time.time()
    has = BL.find(w.blender) is not None
    first = cur = Measured(w)
    tried, used, n, kept = [], {}, 0, 0
    bad = faults(cur)
    log("repair loop: %s" % ("; ".join("%s: %s" % (f["area"], f["what"]) for f in bad[:6]) + (" and %d more" % (len(bad) - 6) if len(bad) > 6 else "") if bad else
                             "nothing is over the limits"))
    stopped = "nothing is over the limits"
    with T.Hands(T.folder(w.out, w.name), w.blender, log) as hands:
        while bad:
            todo = next(((f, x) for f in bad for x in ways(f, has) if x not in used.get((f["kind"], f["area"]), ())), None)
            if todo is None:
                stopped = "every way was tried"
                break
            if n >= steps:
                stopped = "the cap of %d steps" % steps
                break
            if time.time() - t0 > 60.0 * minutes:
                stopped = "the cap of %g minutes" % minutes
                break
            f, way = todo
            used.setdefault((f["kind"], f["area"]), set()).add(way)
            try:
                w2, said, _ = T.change(cur.w, way[1], way[0], hands, way[2], s0=cur.s, drop=cur.web if way[0] == "part" else None)
                why = None if w2 is None else T.fits(w2)
                # what closes a hole may go over the budget: a triangle an open edge at most
                if w2 is not None and why is None and len(w2.made.faces) > max(w.triangles, len(cur.w.made.faces)) + (cur.holes if f["kind"] == "hole" else 0):
                    why = "%d triangles, the budget is %d" % (len(w2.made.faces), w.triangles)
            except Exception as e:  # noqa: BLE001  (a way that fails is a way that did not help)
                w2, said, why = None, str(e).splitlines()[0][:160], None
            if w2 is None or why:
                tried.append({"area": f["area"], "for": f["kind"], "way": _say(way), "kept": False, "why": why or said})
                continue                                  # nothing was changed: no step
            n += 1
            m = Measured(w2)
            ok, said = _better(f, m, cur, first)
            tried.append({"area": f["area"], "for": f["kind"], "way": _say(way), "kept": ok, "why": said})
            log("repair loop: step %d, %s: %s -- %s (%s)" % (n, f["area"], _say(way), "kept" if ok else "undone", said))
            if ok:
                kept += 1
                cur = m
                used[(f["kind"], f["area"])] = set()     # it is another surface now: every way is open again
                bad = faults(cur)
    broken = []
    for f in bad:
        t = [x for x in tried if x["area"] == f["area"] and x["for"] == f["kind"]]
        seq, fr = worst_pose(cur, f["area"])
        broken.append(dict(f, value=round(float(f["value"]), 4), tried=[x["way"] + (" (kept)" if x["kept"] else "") for x in t], animation=seq, frame=fr))
    rep = {"repaired": not broken, "broken": broken, "stopped": stopped, "steps": n, "kept": kept, "tried": tried, "before": _numbers(first),
           "after": _numbers(cur), "faults_before": [{k: f[k] for k in ("kind", "area", "what")} for f in faults(first)], "seconds": round(time.time() - t0, 1),
           "blender": has}
    for line in words(rep):
        log(line)
    return cur.w, rep


def worst_pose(m: Measured, area: str):
    """(the animation's name, the frame) an area stretches most in."""
    s, meas = m.s, m.s["meas"]
    on = m.on.get(area)
    if on is None or "pose_triangle" not in s["deform"]:
        return None, None
    f = on[meas.first][s["deform"]["welded_faces"]].any(axis=1)
    if not f.any():
        return None, None
    k = int(np.argmax(s["deform"]["pose_triangle"][:, f].mean(axis=1)))
    flat = [(si, fr) for _, si, _, frs in meas.keys for fr in frs]
    return m.w.bound.skel.mdl.sequences[flat[k][0]]["label"], int(flat[k][1])


def words(rep: dict) -> list:
    """The loop's answer in plain words, a line each."""
    b, a = rep["before"], rep["after"]
    nums = "deformation %.3f -> %.3f, webs %d -> %d, open edges %d -> %d" % (b["deformation"], a["deformation"], b["webs"], a["webs"], b["open edges"], a["open edges"])
    if rep["repaired"]:
        if not rep["faults_before"]:
            return ["NOTHING BROKEN: every area is within the limits (deformation %.3f, webs %d, no hole)" % (a["deformation"], a["webs"])]
        return ["REPAIRED: %d things were broken, none is now; %d steps tried, %d kept (%s)" % (len(rep["faults_before"]), rep["steps"], rep["kept"], nums)]
    out = ["STILL BROKEN, not finished: %d place%s over the limits; stopped by: %s; %d steps tried, %d kept (%s)" % (
        len(rep["broken"]), "" if len(rep["broken"]) == 1 else "s", rep["stopped"], rep["steps"], rep["kept"], nums)]
    for f in rep["broken"]:
        out.append("  %s: %s; tried: %s%s" % (f["area"], f["what"], ", ".join(f["tried"]) or ("nothing yet" if WAYS[f["kind"] if f["kind"] != "turned" else "deform"] else
                   "nothing, the loop has no way for this: the pictures or the shape have to be looked at"), ("; picture: " + f["picture"]) if f.get("picture") else ""))
    if not rep["blender"]:
        out.append("  no Blender here: only the bones could be changed, not the shape")
    return out


def pictures(rep: dict, out: str, name: str, most: int = 4) -> list:
    """A picture of every place that is still broken (the worst `most`), in the pose it stretches most in: NAME_broken_<area>.png."""
    import shutil
    got = []
    for f in rep["broken"][:most]:
        try:
            p = T.look(out, name, f["area"], f["animation"], f["frame"])
        except (ValueError, RuntimeError):
            continue
        to = os.path.join(out, "%s_broken_%s.png" % (name, f["area"].replace(" ", "_")))
        shutil.move(p, to)
        f["picture"] = to
        got.append(to)
    return got


def repair(out: str, name: str, steps: int = STEPS, minutes: float = MINUTES, blender=None, log=print) -> dict:
    """The loop on a model that is made already, its files written again; undo (mg/touch.py) puts back the ones before it."""
    w, meta = T.work_of(out, name, blender)
    w2, rep = run(w, steps, minutes, log)
    kept = None
    if rep["kept"]:
        kept = T._keep(out, name)
        try:
            T.write(w2, meta["skeleton"], log)
        except Exception:
            T._back(out, name, kept)
            raise
        areas = list(dict.fromkeys(x["area"] for x in rep["tried"] if x["kept"]))[:3]
        rep["changed"] = []
        for a in areas:
            made, bound = w.made, w.bound
            try:
                p = T.look(out, name, a, mdls=[os.path.join(kept, name + ".mdl"), os.path.join(out, name + ".mdl")], labels=["before", "after"],
                           aimed=T.aim(made, bound, a, "run"))
            except ValueError:
                continue
            rep["changed"].append(p)
    pictures(rep, out, name)
    return rep
