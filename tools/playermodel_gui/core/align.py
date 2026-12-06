"""Puts a Meshy character onto the donor's skeleton: facing, size, position, and the heights of his joints.

A playermodel's bones are the donor's, at the donor's heights, so the mesh has to bend where those bones bend: the knee of the mesh
at the knee bone, the armpit at the armpit. The mesh is first turned to face the way the donor faces, scaled to the donor's height and
centred on him, then stretched up and down between a few landmarks measured from its front silhouette (crotch, armpit, neck, top).

The front silhouette is a picture of the mesh seen from the front, drawn by the program's own renderer. Its rows tell where the legs
part (the crotch), where the arms part from the body (the armpit). The neck is the thinnest cross-section (front width times
side depth) between the shoulders and the head: by width alone a high collar or a wide cap makes the lower face look like
the neck, and the jaw ends up on the neck bone.
ASCII only.
"""
from __future__ import annotations

from dataclasses import dataclass, field

import numpy as np

from core import render as R
from core.skeleton import Roles

PPU = 4.0                 # silhouette pixels per unit


@dataclass
class Landmarks:
    ground: float
    top: float
    crotch: float | None = None       # where the legs part (None when they never do)
    apex: float | None = None         # the armpit: the highest row where an arm is separate from the body
    neck: float | None = None         # narrowest part of the neck
    mid_x: float = 0.0
    notes: list = field(default_factory=list)


def front_silhouette(pos: np.ndarray, faces: np.ndarray, lo_z: float, hi_z: float, mid_x: float, half_w: float = 30.0):
    """Boolean image (rows from the top: hi_z at row 0), seen from the front, plus the mapping (x of column 0, z of row 0)."""
    w = int(2 * half_w * PPU)
    h = int((hi_z - lo_z) * PPU) + 2
    cam = R.Camera(yaw=0.0, pitch=0.0, dist=200.0, target=(mid_x, 0.0, (lo_z + hi_z) * 0.5), fov=0.0, ortho_scale=PPU)
    sil = R.silhouette(pos[faces], cam, w, h, cull=False)
    # in this camera, column c is x = mid_x + (c + 0.5 - w/2)/PPU and row r is z = z_c - (r + 0.5 - h/2)/PPU
    return sil, (mid_x - (w / 2.0) / PPU, (lo_z + hi_z) * 0.5 + (h / 2.0) / PPU)


def side_silhouette(pos: np.ndarray, faces: np.ndarray, lo_z: float, hi_z: float, mid_x: float, mid_y: float, half_w: float = 30.0):
    """The same picture seen from the side; rows match front_silhouette's for the same lo_z and hi_z."""
    w = int(2 * half_w * PPU)
    h = int((hi_z - lo_z) * PPU) + 2
    cam = R.Camera(yaw=90.0, pitch=0.0, dist=200.0, target=(mid_x, mid_y, (lo_z + hi_z) * 0.5), fov=0.0, ortho_scale=PPU)
    return R.silhouette(pos[faces], cam, w, h, cull=False)


def runs(row: np.ndarray):
    """[(start, end)) column runs of True in a boolean row."""
    d = np.diff(np.concatenate([[0], row.astype(np.int8), [0]]))
    return list(zip(np.nonzero(d == 1)[0].tolist(), np.nonzero(d == -1)[0].tolist()))


def _clean(rs, gap_cols: int, min_cols: int):
    """Join runs closer than gap_cols apart and drop runs narrower than min_cols."""
    out = []
    for a, b in rs:
        if out and a - out[-1][1] < gap_cols:
            out[-1] = (out[-1][0], b)
        else:
            out.append((a, b))
    return [r for r in out if r[1] - r[0] >= min_cols]


def row_runs(sil: np.ndarray, org, z: float, gap: float = 0.45, min_w: float = 0.5):
    """Runs of one row, in x units: [(x0, x1), ...]."""
    r = int(round((org[1] - z) * PPU - 0.5))
    if r < 0 or r >= sil.shape[0]:
        return []
    cs = _clean(runs(sil[r]), int(gap * PPU), int(min_w * PPU))
    return [(org[0] + a / PPU, org[0] + b / PPU) for a, b in cs]


