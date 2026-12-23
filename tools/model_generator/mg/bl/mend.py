"""Run inside Blender (mg/blmend.py starts it: blender --background --factory-startup --python mend.py -- JOB.json).

The carved body's own mesh in, the same surface out with rings of points where a body bends: nothing here gives the body its shape.
JOB: {"in": .npz, "out": .npz}. The .npz in holds pos (n, 3), tris (m, 3), limb (n,) a number per point (0 the body, 1 to 4 the arms
and hands) and, per variant k, a row for each joint: "v<k>_J" (j, 3) the joint, "v<k>_f" (j, s, n) for each of s places to try, best first,
how far past the joint every point is (units, below 0: on the body's side), "v<k>_h" (j,) half the way from ring to ring, "v<k>_near" (j,)
the farthest a ring's middle may be from the joint, "v<k>_reach" (j,) the farthest a ring's points may be from its middle, "v<k>_labels"
(j, 5) which limb numbers a ring may run over.

A ring is a closed line on the surface along which every point is equally far past the joint (of all such lines the one nearest the joint
that is no wider than a limb). The surface is cut along both rings, what stood between them is taken out and one even strip is put in its
place (bridge), so a bend folds over that strip. A joint without two such rings, or whose cut would leave a hole or an edge shared three
ways, stays as it was.
Out, per variant: "v<k>_pos", "v<k>_tris", "v<k>_limb", "v<k>_ring" (n,) 0 or 2 j + 1 (the ring on the body's side of joint j) or 2 j + 2
(the ring past it), "v<k>_done" (j,), "v<k>_place" (j,) which of the places was taken. Prints one line a variant. ASCII only.
"""
import json
import sys

import bmesh
import bpy  # noqa: F401  (bmesh needs it loaded)
import numpy as np
from mathutils import Vector

WHY = []               # why the last joint was left as it was
EDGE = 0.12            # a ring's point keeps this share of its edge away from the edge's ends: no sliver beside it


def closed(bm):
    return all(len(e.link_faces) == 2 for e in bm.edges)


class Body:
    """The mesh being cut. Every point knows its limb, its ring and its row in `far` (how far past every joint it is, at every place)."""

    def __init__(self, P, F, limb, far):
        self.bm = bm = bmesh.new()
        for n in ("limb", "ring", "row"):
            bm.verts.layers.int.new(n)
        self.layers()
        vs = [bm.verts.new(tuple(map(float, p))) for p in P]
        for i, v in enumerate(vs):
            v[self.limb], v[self.row] = int(limb[i]), i
        for f in F:
            try:
                bm.faces.new([vs[int(i)] for i in f])
            except ValueError:              # the same triangle twice: the surface touches itself there
                pass
        bm.normal_update()
        self.far = [far[:, i] for i in range(len(P))]

    def layers(self):
        self.limb, self.ring, self.row = (self.bm.verts.layers.int[n] for n in ("limb", "ring", "row"))

    def back(self, bm):
        self.bm.free()
        self.bm = bm
        self.layers()


def lines(b, c, level):
    """The closed lines along which row entry c is `level`: [(faces, the edges crossed in order, where each is crossed)]."""
    val = {v: b.far[v[b.row]][c] - level for v in b.bm.verts}
    crossing = {}
    for f in b.bm.faces:
        e = [e for e in f.edges if (val[e.verts[0]] >= 0.0) != (val[e.verts[1]] >= 0.0)]
        if len(e) == 2:
            crossing[f] = e
    seen, out = set(), []
    for f0 in crossing:
        if f0 in seen:
            continue
        faces, edges, f, e = [], [], f0, crossing[f0][0]
        while f in crossing and f not in seen:
            seen.add(f)
            faces.append(f)
            edges.append(e)
            e = [x for x in crossing[f] if x is not e][0]
            nxt = [g for g in e.link_faces if g is not f]
            if len(nxt) != 1:
                break
            f = nxt[0]
        if f is f0 and len(faces) >= 5:
            t = []
            for e in edges:
                x, y = val[e.verts[0]], val[e.verts[1]]
                t.append(min(1.0 - EDGE, max(EDGE, x / (x - y))))
            out.append((faces, edges, t))
    return out


OWN = 1.6


def cut_ring(b, c, level, J, near, reach, labels, mark):
    """The surface cut along the ring at `level`: its edges, or None."""
    best, seen = None, []
    for faces, edges, t in lines(b, c, level):
        pts = [e.verts[0].co.lerp(e.verts[1].co, x) for e, x in zip(edges, t)]
        mid = sum(pts, Vector()) / len(pts)
        off, wide = (mid - J).length, max((p - mid).length for p in pts)
        limbs = {v[b.limb] for f in faces for v in f.verts}
        if off < 4.0 * near:
            seen.append("%d points, %.1f off, %.1f wide, limbs %s" % (len(pts), off, wide, sorted(limbs)))
        own = OWN if 0 not in limbs else 1.0        # wholly on the limb's own points: it cannot be the body, a wide sleeve is let through
        if off > near * own or wide > reach * own or any(not labels[k] for k in limbs) or any(v[b.ring] for f in faces for v in f.verts if v[b.ring] != mark - 1):
            continue
        if best is None or off - 0.5 * wide < best[0]:
            best = (off - 0.5 * wide, faces, edges, t)
    if best is None:
        WHY.append("no ring (%s)" % "; ".join(seen[:3]))
        return None
    _, faces, edges, ts = best
    new = []
    for e, t in zip(edges, ts):
        v0, v1 = e.verts
        row = b.far[v0[b.row]] * (1.0 - t) + b.far[v1[b.row]] * t
        row = row.copy()
        row[c] = level
        limb = v0[b.limb] if t < 0.5 else v1[b.limb]
        v = bmesh.utils.edge_split(e, v0, t)[1]
        v[b.limb], v[b.ring], v[b.row] = limb, mark, len(b.far)
        b.far.append(row)
        new.append(v)
    out = []
    for i, f in enumerate(faces):
        x, y = new[i], new[(i + 1) % len(new)]
        bmesh.utils.face_split(f, x, y)
        out.append(b.bm.edges.get((x, y)))
    if any(e is None for e in out):
        WHY.append("the ring could not be cut")
        return None
    bmesh.ops.triangulate(b.bm, faces=list({f for e in out for v in e.verts for f in v.link_faces if len(f.verts) > 3}),
                          quad_method="SHORT_EDGE", ngon_method="BEAUTY")
    return out


