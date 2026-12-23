"""The made mesh put on a skeleton: The Specialists' own (models\\player.mdl) unless a donor model is given for its animations.

A GoldSrc model keeps each point in the space of one bone, so a mesh can be bound in ANY pose of the skeleton: the point is
taken into its bone's space as the bone stands in that pose, and every animation then carries it. So the mesh is bound in the
pose most like the pictures':

  1. POSES    the rest pose and the first frame of the standing animations (names with idle or stand, not crouching), each
              with the skeleton's own mesh posed by it.
  2. FIT      the made mesh turned to face the way that pose faces (an animation faces +X), scaled to the skeleton's mesh's
              height in it, its feet on that mesh's lowest point, the middle of its waist (the box of its points from 50% to 70%
              of the height) on that mesh's (a PoseFit: the transform, kept, so any later version of the mesh is placed alike).
  3. PICK     the pose whose mesh's outline, from the front and from the side, overlaps the made mesh's the most (of poses
              within 0.01 of that, the first: rest, then the lowest animation number).
  4. BONES    by a recipe (assign()):
                method "mesh"      each point takes the bone of the nearest point of the skeleton's own mesh in that pose
                method "segments"  each point takes the bone whose segment (the bone to its child) is nearest, the torso's
                                   counted a little nearer, an arm's only within its reach (2.2 times the skeleton's arm radius)
                skirt              a point below the hips on a leg bone but well off the leg (a coat's skirt, the cloth between
                                   the legs) goes to the pelvis
                smooth             a point no neighbour shares the bone of takes its neighbours'; each bone's points kept in one
                                   piece (stray islands go to the bone around them)
              finger bones give way to their hand (a carved hand is one piece).

The result is the mesh in the skeleton's model space in that pose and a bone for every point: SMAK's putBody takes exactly that.
ASCII only.
"""
from __future__ import annotations

import math
import re
from dataclasses import dataclass, field

import numpy as np

from mg import paths
from mg import skel as SK

paths.bmpgen()
from core import fit as F  # noqa: E402
from core import model as MD  # noqa: E402
from core.mdl_read import Mdl  # noqa: E402

STAND = re.compile(r"idle|stand", re.I)
NOT_STAND = re.compile(r"duck|crouch|crawl|prone|lay|sit|swim", re.I)
MOST_POSES = 8
TIE = 0.01             # poses whose outlines overlap within this of the best count as equal
TORSO_BIAS = 0.85      # segments: a torso bone's distance counts this much
ARM_REACH = 2.2        # segments: an arm bone takes no point farther than this many arm radii from it
SKIRT = 1.6            # skirt: a point this many leg radii off its leg bone, below the hips, goes to the pelvis
COAT_BAND = 0.06       # coat: the band of a long garment just below the hips that stays on the pelvis (a share of the height)
COAT_GAP = 0.18        # coat: a point this near the middle between the hips (a share of the hips' spacing) below the crotch
                       # is cloth between the legs: where the mesh has such points, the garment hangs that far down
COAT_MIN = 0.18        # coat: the garment must hang at least this far below the hips (a share of the height) to count
DEFAULT = {"method": "mesh", "skirt": False, "smooth": False, "coat": False}


@dataclass
class PoseFit:
    overlap: float
    spec: str
    label: str
    seq: int | None
    xf: dict                    # working frame -> model space (to_model)
    tris: np.ndarray            # the skeleton's own mesh in the pose
    bones: np.ndarray
    facing: tuple


@dataclass
class Bound:
    pos: np.ndarray            # (n, 3) model space, in the pose
    bone: np.ndarray           # (n,) bone of each point
    pose: str                  # "rest" or "seq:N:0"
    pose_label: str
    seq: int | None            # the animation of the pose (None: rest)
    overlap: float             # the outlines' overlap of the pose picked
    ranking: list = field(default_factory=list)   # [(overlap, pose, label)]
    height: float = 72.0
    notes: list = field(default_factory=list)
    recipe: dict = field(default_factory=dict)
    fit: PoseFit | None = None


def load(path: str) -> Mdl:
    return Mdl.load(path)


def ref_mesh(mdl: Mdl, bw: np.ndarray):
    """The skeleton's own mesh (body 0: the first submodel of every bodypart) in a pose: (tris (T, 3, 3), bones (T, 3))."""
    P, B = [], []
    for part, k, name, g in MD.body_parts(mdl):
        if k != 0:
            continue
        wv, _ = mdl.world_vertices(g, bw)
        for m in g.meshes:
            if len(m.tris) == 0:
                continue
            vi = m.tris[:, :, 0]
            P.append(wv[vi])
            B.append(g.vbone[vi])
    if not P:
        return np.zeros((0, 3, 3)), np.zeros((0, 3), dtype=np.int64)
    return np.concatenate(P), np.concatenate(B)


def poses(mdl: Mdl) -> list:
    """[(spec, label, seq or None)]: the rest pose and frame 0 of up to MOST_POSES standing animations."""
    out = [("rest", "rest", None)]
    for i, q in enumerate(mdl.sequences):
        if len(out) > MOST_POSES:
            break
        if q["seqgroup"] or q["numframes"] <= 0:
            continue
        if STAND.search(q["label"]) and not NOT_STAND.search(q["label"]):
            out.append(("seq:%d:0" % i, q["label"], i))
    return out


