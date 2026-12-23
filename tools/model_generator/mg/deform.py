"""How badly the made model deforms when the skeleton's animations play.

GoldSrc moves every point with its one bone: a point bound to bone b in the bind pose (matrices M0) is at M[b] M0[b]^-1 p in
any other pose (matrices M). So the made model is posed here exactly as the engine will pose it, without writing a file.

Key frames: KEYS (idle, walk, run, crouch walk, jump, a shooting stance), each animation found by its name, FRAMES frames of it
spread over its length (the aiming blend in the middle). Per triangle, against the bind pose:

    stretch   the most any of its edges grew or shrank (|length / bound length - 1|, at most 2)
    area      |area / bound area - 1| (at most 2)
    flip      1 when it turned over against the way its bone turned it (its normal against its bone's turn of the bound normal)
    crease    the most the angle to a neighbouring triangle changed, over 90 degrees (at most 1)

    a triangle's deformation = stretch + area + 3 x flip + crease
    bloat     per band of the body (BANDS bands of its bound height), |surface area / bound surface area - 1|, the mean of
              the bands

One number to lower: the area weighted mean of the triangles' deformation plus half the bloat, averaged over the key frames.
The report adds each animation's number, the share of flipped triangles, the 99th percentile, and the worst parts: the bones
whose triangles deform the most (a triangle belongs to the bone most of its corners hang on) and the worst band.
Parts passing through each other (a coat through a leg) are not measured.
ASCII only.
"""
from __future__ import annotations

import re

import numpy as np

KEYS = (("idle", r"^standard_idle$|^idle$|idle"), ("walk", r"^walk"), ("run", r"^run"),
        ("crouch walk", r"crawl|crouch.?walk|duck.?walk"), ("jump", r"^standard_jump$|jump"),
        ("shooting", r"^aim_twohanded$|^shoot_twohanded$|aim|shoot"))
FRAMES = 5
BANDS = 10
WORDS = (("Bacino", "pelvis"), ("Coscia", "thigh"), ("Polpaccio", "calf"), ("Piede", "foot"), ("Dorso", "spine"),
         ("Collo", "neck"), ("Testa", "head"), ("Clavicola", "clavicle"), ("Braccio superiore", "upper arm"),
         ("Avambraccio", "forearm"), ("Mano", "hand"), (" SX ", " left "), (" DX ", " right "))


def plain(name: str) -> str:
    """A bone's name with the Italian Biped words in English (Bip01 SX Coscia -> left thigh)."""
    s = " " + name.replace("Bip01", "").strip() + " "
    for a, b in WORDS:
        s = s.replace(a, b)
    return " ".join(s.split()) or name


def key_frames(mdl) -> list:
    """[(word, sequence number, name, [frames])] of the key animations the skeleton has."""
    out, taken = [], set()
    for word, pat in KEYS:
        rx = re.compile(pat, re.I)
        for i, q in enumerate(mdl.sequences):
            if i in taken or q["seqgroup"] or q["numframes"] <= 0 or not rx.search(q["label"]):
                continue
            n = q["numframes"]
            fr = sorted({int(round(x)) for x in np.linspace(0, max(0, n - 2), FRAMES)})
            out.append((word, i, q["label"], fr))
            taken.add(i)
            break
    return out


def _weld(pos):
    key = np.round(pos / 1e-4).astype(np.int64)
    _, first, wid = np.unique(key, axis=0, return_index=True, return_inverse=True)
    return wid.reshape(-1), first


def _normals(P, wf):
    n = np.cross(P[wf[:, 1]] - P[wf[:, 0]], P[wf[:, 2]] - P[wf[:, 0]])
    a = np.linalg.norm(n, axis=1)
    return n / np.maximum(a, 1e-12)[:, None], 0.5 * a