def cut_joint(b, j, c, J, h, near, reach, labels):
    J = Vector(J)
    e0 = cut_ring(b, c, -h, J, near, reach, labels, 2 * j + 1)
    e1 = cut_ring(b, c, h, J, near, reach, labels, 2 * j + 2) if e0 else None
    if e1 is None or not all(e.is_valid for e in e0):
        return False
    stop = set(e0) | set(e1)

    def past(f):
        """How far past the joint the face is: by its corner farthest from the middle of the two rings."""
        return max((b.far[v[b.row]][c] for v in f.verts), key=abs)
    todo = [f for e in e0 for f in e.link_faces if max(b.far[v[b.row]][c] for v in f.verts) > -h + 1e-9]
    between = set(todo)
    while todo:
        f = todo.pop()
        if abs(past(f)) > h + 1e-6:             # the strip runs on past its rings: not one limb
            WHY.append("the strip runs on past its rings")
            return False
        for e in f.edges:
            if e in stop:
                continue
            for g in e.link_faces:
                if g not in between:
                    between.add(g)
                    todo.append(g)
    if not between or not any(f in between for e in e1 for f in e.link_faces):
        WHY.append("the two rings are not one strip's")
        return False
    bmesh.ops.delete(b.bm, geom=list(between), context="FACES")
    if not all(e.is_valid and len(e.link_faces) == 1 for e in stop):
        WHY.append("the strip's edges are not free")
        return False
    new = bmesh.ops.bridge_loops(b.bm, edges=list(stop))["faces"]
    new = bmesh.ops.triangulate(b.bm, faces=new, quad_method="SHORT_EDGE", ngon_method="BEAUTY")["faces"]
    if sum(1 for e in stop if not e.is_contiguous) > len(stop) / 2:
        bmesh.ops.reverse_faces(b.bm, faces=new)
    if not all(e.is_contiguous for e in b.bm.edges):
        WHY.append("the strip is turned over")
        return False
    return True


def main():
    argv = sys.argv[sys.argv.index("--") + 1:]
    with open(argv[0], "r", encoding="ascii") as f:
        job = json.load(f)
    z = np.load(job["in"])
    P, F, limb = z["pos"], z["tris"], z["limb"]
    out = {}
    k = 0
    while "v%d_J" % k in z.files:
        Js, far, hs, near, reach, labels = (z["v%d_%s" % (k, s)] for s in ("J", "f", "h", "near", "reach", "labels"))
        places = far.shape[1] if len(Js) else 0
        b = Body(P, F, limb, far.reshape(len(Js) * places, len(P)))
        good = closed(b.bm)
        done, place = np.zeros(len(Js), dtype=np.int64), np.full(len(Js), -1, dtype=np.int64)
        for j in range(len(Js)):
            WHY.clear()
            for s in range(places):
                keep = b.bm.copy()
                try:
                    ok = cut_joint(b, j, j * places + s, Js[j], float(hs[j]), float(near[j]), float(reach[j]), labels[j])
                    if ok and good and not closed(b.bm):
                        WHY.append("not closed after the cut")
                        ok = False
                except Exception as e:  # noqa: BLE001
                    WHY.append("%s: %s" % (type(e).__name__, e))
                    ok = False
                if ok:
                    done[j], place[j] = 1, s
                    keep.free()
                    break
                b.back(keep)
            if not done[j]:
                print("H9MEND   joint %d stays: %s" % (j, " | ".join(dict.fromkeys(WHY))))
        bm = b.bm
        loose = [v for v in bm.verts if not v.link_faces]
        if loose:
            bmesh.ops.delete(bm, geom=loose, context="VERTS")
        bm.verts.index_update()
        out["v%d_pos" % k] = np.array([tuple(v.co) for v in bm.verts], dtype=np.float64)
        out["v%d_limb" % k] = np.array([v[b.limb] for v in bm.verts], dtype=np.int64)
        out["v%d_ring" % k] = np.array([v[b.ring] for v in bm.verts], dtype=np.int64)
        out["v%d_tris" % k] = np.array([[v.index for v in f.verts] for f in bm.faces], dtype=np.int64)
        out["v%d_done" % k], out["v%d_place" % k] = done, place
        print("H9MEND rings %d: %d of %d joints, %d triangles from %d, closed %s" % (k, int(done.sum()), len(Js), len(bm.faces), len(F), closed(bm)))
        bm.free()
        k += 1
    np.savez(job["out"], **out)


main()