def pose_matrices(mdl: Mdl, seq):
    return mdl.rest_world() if seq is None else mdl.pose(seq, 0.0)


def _facing(mdl: Mdl, seq, tris):
    """The way the skeleton faces in that pose, a horizontal unit vector: an animation faces +X; the rest pose as its root
    bone turns that (core/model.py), else as its feet point."""
    if seq is not None:
        return (1.0, 0.0)
    f = MD._mdl_facing_rest(mdl)
    if f is None:
        f = MD._feet_facing(tris) if len(tris) else None
    return f or (1.0, 0.0)


def _waist(P: np.ndarray, lo: float, hi: float):
    z = P[:, 2]
    H = hi - lo
    s = P[(z >= lo + 0.5 * H) & (z <= lo + 0.7 * H)]
    if len(s) < 3:
        s = P
    return np.array([(s[:, 0].min() + s[:, 0].max()) * 0.5, (s[:, 1].min() + s[:, 1].max()) * 0.5])


def fit_xf(pos_work: np.ndarray, f, ref_pts: np.ndarray) -> dict:
    """The transform that puts the made mesh (working frame: facing -Y, feet on 0) on the skeleton's mesh: turned to face f, as
    tall as the reference points, its feet on their lowest, its waist on theirs."""
    deg, _ = MD._facing_turn(f)          # the turn that takes f to -Y; its inverse takes -Y to f
    p = MD._turn(pos_work.astype(np.float64), -deg)
    lo, hi = float(ref_pts[:, 2].min()), float(ref_pts[:, 2].max())
    z0 = float(p[:, 2].min())
    k = (hi - lo) / max(float(p[:, 2].max()) - z0, 1e-9)
    q = (p - np.array([0.0, 0.0, z0])) * k
    q[:, 2] += lo
    dxy = _waist(ref_pts, lo, hi) - _waist(q, lo, hi)
    return {"deg": float(deg), "k": float(k), "z0": z0, "lo": lo, "dx": float(dxy[0]), "dy": float(dxy[1])}


def to_model(pos_work: np.ndarray, xf: dict) -> np.ndarray:
    p = MD._turn(pos_work.astype(np.float64), -xf["deg"])
    p = (p - np.array([0.0, 0.0, xf["z0"]])) * xf["k"]
    return p + np.array([xf["dx"], xf["dy"], xf["lo"]])


def to_work(p_model: np.ndarray, xf: dict) -> np.ndarray:
    q = (np.asarray(p_model, dtype=np.float64) - np.array([xf["dx"], xf["dy"], xf["lo"]])) / xf["k"] + np.array([0.0, 0.0, xf["z0"]])
    return MD._turn(q, xf["deg"])


def fit_to(pos_work: np.ndarray, f, ref_pts: np.ndarray):
    xf = fit_xf(pos_work, f, ref_pts)
    return to_model(pos_work, xf), xf["k"]


def _outline_overlap(a_tris: np.ndarray, b_tris: np.ndarray, f) -> float:
    """The mean overlap of two meshes' outlines seen from the front and from the side of facing f (orthographic, 3 px a unit)."""
    deg, _ = MD._facing_turn(f)
    A = MD._turn(a_tris.reshape(-1, 3), deg)
    B = MD._turn(b_tris.reshape(-1, 3), deg)
    allp = np.concatenate([A, B])
    out = []
    for angle in (0.0, 90.0):
        xa, ya, _ = F.to_view(A, angle)
        xb, yb, _ = F.to_view(B, angle)
        xall, yall, _ = F.to_view(allp, angle)
        k = 3.0
        x0, y1 = xall.min() - 1, yall.max() + 1
        w = int((xall.max() + 1 - x0) * k) + 2
        h = int((y1 - (yall.min() - 1)) * k) + 2
        ma = F._cover(((xa - x0) * k).reshape(-1, 3), ((y1 - ya) * k).reshape(-1, 3), w, h)
        mb = F._cover(((xb - x0) * k).reshape(-1, 3), ((y1 - yb) * k).reshape(-1, 3), w, h)
        out.append(F.iou(ma, mb))
    return float(np.mean(out))


def _samples(tris: np.ndarray, bones: np.ndarray, n: int = 5):
    """Points spread over every triangle (a barycentric grid of n steps a side), each with the bone of its nearest corner."""
    w = np.array([(i, j, n - i - j) for i in range(n + 1) for j in range(n + 1 - i)], dtype=np.float64) / n
    pts = np.einsum("sk,tkc->tsc", w, tris).reshape(-1, 3)
    nb = bones[:, np.argmax(w, axis=1)].reshape(-1)
    return pts, nb


def _nearest(q: np.ndarray, pts: np.ndarray, chunk: int = 512) -> np.ndarray:
    out = np.empty(len(q), dtype=np.int64)
    p2 = (pts * pts).sum(1)
    for a in range(0, len(q), chunk):
        b = q[a:a + chunk]
        d = p2[None, :] - 2.0 * b @ pts.T
        out[a:a + chunk] = np.argmin(d, axis=1)
    return out


