"""Step 3 of the workflow: every vertex follows exactly one bone, and no triangle may tear.

A GoldSrc model gives each vertex ONE bone. So the mesh is cut into regions, each region goes to a bone, and the rules below keep the
triangles that join two regions from stretching when the bones move apart.

 1. Arms. The front silhouette says where an arm is separate from the body; the body's edge there (found per row) splits the arm from the
    torso, and above the armpit (z_apex) whatever lies outside that edge is shoulder. The arm is then turned about the shoulder to the
    donor's arm angle, as far as it can go without sinking into the torso.
 2. Legs. A cone below each hip joint (hip_cone_deg) and a plane at the ankle (ankle_mix, ankle_off).
 3. Head. Everything above the neck cut goes to the head bone, jaw and chin included.
 4. The rest is torso, split between pelvis, spine and neck at the midpoints between the donor's spine joints.
 5. Within an arm or a leg, planes through the elbow, wrist, knee: the part beyond the plane follows the lower bone.
 6. Smoothing, then fix_skips: a triangle may only join one bone or a parent and child. Where it joins two regions that are not
    neighbours (an arm against the hip, one thigh against the other) it is cut out and the hole closed on each side with a cap.

The parameters are measured from the mesh; every one of them can be set by hand. The donor's own joint heights come from its bones.
ASCII only.
"""
from __future__ import annotations

from dataclasses import dataclass, field, replace

import numpy as np

from core import align as A
from core import topo
from core.mdl_read import Mdl
from core.skeleton import Roles


@dataclass
class SkinParams:
    z_apex: float = 55.9              # armpit height
    clav_z: float = 58.0              # shoulder height: below it the arm's own bone starts at the body's edge
    hip_cone_deg: float = 58.0
    ankle_mix: float = 0.5
    ankle_off: float = 0.0
    head_z: float = 64.3              # neck cut: above it, the head bone
    crotch_z: float = 36.5
    arm_turn: float = 1.0             # 1 = turn the arms all the way to the donor's angle (limited by the torso), 0 = leave them
    smooth_rounds: int = 2
    gap: float = 0.45

    def as_dict(self):
        return {k: getattr(self, k) for k in self.__dataclass_fields__}


@dataclass
class Skinned:
    pos: np.ndarray            # (n, 3) world, rest pose
    uv: np.ndarray             # (n, 2) fractions
    nrm: np.ndarray            # (n, 3)
    bone: np.ndarray           # (n,)
    faces: np.ndarray          # (m, 3), counter-clockwise outward
    caps: int = 0
    cut_faces: int = 0
    notes: list = field(default_factory=list)
    arm_angle: dict = field(default_factory=dict)


def auto_params(info: A.AlignInfo, roles: Roles) -> SkinParams:
    lm, dl = info.landmarks_src, info.landmarks_dst
    p = SkinParams()
    p.z_apex = float(lm.apex if lm.apex is not None else dl["apex"])
    p.head_z = float(lm.neck if lm.neck is not None else dl["neck"])
    p.crotch_z = float(lm.crotch if lm.crotch is not None else dl["crotch"])
    p.clav_z = float(roles.joints["L_clav"][2])
    return p