def landmarks(pos: np.ndarray, faces: np.ndarray, mid_x: float | None = None) -> Landmarks:
    ground, top = float(pos[:, 2].min()), float(pos[:, 2].max())
    H = top - ground
    if mid_x is None:
        band = (pos[:, 2] > ground + 0.25 * H) & (pos[:, 2] < ground + 0.5 * H)
        mid_x = float(np.median(pos[band, 0])) if band.any() else float(np.median(pos[:, 0]))
    lm = Landmarks(ground, top, mid_x=mid_x)
    sil, org = front_silhouette(pos, faces, ground - 1.0, top + 1.0, mid_x)

    def rr(z):
        return row_runs(sil, org, z)

    # crotch: going down from the waist, the top of the first gap that lets daylight through at the mid line for a stretch
    z = ground + 0.58 * H
    run = 0.0
    while z > ground + 0.12 * H:
        r = rr(z)
        covered = any(a - 0.05 <= mid_x <= b + 0.05 for a, b in r)
        if covered:
            run = 0.0
        else:
            run += 1.0 / PPU
            if run >= 1.5:
                lm.crotch = z + run - 1.0 / PPU
                break
        z -= 1.0 / PPU
    if lm.crotch is None:
        lm.notes.append("the legs never part in the front view: crotch height taken from the donor's proportions")
    # armpit: the highest row (below the shoulders) where the body has an arm run beside it and that holds for a stretch below it
    apex = None
    z = ground + 0.86 * H
    run_len = 0.0
    zlow = ground + 0.40 * H
    while z > zlow:
        r = rr(z)
        mid_runs = [i for i, (a, b) in enumerate(r) if a - 0.05 <= mid_x <= b + 0.05]
        flanked = bool(mid_runs) and 0 < mid_runs[0] < len(r) - 1
        if flanked:
            run_len += 1.0 / PPU
            if run_len >= 1.5 and apex is None:
                apex = z + run_len - 1.0 / PPU
                break
        else:
            run_len = 0.0
        z -= 1.0 / PPU
    lm.apex = apex
    if apex is None:
        lm.notes.append("no gap between an arm and the body: the armpit height is taken from the donor's proportions")
    # neck: the thinnest cross-section (front width times side depth) between the shoulders and the top of the head
    upper = pos[:, 2] > ground + 0.78 * H
    mid_y = float(np.median(pos[upper, 1])) if upper.any() else float(np.median(pos[:, 1]))
    side = side_silhouette(pos, faces, ground - 1.0, top + 1.0, mid_x, mid_y)
    rows = []
    z = ground + 0.93 * H
    while z > ground + 0.78 * H:
        mr = [(a, b) for a, b in rr(z) if a - 0.05 <= mid_x <= b + 0.05]
        r = int(round((org[1] - z) * PPU - 0.5))
        sr = _clean(runs(side[r]), int(0.45 * PPU), int(0.5 * PPU)) if 0 <= r < side.shape[0] else []
        if mr and sr:
            depth = max(b - a for a, b in sr) / PPU
            rows.append(((mr[0][1] - mr[0][0]) * depth, z))
        z -= 1.0 / PPU
    if rows:
        least = min(a for a, _ in rows)
        zl = max(z for a, z in rows if a == least)
        # of the rows about as thin, the lowest close by: the chin stays above the cut
        lm.neck = min(z for a, z in rows if a <= least * 1.03 and zl - z <= 1.5)
    return lm


def detect_facing(pos: np.ndarray, mid_x: float) -> bool:
    """True when the character faces -Y (the toes are further toward -Y than the shins)."""
    ground, top = float(pos[:, 2].min()), float(pos[:, 2].max())
    H = top - ground
    foot = pos[(pos[:, 2] < ground + 0.045 * H)]
    shin = pos[(pos[:, 2] > ground + 0.12 * H) & (pos[:, 2] < ground + 0.25 * H)]
    if len(foot) < 6 or len(shin) < 6:
        return True
    return float(foot[:, 1].mean()) <= float(shin[:, 1].mean())