# ---- poses ------------------------------------------------------------------------------------------------------------------
def _candidates(mdl: Mdl, pose: str) -> list:
    want = (pose or "match").strip()
    if want.lower() in ("match", "auto"):
        return poses(mdl)
    if want.lower() == "rest":
        return [("rest", "rest", None)]
    bits = want.replace(":", " ").split()
    if bits[0].lower() == "seq" and len(bits) > 1:
        si = int(bits[1])
    else:
        names = [q["label"].lower() for q in mdl.sequences]
        if want.lower() not in names:
            raise ValueError("no animation %r in the skeleton's model" % want)
        si = names.index(want.lower())
    if not (0 <= si < len(mdl.sequences)) or mdl.sequences[si]["seqgroup"]:
        raise ValueError("animation %d cannot be used as the pose" % si)
    return [("seq:%d:0" % si, mdl.sequences[si]["label"], si)]


def rank(mdl: Mdl, pos_work: np.ndarray, faces: np.ndarray, pose: str = "match", log=print):
    """(the poses tried as PoseFits, in the order tried, the index of the one picked)."""
    rows = []
    for spec, label, seq in _candidates(mdl, pose):
        bw = pose_matrices(mdl, seq)
        tris, bones = ref_mesh(mdl, bw)
        if len(tris) == 0:
            raise ValueError("the skeleton's model has no mesh to measure the pose by")
        f = _facing(mdl, seq, tris)
        xf = fit_xf(pos_work, f, tris.reshape(-1, 3))
        ov = _outline_overlap(to_model(pos_work, xf)[faces], tris, f)
        rows.append(PoseFit(ov, spec, label, seq, xf, tris, bones, f))
        log("  pose %-26s outlines overlap %.3f" % (label, ov))
    # the first pose in the order tried (the animations by number, rest last) within TIE of the best: near equal outlines are no reason to
    # bind in a weapon's idle rather than the plain one, nor in the rest pose, which no player ever stands in
    best = max(r.overlap for r in rows)
    tied = [i for i, r in enumerate(rows) if r.overlap >= best - TIE]
    pick = next((i for i in tied if rows[i].seq is not None), tied[0])
    return rows, pick


def skeleton_in(mdl: Mdl, pf: PoseFit) -> SK.Skel:
    return SK.Skel(mdl, pose_matrices(mdl, pf.seq), pf.tris, pf.bones)


# ---- bones ------------------------------------------------------------------------------------------------------------------
def welded(p: np.ndarray, faces: np.ndarray):
    """(welded index of every vertex, the first vertex of every welded point, welded edges both ways (k, 2))."""
    key = np.round(p / 1e-4).astype(np.int64)
    _, first, wid = np.unique(key, axis=0, return_index=True, return_inverse=True)
    wid = wid.reshape(-1)
    wf = wid[faces]
    e = np.concatenate([wf[:, [0, 1]], wf[:, [1, 2]], wf[:, [2, 0]]])
    e = np.unique(np.concatenate([e, e[:, ::-1]]), axis=0)
    e = e[e[:, 0] != e[:, 1]]
    return wid, first, e


def _mode_of_neighbours(bone, e, v):
    nb = bone[e[e[:, 0] == v, 1]]
    if not len(nb):
        return bone[v]
    vals, cnt = np.unique(nb, return_counts=True)
    return vals[np.argmax(cnt)]


def smooth_bones(bone: np.ndarray, e: np.ndarray, passes: int = 2) -> np.ndarray:
    """A point that shares its bone with fewer than two neighbours, where most of them share another, takes theirs; then each
    bone's points are kept in one piece: smaller pieces go to the bone most of their border touches."""
    bone = bone.copy()
    n = len(bone)
    for _ in range(passes):
        same = np.bincount(e[:, 0], weights=(bone[e[:, 0]] == bone[e[:, 1]]).astype(np.float64), minlength=n)
        deg = np.bincount(e[:, 0], minlength=n)
        for v in np.nonzero((same < 2) & (deg >= 3))[0]:
            m = _mode_of_neighbours(bone, e, v)
            if np.sum(bone[e[e[:, 0] == v, 1]] == m) >= 3:
                bone[v] = m
    # pieces: union-find over edges whose ends share a bone
    par = np.arange(n)

    def find(a):
        while par[a] != a:
            par[a] = par[par[a]]
            a = par[a]
        return a
    for a, b in e[bone[e[:, 0]] == bone[e[:, 1]]]:
        ra, rb = find(a), find(b)
        if ra != rb:
            par[ra] = rb
    root = np.array([find(i) for i in range(n)])
    for b in np.unique(bone):
        mine = np.nonzero(bone == b)[0]
        roots, cnt = np.unique(root[mine], return_counts=True)
        if len(roots) < 2:
            continue
        keep = roots[np.argmax(cnt)]
        for r in roots:
            if r == keep:
                continue
            piece = mine[root[mine] == r]
            inside = np.isin(e[:, 0], piece) & ~np.isin(e[:, 1], piece)
            border = bone[e[inside, 1]]
            if len(border):
                vals, c = np.unique(border, return_counts=True)
                bone[piece] = vals[np.argmax(c)]
    return bone