def _row_edges(pos, faces, mid_x, par: SkinParams, ground, top):
    """The torso's left and right edge per silhouette row below the armpit: (z0, step, xl, xr, separated flag)."""
    sil, org = A.front_silhouette(pos, faces, ground - 1.0, top + 1.0, mid_x)
    zs = np.arange(ground + 0.25 * (top - ground), par.z_apex + 0.01, 1.0 / A.PPU)
    xl = np.full(len(zs), np.nan)
    xr = np.full(len(zs), np.nan)
    for i, z in enumerate(zs):
        r = A.row_runs(sil, org, z, gap=par.gap)
        # the body's own runs, by count and order: with two runs there are only legs; with more, the arms are the outer runs and the body
        # is the middle one (an odd count) or the middle two (the legs parted)
        n = len(r)
        if n <= 2:
            continue
        r = sorted(r)
        keep = [r[n // 2]] if n % 2 == 1 else [r[n // 2 - 1], r[n // 2]]
        xl[i] = min(a for a, b in keep)
        xr[i] = max(b for a, b in keep)
    sep = ~np.isnan(xl)
    return zs, xl, xr, sep


def _fill(zs, xl, xr, sep, fallback_hw, mid_x):
    if not sep.any():
        return np.full(len(zs), mid_x - fallback_hw), np.full(len(zs), mid_x + fallback_hw)
    idx = np.nonzero(sep)[0]
    fl = np.interp(np.arange(len(zs)), idx, xl[idx])
    fr = np.interp(np.arange(len(zs)), idx, xr[idx])
    # a moving median over about two units takes the bumps out
    k = max(1, int(1.0 * A.PPU))
    pl = np.pad(fl, k, mode="edge")
    pr = np.pad(fr, k, mode="edge")
    fl = np.array([np.median(pl[i:i + 2 * k + 1]) for i in range(len(fl))])
    fr = np.array([np.median(pr[i:i + 2 * k + 1]) for i in range(len(fr))])
    return fl, fr


class Regions:
    """The bone of every welded vertex and the groups the bones fall into, for the cut."""

    def __init__(self, mdl: Mdl, roles: Roles):
        self.mdl, self.roles = mdl, roles
        self.group = {}
        for b in roles.all_bones():
            self.group[b] = "T"
        for s in ("L", "R"):
            for b in roles.arms[s].values():
                self.group[b] = "A" + s
            for b in roles.legs[s].values():
                self.group[b] = "L" + s
        self.parent = {b: mdl.bones[b].parent for b in range(mdl.nbones)}

    def tree_dist(self, a: int, b: int) -> int:
        if a == b:
            return 0
        anc = {}
        x, d = a, 0
        while x >= 0:
            anc[x] = d
            x = self.parent[x]
            d += 1
        x, d = b, 0
        while x >= 0:
            if x in anc:
                return anc[x] + d
            x = self.parent[x]
            d += 1
        return 99

    def hit_parent(self, b: int) -> int:
        """The nearest ancestor that is a body bone (skipping bones that have no hitbox)."""
        p = self.parent[b]
        while p >= 0 and p not in self.group:
            p = self.parent[p]
        return p

    def cut_pair(self, a: int, b: int) -> bool:
        """Must a triangle that joins bones a and b be cut out? (They are in different limbs and not neighbours.)"""
        if a == b:
            return False
        ga, gb = self.group[a], self.group[b]
        if ga == gb:
            return False
        r = self.roles
        if ga == "T" or gb == "T":
            t, o = (a, b) if ga == "T" else (b, a)
            og = self.group[o]
            if og[0] == "A":
                s = og[1]
                if o == r.arms[s]["clav"] and (t in (r.neck, r.spine[-1], r.spine[-2] if len(r.spine) > 1 else r.spine[-1], r.head)):
                    return False
                return True
            if og[0] == "L":
                s = og[1]
                return not (o == r.legs[s]["thigh"] and t == r.pelvis)
        return True


def _signed_arm_angle(u_joint, z_joint, u_far, z_far):
    return float(np.degrees(np.arctan2(u_far - u_joint, z_joint - z_far)))


def segment(pos, faces, mdl: Mdl, roles: Roles, par: SkinParams, info: A.AlignInfo, log=None):
    """Returns (labels per vertex (n,), rotated positions (n, 3), arm angle info). `pos` is the aligned mesh (n, 3)."""
    log = log or (lambda s: None)
    J = roles.joints
    mid = info.landmarks_dst["mid_x"]
    ground, top = float(pos[:, 2].min()), float(pos[:, 2].max())
    H = top - ground
    wid, wpos = topo.weld(pos)
    n = len(wpos)
    labels = np.full(n, roles.pelvis, dtype=np.int32)
    x, y, z = wpos[:, 0], wpos[:, 1], wpos[:, 2]
    # ---- arms
    zs, xl, xr, sep = _row_edges(pos, faces, mid, par, ground, top)
    fl, fr = _fill(zs, xl, xr, sep, 0.095 * H, mid)
    row = np.clip(np.round((z - zs[0]) * A.PPU).astype(np.int64), 0, len(zs) - 1)
    tol = 0.05
    z_arm_lo = float(zs[np.nonzero(sep)[0].min()]) - 1.0 if sep.any() else ground + 0.45 * H
    arm = ((x < fl[row] - tol) | (x > fr[row] + tol)) & (z > max(z_arm_lo, ground + 0.28 * H)) & (z < par.head_z - 0.5)
    side_L = x > mid
    # ---- legs: a cone below each hip joint, below the hip height
    leg = np.zeros(n, dtype=bool)
    for s, sl in (("L", side_L), ("R", ~side_L)):
        T = J["%s_thigh" % s]
        d = wpos - T
        ang = np.degrees(np.arctan2(np.hypot(d[:, 0], d[:, 1]), -d[:, 2]))
        leg |= sl & (d[:, 2] < 0) & (ang <= par.hip_cone_deg) & ~arm
    # ---- arm rotation toward the donor's angle
    angles = {}
    new_pos = wpos.copy()
    for s, sl in (("L", side_L), ("R", ~side_L)):
        U, W = J["%s_upper" % s], J["%s_hand" % s]
        want = _signed_arm_angle(abs(U[0] - mid), U[2], abs(W[0] - mid), W[2])
        m = arm & sl & (z < par.z_apex - 3.0)
        if m.sum() < 8:
            angles[s] = (None, want, 0.0)
            continue
        zz = z[m]
        uu = np.abs(x[m] - mid)
        # the arm's angle: slope of its lateral position against height, away from the shoulder
        k = np.polyfit(zz, uu, 1)[0]
        have = float(np.degrees(np.arctan(-k)))
        delta = (want - have) * par.arm_turn
        used = 0.0
        if abs(delta) > 1.0:
            sign = 1.0 if s == "L" else -1.0
            # weight ramp: 0 at the armpit height plus two, 1 four units below it
            wgt = np.clip((par.z_apex + 2.0 - z) / 6.0, 0.0, 1.0) * (arm & sl)
            step = 1.0 if delta > 0 else -1.0
            best = 0.0
            cand = 0.0
            while abs(cand) <= abs(delta) + 1e-9:
                th = np.radians(cand) * wgt
                du = (wpos[:, 0] - U[0]) * sign
                dz = wpos[:, 2] - U[2]
                nu = du * np.cos(th) - dz * np.sin(th)
                nz = du * np.sin(th) + dz * np.cos(th)
                tx = U[0] + nu * sign
                tzz = U[2] + nz
                sel = arm & sl & (z < par.z_apex - 3.0)
                r2 = np.clip(np.round((tzz[sel] - zs[0]) * A.PPU).astype(np.int64), 0, len(zs) - 1)
                inner_edge = np.where(sign > 0, tx[sel] - fr[r2], fl[r2] - tx[sel])
                if np.mean(inner_edge < -0.3) > 0.01:
                    break
                best = cand
                cand += step
            used = best
            th = np.radians(best) * wgt
            sign = 1.0 if s == "L" else -1.0
            du = (wpos[:, 0] - U[0]) * sign
            dz = wpos[:, 2] - U[2]
            nu = du * np.cos(th) - dz * np.sin(th)
            nz = du * np.sin(th) + dz * np.cos(th)
            sel = arm & sl
            new_pos[sel, 0] = U[0] + nu[sel] * sign
            new_pos[sel, 2] = U[2] + nz[sel]
        angles[s] = (have, want, used)
        log("%s arm: mesh angle %.1f deg, donor %.1f deg, turned %.1f deg" % (s, have, want, used))
    wp = new_pos
    x, y, z = wp[:, 0], wp[:, 1], wp[:, 2]
    # ---- the arm bones
    for s, sl in (("L", side_L), ("R", ~side_L)):
        a = roles.arms[s]
        C, U, E, W = (J["%s_clav" % s], J["%s_upper" % s], J["%s_fore" % s], J["%s_hand" % s])
        m = arm & sl
        u_edge = abs(U[0] - mid)
        uu = np.abs(x - mid)
        lab = np.full(n, a["upper"], dtype=np.int32)
        lab[(z >= par.clav_z - 0.0) & (uu < u_edge)] = a["clav"]
        lab[(z >= par.z_apex) & (uu < u_edge)] = a["clav"]
        dUE = (E - U) / np.linalg.norm(E - U)
        dEW = (W - E) / np.linalg.norm(W - E)
        nE = dUE + dEW
        nE /= np.linalg.norm(nE)
        beyond_elbow = ((wp - E) @ nE) > 0
        beyond_wrist = ((wp - W) @ dEW) > 0
        lab[beyond_elbow & (lab == a["upper"])] = a["fore"]
        lab[beyond_wrist & beyond_elbow] = a["hand"]
        labels[m] = lab[m]
    # ---- the leg bones
    for s, sl in (("L", side_L), ("R", ~side_L)):
        a = roles.legs[s]
        T, K, Ank = J["%s_thigh" % s], J["%s_calf" % s], J["%s_foot" % s]
        m = leg & sl
        dTK = (K - T) / np.linalg.norm(K - T)
        dKA = (Ank - K) / np.linalg.norm(Ank - K)
        nK = dTK + dKA
        nK /= np.linalg.norm(nK)
        cut = Ank[2] + (K[2] - Ank[2]) * par.ankle_mix * 0.5 + par.ankle_off
        lab = np.full(n, a["thigh"], dtype=np.int32)
        lab[((wp - K) @ nK) > 0] = a["calf"]
        lab[z < cut] = a["foot"]
        labels[m] = lab[m]
    # ---- head, neck, spine, pelvis for the rest
    rest = ~arm & ~leg
    sp = [roles.pelvis] + list(roles.spine)
    zj = [J["pelvis"][2]] + [J["spine%d" % i][2] for i in range(len(roles.spine))]
    bounds = [0.5 * (zj[i] + zj[i + 1]) for i in range(len(zj) - 1)]
    lab = np.full(n, sp[-1], dtype=np.int32)
    for i in range(len(sp) - 1, -1, -1):
        lab[z < (bounds[i] if i < len(bounds) else 1e9)] = sp[i]
    lab[z >= par.head_z] = roles.head
    labels[rest] = lab[rest]
    # shoulders outside the arm test but above the armpit and beside the neck: handled by `arm`; nothing more here
    return labels, wp, wid, angles


def fix_skips(labels, edges, reg: Regions, max_iter: int = 40):
    """Relabel until every edge within one limb joins one bone or a parent and child. Edges between limbs are left to the cut."""
    lab = labels.copy()
    for it in range(max_iter):
        a, b = lab[edges[:, 0]], lab[edges[:, 1]]
        bad = np.nonzero((a != b))[0]
        fixes = 0
        for e in bad:
            u, v = edges[e]
            la, lb = int(lab[u]), int(lab[v])
            if la == lb:
                continue
            if reg.group[la] != reg.group[lb]:
                continue
            if reg.tree_dist(la, lb) <= 1 or reg.hit_parent(la) == lb or reg.hit_parent(lb) == la:
                continue
            # a skip: pull the vertex of the farther-down bone up to the bone in between
            mid_bone = reg.hit_parent(la) if reg.tree_dist(reg.hit_parent(la), lb) < reg.tree_dist(la, lb) else reg.hit_parent(lb)
            if mid_bone < 0 or mid_bone not in reg.group:
                continue
            if mid_bone == reg.hit_parent(la) and reg.tree_dist(reg.hit_parent(la), lb) < reg.tree_dist(la, lb):
                lab[u] = mid_bone
            else:
                lab[v] = mid_bone
            fixes += 1
        if fixes == 0:
            break
    return lab


def vertex_normals(pos, faces):
    p0, p1, p2 = pos[faces[:, 0]], pos[faces[:, 1]], pos[faces[:, 2]]
    fn = np.cross(p1 - p0, p2 - p0)
    nrm = np.zeros_like(pos)
    for k in range(3):
        np.add.at(nrm, faces[:, k], fn)
    ln = np.linalg.norm(nrm, axis=1, keepdims=True)
    return nrm / np.maximum(ln, 1e-12)


def skin(pos, uv, faces, texture_rgb, mdl: Mdl, roles: Roles, par: SkinParams, info: A.AlignInfo, log=None) -> Skinned:
    """The whole of step 3 on an aligned mesh: returns the mesh ready to be written."""
    log = log or (lambda s: None)
    reg = Regions(mdl, roles)
    labels, wp, wid, angles = segment(pos, faces, mdl, roles, par, info, log)
    # move the real (unwelded) vertices to the rotated welded positions
    npos = wp[wid]
    wfaces = wid[faces]
    edges = topo.edges_of(wfaces)
    bones = roles.all_bones()
    idx = {b: i for i, b in enumerate(bones)}
    lab_i = np.array([idx[int(b)] for b in labels])
    sm = topo.majority_smooth(lab_i, edges, len(bones), par.smooth_rounds)
    labels = np.array([bones[i] for i in sm], dtype=np.int32)
    labels = fix_skips(labels, edges, reg)
    # cut the faces that join limbs that are not neighbours
    lv = labels[wid]
    cutmat = np.zeros((mdl.nbones, mdl.nbones), dtype=bool)
    for ba in bones:
        for bb in bones:
            cutmat[ba, bb] = reg.cut_pair(ba, bb)
    cuts = (cutmat[lv[faces[:, 0]], lv[faces[:, 1]]] | cutmat[lv[faces[:, 1]], lv[faces[:, 2]]]
            | cutmat[lv[faces[:, 2]], lv[faces[:, 0]]])
    kept = faces[~cuts]
    log("cut %d triangles that joined limbs that are not neighbours" % int(cuts.sum()))
    # drop little islands the cut leaves behind
    comps = topo.components(wid[kept], int(wid.max()) + 1)
    if len(comps) > 1:
        big = max(len(c) for c in comps)
        keep_idx = np.concatenate([np.array(c) for c in comps if len(c) >= max(12, big // 200)])
        dropped = len(kept) - len(keep_idx)
        kept = kept[np.sort(keep_idx)]
        if dropped:
            log("dropped %d triangles of loose pieces" % dropped)
    nrm = vertex_normals(npos, kept)
    # normals smooth across seams: average over welded groups
    wn = np.zeros((int(wid.max()) + 1, 3))
    np.add.at(wn, wid, nrm)
    ln = np.linalg.norm(wn, axis=1, keepdims=True)
    nrm = (wn / np.maximum(ln, 1e-12))[wid]
    bone_v = lv
    pos2, uv2, bone2, nrm2, faces2, caps = topo.cap_loops(npos, uv, bone_v, nrm, kept, wid, texture_rgb)
    log("closed %d holes" % caps)
    return Skinned(pos2, uv2, nrm2, bone2, faces2, caps, int(cuts.sum()), arm_angle=angles)