def turn_z(pos: np.ndarray, quarter_turns: int) -> np.ndarray:
    q = quarter_turns % 4
    out = pos.copy()
    for _ in range(q):
        x, y = out[:, 0].copy(), out[:, 1].copy()
        out[:, 0], out[:, 1] = -y, x
    return out


def swap_up(pos: np.ndarray, up: str) -> np.ndarray:
    """Input given Z up needs nothing; the importers already turn a Y up file. This is for a file whose up axis was guessed wrong."""
    if up == "z":
        return pos
    out = pos.copy()
    out[:, 1], out[:, 2] = -pos[:, 2], pos[:, 1]
    return out


def donor_landmarks(roles: Roles, donor_top: float, donor_ground: float) -> dict:
    j = roles.joints
    hip = j["L_thigh"][2]
    return {
        "ground": donor_ground,
        "crotch": hip - 3.0,
        "apex": j["L_upper"][2] - 3.0,
        "neck": 0.5 * (j["neck"][2] + j["head"][2]),
        "top": donor_top,
        "mid_x": 0.5 * (j["L_thigh"][0] + j["R_thigh"][0]),
        "mid_y": j["pelvis"][1],
    }


def warp_z(z: np.ndarray, src: list, dst: list) -> np.ndarray:
    """Piecewise linear map through paired landmark heights (both increasing); extended with slope 1 beyond the ends."""
    src = np.asarray(src, dtype=np.float64)
    dst = np.asarray(dst, dtype=np.float64)
    out = np.interp(z, src, dst)
    out = np.where(z < src[0], dst[0] + (z - src[0]), out)
    out = np.where(z > src[-1], dst[-1] + (z - src[-1]), out)
    return out


@dataclass
class AlignInfo:
    scale: float
    landmarks_src: Landmarks
    landmarks_dst: dict
    turned: int
    notes: list = field(default_factory=list)


def align(pos: np.ndarray, faces: np.ndarray, roles: Roles, donor_top: float, donor_ground: float, turn: int | None = None,
          warp: bool = True, scale_mul: float = 1.0):
    """Returns (aligned positions, AlignInfo). turn: quarter turns about Z to apply first (None = detect the facing)."""
    p = np.asarray(pos, dtype=np.float64).copy()
    notes = []
    if turn is None:
        mid0 = float(np.median(p[:, 0]))
        turn = 0 if detect_facing(p, mid0) else 2
        if turn:
            notes.append("he faced +Y, so he was turned around")
    p = turn_z(p, turn)
    ground, top = float(p[:, 2].min()), float(p[:, 2].max())
    s = (donor_top - donor_ground) / max(top - ground, 1e-6) * scale_mul
    p = (p - np.array([0.0, 0.0, ground])) * s
    dl = donor_landmarks(roles, donor_top, donor_ground)
    p[:, 2] += donor_ground
    lm = landmarks(p, faces)
    # centre on the donor: x on the mid line, y so that the torso lines up with the donor's
    H = lm.top - lm.ground
    band = (p[:, 2] > lm.ground + 0.5 * H) & (p[:, 2] < lm.ground + 0.8 * H)
    p[:, 0] += dl["mid_x"] - lm.mid_x
    my = float(np.median(p[band, 1])) if band.any() else float(np.median(p[:, 1]))
    p[:, 1] += (roles.joints["spine1"][1] - my)
    lm = landmarks(p, faces, dl["mid_x"])
    notes += lm.notes
    if warp:
        src = [lm.ground]
        dst = [dl["ground"]]
        for name in ("crotch", "apex", "neck"):
            v = getattr(lm, name)
            if v is not None and v > src[-1] + 1.0 and dl[name] > dst[-1] + 1.0:
                src.append(v)
                dst.append(dl[name])
        src.append(lm.top)
        dst.append(dl["top"])
        if len(src) > 2:
            p[:, 2] = warp_z(p[:, 2], src, dst)
        lm2 = landmarks(p, faces, dl["mid_x"])
    else:
        lm2 = lm
    return p, AlignInfo(s, lm2, dl, turn, notes)