PART_ROLES = {"head": ("head", "neck"), "torso": ("spine", "pelvis", "clavicle", "neck"), "skirt": ("pelvis", "thigh", "spine"),
              "arm": ("clavicle", "upperarm", "forearm"), "hand": ("hand", "finger", "forearm"), "leg": ("thigh", "calf", "pelvis"),
              "foot": ("foot", "toe", "calf"), "worn": ("spine",)}


def _allowed(sk, part: str) -> np.ndarray:
    """The bones a point of this part (parts.PARTS) may follow: its own, by role (and side for a limb)."""
    bits = part.split()
    roles = PART_ROLES.get(bits[0], ())
    side = bits[1] if len(bits) > 1 else None
    ok = np.zeros(len(sk.role), dtype=bool)
    for b in range(len(sk.role)):
        if sk.role[b] in roles and (side is None or sk.role[b] in ("pelvis", "spine", "neck") or sk.side[b] in (side, None)):
            ok[b] = True
    return ok


def assign(mdl: Mdl, sk: SK.Skel, p: np.ndarray, faces: np.ndarray, recipe: dict, parts=None) -> np.ndarray:
    """A bone for every vertex of the mesh (model space p, in the pose sk was made for), by the recipe (module notes)."""
    wid, first, e = welded(p, faces)
    up = p[first]
    if recipe.get("method") == "segments":
        D, _ = sk.distances(up)
        w = np.array([TORSO_BIAS if k == "torso" else (1.15 if k == "shoulder" else 1.0) for k in sk.kind])
        De = D * w[None, :]
        arm = np.array([k == "arm" for k in sk.kind])
        far = D > ARM_REACH * sk.radius["arm"]
        De[:, arm] = np.where(far[:, arm], np.inf, De[:, arm])
        bone = np.argmin(De, axis=1)
        bad = ~np.isfinite(De[np.arange(len(up)), bone])
        if bad.any():
            bone[bad] = np.argmin(D[bad], axis=1)
    else:
        pts, sb = _samples(sk.ref_tris, sk.ref_bones)
        bone = sb[_nearest(up, pts)]
    bone = sk.carrier[bone]
    vp = None if parts is None else np.asarray(parts)[first]
    bone = _own_parts(sk, up, bone, vp)
    if recipe.get("skirt"):
        hips = [sk.org[b][2] for b in (sk.bone("thigh", "L"), sk.bone("thigh", "R")) if b is not None]
        pelvis = sk.bone("pelvis")
        if hips and pelvis is not None:
            D, _ = sk.distances(up)
            leg = np.array([sk.role[b] in ("thigh", "calf") for b in bone])
            off = D[np.arange(len(up)), bone] > SKIRT * sk.radius["leg"]
            low = up[:, 2] < float(np.mean(hips))
            bone = np.where(leg & off & low, pelvis, bone)
    if recipe.get("coat"):
        dense, _ = _samples(p[faces], np.zeros((len(faces), 3), dtype=np.int64), 4)
        bone = coat_bones(sk, up, bone, dense)
    # a lone point (no neighbour shares its bone) takes its neighbours'
    same = np.bincount(e[:, 0], weights=(bone[e[:, 0]] == bone[e[:, 1]]).astype(np.float64), minlength=len(up))
    for v in np.nonzero(same == 0)[0]:
        bone[v] = _mode_of_neighbours(bone, e, v)
    if recipe.get("smooth"):
        bone = smooth_bones(bone, e)
    # the smoothing may move a skirt's point onto a calf (its neighbour's bone): back onto its own part's bones (the skirt only:
    # done for every part, it cost the deformation more than it gained on the test set)
    bone = _own_parts(sk, up, bone, vp, only=("skirt",))
    if recipe.get("cloth") and vp is not None:
        bone = cloth_bones(sk, up, bone, vp)
    bone = own_shoulder(sk, up, own_leg(sk, up, bone, e, seat=True))
    bone = head_bones(sk, up, bone)
    if recipe.get("hung"):
        from mg import parts as PT
        bone = hung_on_head(sk, up, bone, e, p[faces], None if vp is None else vp == PT.INDEX["worn"])
    if vp is not None:
        # a tank or a pack is stiff: all of it on the uppermost spine bone
        from mg import parts as PT
        spine = [b for b in set(sk.carrier.tolist()) if sk.role[b] == "spine"]
        if spine:
            bone[vp == PT.INDEX["worn"]] = max(spine, key=lambda b: sk.org[b][2])
    return bone[wid]


SHOULDER_TOP, SHOULDER_DEEP = 0.5, 1.7   # own_shoulder: the round of a shoulder, in arm radii above the joint and before or behind it