class Measure:
    """Everything that stays the same between candidates of one mesh: the key frames' bone matrices and the mesh's welded
    topology. call(pos, bone) -> report."""

    def __init__(self, mdl, bind_seq, faces, pos_bound, keys=None):
        self.mdl = mdl
        self.keys = key_frames(mdl) if keys is None else keys
        self.M0 = mdl.rest_world() if bind_seq is None else mdl.pose(bind_seq, 0.0)
        self.poses = []
        for word, si, name, frs in self.keys:
            for fr in frs:
                self.poses.append((word, mdl.pose(si, float(fr), 0.5)))
        self.wid, first = _weld(pos_bound)
        wf = self.wid[faces]
        ok = (wf[:, 0] != wf[:, 1]) & (wf[:, 1] != wf[:, 2]) & (wf[:, 0] != wf[:, 2])
        self.wf = wf[ok]
        self.nw = int(self.wid.max()) + 1
        # each welded point's first vertex, for its position and bone
        self.first = first
        e = np.concatenate([self.wf[:, [0, 1]], self.wf[:, [1, 2]], self.wf[:, [2, 0]]])
        fi = np.tile(np.arange(len(self.wf)), 3)
        key = np.sort(e, axis=1)
        uk, inv, cnt = np.unique(key, axis=0, return_inverse=True, return_counts=True)
        inv = inv.reshape(-1)
        self.edges = uk
        self.tri_edges = inv.reshape(3, -1).T                                  # (t, 3) edge ids
        two = np.nonzero(cnt == 2)[0]
        order = np.argsort(inv, kind="stable")
        starts = np.searchsorted(inv[order], two)
        self.pair = np.stack([fi[order[starts]], fi[order[starts + 1]]], axis=1)   # (k, 2) faces across a shared edge
        self.pair_edge = two

    def __call__(self, pos, bone) -> dict:
        P0 = pos[self.first]
        B = bone[self.first]
        R0, t0 = self.M0[B][:, :, :3], self.M0[B][:, :, 3]
        local = np.einsum("nba,nb->na", R0, P0 - t0)                            # R0^T (p - t0)
        wf = self.wf
        n0, a0 = _normals(P0, wf)
        l0 = np.linalg.norm(P0[self.edges[:, 0]] - P0[self.edges[:, 1]], axis=1)
        d0 = np.einsum("kc,kc->k", n0[self.pair[:, 0]], n0[self.pair[:, 1]])
        th0 = np.arccos(np.clip(d0, -1, 1))
        tb = B[wf]
        maj = np.where(tb[:, 1] == tb[:, 2], tb[:, 1], tb[:, 0])                # the bone most of its corners hang on
        z = P0[:, 2]
        zl, zh = float(z.min()), float(z.max())
        band = np.clip(((P0[wf].mean(axis=1)[:, 2] - zl) / max(zh - zl, 1e-9) * BANDS).astype(np.int64), 0, BANDS - 1)
        A0b = np.bincount(band, weights=a0, minlength=BANDS)
        W = a0 / max(a0.sum(), 1e-12)
        rows, per_tri = [], np.zeros(len(wf))
        by_word = {}
        bandsum = np.zeros(BANDS)
        flips, each = [], []
        for word, M in self.poses:
            P = np.einsum("nab,nb->na", M[B][:, :, :3], local) + M[B][:, :, 3]
            n1, a1 = _normals(P, wf)
            l1 = np.linalg.norm(P[self.edges[:, 0]] - P[self.edges[:, 1]], axis=1)
            st_e = np.minimum(np.abs(l1 / np.maximum(l0, 1e-9) - 1.0), 2.0)
            stretch = st_e[self.tri_edges].max(axis=1)
            area = np.minimum(np.abs(a1 / np.maximum(a0, 1e-12) - 1.0), 2.0)
            Rm = M[maj][:, :, :3] @ np.transpose(self.M0[maj][:, :, :3], (0, 2, 1))
            expect = np.einsum("tab,tb->ta", Rm, n0)
            flip = (np.einsum("tc,tc->t", n1, expect) < 0).astype(np.float64)
            d1 = np.einsum("kc,kc->k", n1[self.pair[:, 0]], n1[self.pair[:, 1]])
            ch = np.minimum(np.abs(np.arccos(np.clip(d1, -1, 1)) - th0) / (np.pi / 2), 1.0)
            crease = np.zeros(len(wf))
            np.maximum.at(crease, self.pair[:, 0], ch)
            np.maximum.at(crease, self.pair[:, 1], ch)
            t = stretch + area + 3.0 * flip + crease
            A1b = np.bincount(band, weights=a1, minlength=BANDS)
            bl = np.abs(A1b / np.maximum(A0b, 1e-12) - 1.0)
            bandsum += bl
            score = float((W * t).sum()) + 0.5 * float(bl.mean())
            rows.append((word, score, float((W * stretch).sum()), float((W * area).sum()), float(flip.mean()),
                         float((W * crease).sum()), float(bl.mean()), float((W * flip).sum())))
            by_word.setdefault(word, []).append(score)
            per_tri += t
            each.append(t.astype(np.float32))
            flips.append(float(flip.mean()))
        nposes = max(1, len(self.poses))
        per_tri /= nposes
        bones_bad = []
        for b in np.unique(maj):
            s = maj == b
            bones_bad.append((float((a0[s] * per_tri[s]).sum() / max(a0[s].sum(), 1e-12)), int(b)))
        bones_bad.sort(reverse=True)
        bandsum /= nposes
        wb = int(np.argmax(bandsum))
        col = lambda k: float(np.mean([r[k] for r in rows])) if rows else 0.0  # noqa: E731
        return {
            "score": col(1), "stretch": col(2), "area": col(3), "flips": col(4), "crease": col(5), "bloat": col(6), "flip_area": col(7),
            "p99": float(np.percentile(per_tri, 99)) if len(per_tri) else 0.0,
            "per_animation": {w: float(np.mean(v)) for w, v in by_word.items()},
            "animations": [(w, n) for w, _, n, _ in self.keys],
            "worst_parts": [(plain(self.mdl.bones[b].name), round(s, 3)) for s, b in bones_bad[:4]],
            "worst_band": "%d%% to %d%% of the height" % (100 * wb // BANDS, 100 * (wb + 1) // BANDS),
            "per_triangle": per_tri, "welded_faces": wf, "pose_triangle": np.array(each).reshape(len(each), len(wf)),
        }


def summary(r: dict) -> str:
    return ("deformation %.3f (stretch %.3f, area %.3f, flipped %.1f%%, crease %.3f, bloat %.3f; 99%% of triangles under %.2f); "
            "worst: %s; worst band %s" % (r["score"], r["stretch"], r["area"], 100 * r["flips"], r["crease"], r["bloat"], r["p99"],
                                          ", ".join("%s %.2f" % w for w in r["worst_parts"][:3]), r["worst_band"]))


def public(r: dict) -> dict:
    return {k: (round(v, 4) if isinstance(v, float) else v) for k, v in r.items() if k not in ("per_triangle", "welded_faces", "pose_triangle")}