def own_shoulder(sk, up, bone):
    """The round of the shoulder goes with the arm. An arm is cut off the body up to the armpit; what lies above that and outside the joint
    would stay behind on the collar bone and stick out like a flap when the arm moves. In 19 of the game's own models 71 to 100 of a hundred
    points outside the joint and up to half an arm's radius above it are the upper arm's; so they start here (the sweep may choose again). Where the figure's arms hang nearer
    to the body than the skeleton's, outside means outside the middle of its own upper arm."""
    bone = np.asarray(bone).copy()
    a, b = sk.bone("upperarm", "L"), sk.bone("upperarm", "R")
    if a is None or b is None or np.linalg.norm((sk.org[a] - sk.org[b])[:2]) < 1e-6:
        return bone
    d = (sk.org[a] - sk.org[b])[:2]
    d = d / np.linalg.norm(d)
    r = sk.radius["arm"]
    trunk = np.array([str(x) in ("clavicle", "spine") for x in sk.role])
    for ua, sg in ((a, 1.0), (b, -1.0)):
        q = up[:, :2] - sk.org[ua][:2]
        out, high = sg * (q @ d), up[:, 2] - sk.org[ua][2]
        fore = np.abs(q @ np.array([-d[1], d[0]]))
        top = (bone == ua) & (high > -2.5 * r)
        if top.sum() < 5:
            continue                                   # no free arm here: nothing for the shoulder to go with
        bone[trunk[bone] & (out > min(0.0, float(out[top].mean()))) & (high < SHOULDER_TOP * r) & (high > -2.5 * r) & (fore < SHOULDER_DEEP * r)] = ua
    return bone


LEG_PIECE = 0.02        # of the points below the hips: what a leg's piece of the surface has at least
LEG_SEAT = 0.3          # of the way from the hips to the ground: how far down a point between the thighs can be the pelvis's
LEG_STEPS = 24          # heights looked at between the hips and the ground
LEG_LINE = 0.1          # of a leg's radius: nearer than this to the line between the legs a point may follow either


def own_leg(sk, up, bone, e, seat=False):
    """A leg follows its own bones. Below the crotch a leg in trousers is a piece of the surface by itself; where one of its points hangs on
    the other leg's bone (legs that stand closer together or farther to one side than the skeleton's are nearer to the wrong one there) it
    takes the same bone of its own side, else a sheet is torn between the legs with every step. up, bone: a welded point each; e: their edges
    both ways. Above, where they touch, the line between them decides. seat: the crotch hung on the pelvis, for the first binding (the sweep's
    choice is not taken back later). Unchanged where the legs are one piece down to the ground (a robe)."""
    tl, tr = sk.bone("thigh", "L"), sk.bone("thigh", "R")
    if tl is None or tr is None:
        return bone
    a, b = sk.org[tl], sk.org[tr]
    d = (a - b)[:2]
    if np.linalg.norm(d) < 1e-6:
        return bone
    bone = np.asarray(bone).copy()
    role, side = np.array([str(r) for r in sk.role]), np.array([str(s) for s in sk.side])
    leg = np.isin(role, ("thigh", "calf", "foot", "toe")) & np.isin(side, ("L", "R"))
    twin = np.arange(len(role))
    for x in np.nonzero(leg)[0]:
        o = sk.bone(role[x], "R" if side[x] == "L" else "L")
        twin[x] = x if o is None else sk.carrier[o]
    across = (up[:, :2] - 0.5 * (a + b)[:2]) @ (d / np.linalg.norm(d))
    ground, hips = float(up[:, 2].min()), 0.5 * float(a[2] + b[2])
    low = ~np.isin(role, ("clavicle", "upperarm", "forearm", "hand", "finger"))[bone] & (up[:, 2] < hips)
    n = len(up)
    for z in np.linspace(hips, ground, LEG_STEPS + 1)[1:-1]:
        # from the hips down: the first height below which two pieces stand on the ground
        on = low & (up[:, 2] < z)
        ee = e[on[e[:, 0]] & on[e[:, 1]]]
        lab = np.where(on, np.arange(n), n)
        while True:
            m = lab.copy()
            np.minimum.at(m, ee[:, 0], lab[ee[:, 1]])
            if (m == lab).all():
                break
            lab = m
        ids, count = np.unique(lab[on], return_counts=True)
        stand = [k for k, c in zip(ids, count) if c >= LEG_PIECE * low.sum() and up[lab == k, 2].min() < ground + 0.1 * (hips - ground)]
        if len(stand) < 2:
            continue
        at = {k: float(across[lab == k].mean()) for k in stand}
        mid = 0.5 * (max(at.values()) + min(at.values()))
        for k in stand:
            q = (lab == k) & leg[bone] & (side[bone] != ("L" if at[k] > mid else "R"))
            bone[q] = twin[bone[q]]
        # above it, where the legs touch (knees, thighs) or a jacket hangs over them: by the line between the two
        q = low & (up[:, 2] >= z) & leg[bone] & (side[bone] != np.where(across > mid, "L", "R")) & (np.abs(across - mid) > LEG_LINE * sk.radius["leg"])
        bone[q] = twin[bone[q]]
        # the crotch is the pelvis's: a triangle from one thigh straight to the other is pulled long as soon as the legs part
        hip = sk.bone("pelvis", None) if seat else None
        if hip is not None:
            both = ((bone[e[:, 0]] == tl) & (bone[e[:, 1]] == tr)) | ((bone[e[:, 0]] == tr) & (bone[e[:, 1]] == tl))
            pts = np.unique(e[both])
            bone[pts[up[pts, 2] > hips - LEG_SEAT * (hips - ground)]] = hip
        break
    return bone


HEAD_REACH = 0.11       # of the height: how far from the head's axis a point is still the head's (a cap's brim, not a shoulder)


def head_bones(sk, up, bone):
    """The head whole: every point above the line where the skeleton's own mesh ends its head (its lowest point on the head
    bone, the game's neck cut) and near the head's axis is on the head bone, so a jaw or a chin never rides the chest and the
    face does not smear when the head turns."""
    head = sk.bone("head")
    if head is None:
        return bone
    mine = sk.ref_tris.reshape(-1, 3)[np.asarray(sk.ref_bones).reshape(-1) == head]
    if len(mine) < 8:
        return bone
    o = sk.org[head]
    cut = o[2] + float(np.percentile(mine[:, 2] - o[2], 5))
    near = np.linalg.norm(up[:, :2] - o[:2], axis=1) < HEAD_REACH * float(sk.height)
    bone = bone.copy()
    bone[(up[:, 2] >= cut) & near] = head
    return bone


HUNG_WIDE = 1.1         # hung_on_head: farther from the neck's line than this many of the head's own radii ...
HUNG_LOW = 0.5          # ... and this many arm radii above the shoulder joints
HUNG_AIR = 0.6          # with at least this much air under it before the shoulder comes (units)
HUNG_NEAR = 2.0         # and at most this many times as far from the head's points, along the surface, as from the body's


def _solid_ends(P, tris):
    """For each point just inside a closed surface: how far straight down the solid goes on, and how much air is under that."""
    a, b, c = tris[:, 0], tris[:, 1], tris[:, 2]
    d = (b[:, 1] - c[:, 1]) * (a[:, 0] - c[:, 0]) + (c[:, 0] - b[:, 0]) * (a[:, 1] - c[:, 1])
    d = np.where(np.abs(d) < 1e-9, np.nan, d)
    thick, air = np.zeros(len(P)), np.full(len(P), np.inf)
    for n, p in enumerate(P):
        u = ((b[:, 1] - c[:, 1]) * (p[0] - c[:, 0]) + (c[:, 0] - b[:, 0]) * (p[1] - c[:, 1])) / d
        v = ((c[:, 1] - a[:, 1]) * (p[0] - c[:, 0]) + (a[:, 0] - c[:, 0]) * (p[1] - c[:, 1])) / d
        hit = (u >= 0) & (v >= 0) & (u + v <= 1)
        z = np.sort(p[2] - (u * a[:, 2] + v * b[:, 2] + (1 - u - v) * c[:, 2])[hit])
        z = z[z > 0]
        if len(z):
            thick[n] = z[0]
            air[n] = z[1] - z[0] if len(z) > 1 else np.inf
    return thick, air


def hung_on_head(sk, up, bone, e, tris, worn=None):
    """What hangs on the head goes with it whole: the lower half of a mask, a chin, a hose. head_bones ends the head where the skeleton's own
    face ends, and the rest stays on the chest: it smears over the figure when the head turns. Two things are taken, above the shoulders and
    beside the neck only: what lies before the neck within the head's own width; and what is joined to the head and has air under it before
    the shoulder comes and touches the head with most of its edge (a loop of hose; not a shoulder pad or a collar), up to where the body is much nearer along the surface: a hose's
    last bit goes over to the chest. tris: the surface (triangles' corners); worn: the points of a thing on the back, which stay."""
    head, sh = sk.bone("head"), [sk.org[b][2] for b in (sk.bone("upperarm", "L"), sk.bone("upperarm", "R")) if b is not None]
    spine = [b for b in range(len(sk.role)) if sk.role[b] == "spine"]
    on = bone == head
    toes = [q - a for b, a, q in sk.segments if sk.role[b] == "foot"]
    if head is None or not sh or not spine or not toes or on.sum() < 8:
        return bone
    ahead = np.mean(toes, axis=0)[:2]
    ahead = ahead / max(np.linalg.norm(ahead), 1e-9)
    o, s = sk.org[head], sk.org[max(spine, key=lambda b: sk.org[b][2])]
    low = float(np.mean(sh)) + HUNG_LOW * sk.radius["arm"]
    t = np.clip((up[:, 2] - s[2]) / max(o[2] - s[2], 1e-6), 0.0, 1.0)[:, None]
    d = up[:, :2] - (s[:2] + t * (o[:2] - s[:2]))
    r = np.linalg.norm(d, axis=1)
    top = on & (up[:, 2] > o[2])
    if not top.any():
        return bone
    own = float(np.median(r[top]))
    free = (up[:, 2] >= low) & (r > HUNG_WIDE * own) & ~on
    if worn is not None:
        free &= ~worn
    chin = free & (d @ ahead > 0.0) & (np.abs(d @ np.array([-ahead[1], ahead[0]])) < own)
    # inside the surface by a little, along the way to its neighbours' middle
    cnt = np.bincount(e[:, 0], minlength=len(up))
    mid = np.stack([np.bincount(e[:, 0], weights=up[e[:, 1], q], minlength=len(up)) for q in range(3)], axis=1) / np.maximum(cnt, 1)[:, None]
    at = np.nonzero(free)[0]
    if not len(at):
        return bone
    thick, air = _solid_ends(up[at] + 0.3 * (mid[at] - up[at]), tris)
    loop = np.zeros(len(up), dtype=bool)
    loop[at] = (air >= HUNG_AIR) & (up[at, 2] - thick > low - sk.radius["arm"])
    # a loop's own small pieces between such points come along
    for _ in range(2):
        n = np.bincount(e[:, 0], weights=loop[e[:, 1]].astype(np.float64), minlength=len(up))
        loop |= free & (n > 0.5 * cnt)
    long = np.linalg.norm(up[e[:, 0]] - up[e[:, 1]], axis=1)

    def far(start, over):
        """The way along the surface from any of `start`, over the points `over` only."""
        d = np.where(start, 0.0, np.inf)
        go = over[e[:, 1]]
        for _ in range(len(up)):
            n = d.copy()
            np.minimum.at(n, e[go, 1], d[e[go, 0]] + long[go])
            if (n == d).all():
                break
            d = n
        return d
    # what sits on the shoulders (pads, a collar, a pack's top) also arches over air; but a hose is held by the head with most of its edge
    loop &= ~chin
    piece = np.arange(len(up))
    ee = e[loop[e[:, 0]] & loop[e[:, 1]]]
    for _ in range(len(up)):
        m = piece.copy()
        np.minimum.at(m, ee[:, 0], piece[ee[:, 1]])
        if (m == piece).all():
            break
        piece = m
    for k in np.unique(piece[loop]):
        mine = loop & (piece == k)
        beside = np.unique(e[mine[e[:, 0]] & ~mine[e[:, 1]], 1])
        if not len(beside) or np.mean((on | chin)[beside]) <= 0.5:
            loop[mine] = False
    a = far(on | chin, loop)
    take = chin | (loop & np.isfinite(a) & (a <= HUNG_NEAR * far(~on & ~free, free)))
    bone = bone.copy()
    bone[take] = head
    return bone


def _own_parts(sk, up, bone, vp, only=None):
    """Every point on a bone of its own part (parts.py): an arm's points never on the torso, a coat's never on an arm or a
    calf; a point on another part's bone takes the nearest bone of its own."""
    if vp is None:
        return bone
    from mg import parts as PT
    D, _ = sk.distances(up)
    bone = bone.copy()
    for k, name in enumerate(PT.PARTS):
        if k == 0 or (only is not None and name not in only):
            continue
        sel = np.nonzero(vp == k)[0]
        if not len(sel):
            continue
        ok = _allowed(sk, name) & np.isfinite(D).any(axis=0)
        if not ok.any():
            continue
        bad = ~ok[bone[sel]]
        if bad.any():
            cols = np.nonzero(ok)[0]
            bone[sel[bad]] = sk.carrier[cols[np.argmin(D[sel[bad]][:, cols], axis=1)]]
    return bone


def cloth_bones(sk: SK.Skel, up: np.ndarray, bone: np.ndarray, vp) -> np.ndarray:
    """A coat's skirt on the bones the donor moves its own coat with (bones of no limb or trunk that carry its mesh below the hips): each
    point takes the bone of the donor's coat at the same place round the body and the same share of the way from the hips to the hem.
    Unchanged when the donor has none."""
    from mg import parts as PT
    hips = [sk.org[b][2] for b in (sk.bone("thigh", "L"), sk.bone("thigh", "R")) if b is not None]
    mine = np.nonzero(vp == PT.INDEX["skirt"])[0]
    if not hips or not len(mine):
        return bone
    hip = float(np.mean(hips))
    pts, sb = _samples(sk.ref_tris, sk.ref_bones)
    free = np.array([r is None for r in sk.role])
    on = free[sb] & (pts[:, 2] < hip + 0.05 * sk.height)
    if on.sum() < 50:
        return bone
    pelvis = sk.bone("pelvis")
    if pelvis is not None:
        on |= (sb == pelvis) & (pts[:, 2] < hip + 0.05 * sk.height)

    def place(P):
        mid = 0.5 * (P[:, :2].min(axis=0) + P[:, :2].max(axis=0))
        size = np.maximum(0.5 * np.ptp(P[:, :2], axis=0), 1e-6)
        d = (P[:, :2] - mid) / size
        d /= np.maximum(np.linalg.norm(d, axis=1), 1e-6)[:, None]
        return np.concatenate([d, 1.5 * np.clip((hip - P[:, 2]) / max(hip - float(P[:, 2].min()), 1e-6), -0.2, 1.0)[:, None]], axis=1)
    out = bone.copy()
    out[mine] = sb[on][_nearest(place(up[mine]), place(pts[on]))]
    return out


def coat_frame(sk: SK.Skel, P: np.ndarray, dense: np.ndarray | None = None):
    """(across, hips z, the hem's z or None, the body's height) of a long garment, from the points P (model space, in sk's
    pose): across is each point's place left to right from the middle between the hips (+ toward the left hip), in shares
    of the hips' spacing. The hem is the lowest height down to which, without a break, the mesh has points between the legs
    (COAT_GAP; dense: points spread over the mesh's triangles, for that search); None when that is less than COAT_MIN below
    the hips (trousers, or a short jacket)."""
    bl, br = sk.bone("thigh", "L"), sk.bone("thigh", "R")
    if bl is None or br is None:
        return None, None, None, None
    a, b = sk.org[bl], sk.org[br]
    d = (a - b)[:2]
    w = float(np.linalg.norm(d))
    if w < 1e-6:
        return None, None, None, None
    d = d / w
    mid = (a + b) / 2.0
    across = ((P[:, :2] - mid[:2]) @ d) / w
    hips = float(mid[2])
    H = float(P[:, 2].max() - P[:, 2].min())
    step = 0.02 * H
    D = P if dense is None else dense
    inner = np.abs(((D[:, :2] - mid[:2]) @ d) / w) < COAT_GAP
    hem = hips
    z = hips - step
    lowest = float(P[:, 2].min())
    while z > lowest:
        if not (inner & (D[:, 2] <= z + step / 2) & (D[:, 2] > z - step / 2)).any():
            break
        hem = z
        z -= step
    if hips - hem < COAT_MIN * H:
        return across, hips, None, H
    return across, hips, hem, H


def coat_bones(sk: SK.Skel, up: np.ndarray, bone: np.ndarray, dense: np.ndarray | None = None) -> np.ndarray:
    """A long garment bound the way The Specialists' coat models are (HF_Officer): the band just below the hips on the pelvis,
    each half below it on the thigh of its side, nothing of it on the knees or calves. Only points that were on the pelvis or
    a leg bone change (a hand hanging beside the coat keeps its arm); below the hem the legs keep their bones."""
    across, hips, hem, H = coat_frame(sk, up, dense)
    if hem is None:
        return bone
    pelvis = sk.bone("pelvis")
    tl, tr = sk.bone("thigh", "L"), sk.bone("thigh", "R")
    if pelvis is None:
        return bone
    legish = np.array([sk.role[b] in ("thigh", "calf", "foot", "toe", "pelvis") for b in bone])
    z = up[:, 2]
    skirt = legish & (z <= hips) & (z >= hem)
    out = bone.copy()
    out[skirt & (z >= hips - COAT_BAND * H)] = pelvis
    low = skirt & (z < hips - COAT_BAND * H)
    out[low & (across >= 0)] = tl
    out[low & (across < 0)] = tr
    return out


def make_bound(mdl: Mdl, rows, pick: int, pos_work: np.ndarray, faces: np.ndarray, recipe: dict | None = None,
               parts=None) -> Bound:
    pf = rows[pick]
    recipe = dict(DEFAULT if recipe is None else recipe)
    sk = skeleton_in(mdl, pf)
    p = to_model(pos_work, pf.xf)
    bone = assign(mdl, sk, p, faces, recipe, parts)
    used = np.unique(bone)
    notes = ["%d bones carry it: %s" % (len(used), ", ".join(mdl.bones[b].name for b in used))]
    b = Bound(p, bone, pf.spec, pf.label, pf.seq, pf.overlap, [(r.overlap, r.spec, r.label) for r in rows],
              float(p[:, 2].max() - p[:, 2].min()), notes, recipe, pf)
    b.skel = sk
    return b


def bind(mdl: Mdl, pos_work: np.ndarray, faces: np.ndarray, pose: str = "match", log=print, recipe: dict | None = None) -> Bound:
    """The made mesh (working frame) on the skeleton: pose "match" (the most like it), "rest", "seq:N[:F]" or an animation's name."""
    rows, pick = rank(mdl, pos_work, faces, pose, log)
    log("pose: %s (outlines overlap %.3f with the skeleton's own mesh in it)" % (rows[pick].label, rows[pick].overlap))
    b = make_bound(mdl, rows, pick, pos_work, faces, recipe)
    b.rows, b.pick = rows, pick
    return b


def readback(path: str, bound: Bound, faces_count: int):
    """The written .mdl read again (core/mdl_read.py, not SMAK): (triangles of body 0, its points posed as bound, the farthest any
    of them is from the nearest point that was put in)."""
    mdl = Mdl.load(path)
    g = mdl.geometry(0)
    bw = pose_matrices(mdl, bound.seq)
    wv, _ = mdl.world_vertices(g, bw)
    used = np.unique(np.concatenate([m.tris[:, :, 0].reshape(-1) for m in g.meshes if len(m.tris)]))
    pts = wv[used]
    near = _nearest(pts, bound.pos)
    err = float(np.linalg.norm(pts - bound.pos[near], axis=1).max()) if len(pts) else math.inf
    back = _nearest(bound.pos, pts)
    err2 = float(np.linalg.norm(bound.pos - pts[back], axis=1).max()) if len(pts) else math.inf
    return g.triangle_count(), mdl, max(err, err2)
