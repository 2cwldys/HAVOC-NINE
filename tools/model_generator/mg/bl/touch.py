"""One mend of a named area of a made body, inside Blender (mg/touch.py): the mesh "h9_body" of NAME.blend is changed in place.

Run in two ways, the same code: in the Blender toolkit's own Blender (rust-blender-mcp, exec: this text with a call of touch() put at its
end), or by a plain background Blender (blender --background --python touch.py -- JOB.json, JOB {"blend" or null, "ask", "out"}).
With ask["mesh"] ({"pos", "tris", "bone"}) that mesh is taken in place of the file's.

ask: {"op", "amount", "by", "bone", "area": {"c": [x, y, z], "r": the radius, "bones": [the bones whose points may move]}}, in the
working frame (player units, Z up, the body faces -Y, his left is +X):
    smooth   the area relaxed, its volume kept (amount: rounds)
    spikes   only points standing far out of their neighbours pulled in (amount: rounds)
    push     out along the surface (amount: units; below 0: in)
    move     every point by "by" (units)
    holes    open edges closed
    part     the triangles "drop" (numbers) taken out and the edges they leave closed: what they joined comes apart
    bone     the points hung on "bone"
The change fades out toward the area's edge. Points in one place (the texture's seams) move as one. Answers with the mesh:
{"points", "moved", "most", "filled", "pos", "tris", "bone"}. ASCII only.
"""
import json

import bmesh
import bpy
import numpy as np

FADE = 0.35            # the share of the radius over which the change fades out


def _read(ob):
    me = ob.data
    n = len(me.vertices)
    P = np.zeros(n * 3)
    me.vertices.foreach_get("co", P)
    M = np.array(ob.matrix_world)
    P = P.reshape(n, 3) @ M[:3, :3].T + M[:3, 3]
    me.calc_loop_triangles()
    T = np.zeros(len(me.loop_triangles) * 3, dtype=np.int64)
    me.loop_triangles.foreach_get("vertices", T)
    names = {g.index: g.name for g in ob.vertex_groups}
    B, best = [""] * n, np.zeros(n)
    for v in me.vertices:
        for g in v.groups:
            if g.weight > best[v.index] and not names[g.group].startswith("h9_"):
                best[v.index], B[v.index] = g.weight, names[g.group]
    return P, T.reshape(-1, 3), B


def _weld(P):
    _, first, w = np.unique(np.round(P / 1e-3).astype(np.int64), axis=0, return_index=True, return_inverse=True)
    return first, w.reshape(-1)


def _near(n, tris):
    e = np.concatenate([tris[:, [0, 1]], tris[:, [1, 2]], tris[:, [2, 0]]])
    e = e[e[:, 0] != e[:, 1]]
    e = np.unique(np.concatenate([e, e[:, ::-1]]), axis=0)
    return e, np.maximum(np.bincount(e[:, 0], minlength=n), 1)[:, None]


def _bring(m):
    """The mesh of ask["mesh"] as the scene's only h9_body."""
    old = bpy.data.objects.get("h9_body")
    if old is not None:
        bpy.data.objects.remove(old, do_unlink=True)
    me = bpy.data.meshes.new("h9_body")
    P = np.array(m["pos"], dtype=float).reshape(-1, 3)
    me.from_pydata([tuple(p) for p in P.tolist()], [], np.array(m["tris"]).reshape(-1, 3).tolist())
    ob = bpy.data.objects.new("h9_body", me)
    bpy.context.scene.collection.objects.link(ob)
    for b in sorted(set(m["bone"])):
        ob.vertex_groups.new(name=b).add([i for i, x in enumerate(m["bone"]) if x == b], 1.0, "REPLACE")


def _close(bm, rim):
    """Holes with these edges round them closed, the new faces turned as their neighbours are; how many."""
    got = bmesh.ops.holes_fill(bm, edges=rim, sides=0)["faces"]
    bmesh.ops.reverse_faces(bm, faces=[f for f in got if sum(1 for e in f.edges if not e.is_contiguous) * 2 > len(f.edges)])
    bmesh.ops.triangulate(bm, faces=got)
    return len(got)


def touch(ask):
    if "mesh" in ask:
        _bring(ask["mesh"])
    ob = bpy.data.objects.get("h9_body") or next(o for o in bpy.data.objects if o.type == "MESH")
    P, T, B = _read(ob)
    first, w = _weld(P)
    Q, tris = P[first].copy(), w[T]
    e, cnt = _near(len(Q), tris)
    a = ask["area"]
    d = np.linalg.norm(Q - np.array(a["c"]), axis=1) / max(a["r"], 1e-6)
    on = np.clip((1.0 - d) / FADE, 0.0, 1.0)
    if a.get("bones"):
        ok = np.array([B[i] in a["bones"] for i in first], dtype=float)
        near = np.bincount(e[:, 0], weights=ok[e[:, 1]], minlength=len(Q)) / cnt[:, 0]
        on = on * ok * np.where(near < 1.0, 0.5 + 0.5 * near, 1.0)
    R, op, k, filled = Q.copy(), ask["op"], float(ask.get("amount") or 0.0), 0

    def mean(X):
        out = np.zeros_like(X)
        np.add.at(out, e[:, 0], X[e[:, 1]])
        return out / cnt

    if op == "smooth":
        for _ in range(int(np.clip(round(k or 4), 1, 30))):
            for s in (0.5, -0.52):                                 # there and back: rounds the surface, keeps its volume (Taubin)
                R += s * on[:, None] * (mean(R) - R)
    elif op == "spikes":
        for _ in range(int(np.clip(round(k or 3), 1, 20))):
            gap = mean(R) - R
            long = np.zeros((len(R), 1))
            np.add.at(long, e[:, 0], np.linalg.norm(R[e[:, 0]] - R[e[:, 1]], axis=1)[:, None])
            out = np.linalg.norm(gap, axis=1) / np.maximum(long / cnt, 1e-6)[:, 0]
            R += (np.clip((out - 0.55) / 0.3, 0.0, 1.0) * on * 0.6)[:, None] * gap
    elif op == "push":
        n = np.zeros_like(R)
        fn = np.cross(R[tris[:, 1]] - R[tris[:, 0]], R[tris[:, 2]] - R[tris[:, 0]])
        for c in range(3):
            np.add.at(n, tris[:, c], fn)
        n /= np.maximum(np.linalg.norm(n, axis=1), 1e-9)[:, None]
        n = 0.5 * (n + mean(n))
        R += np.clip(k, -6.0, 6.0) * on[:, None] * n
    elif op == "move":
        R += on[:, None] * np.clip(np.array(ask["by"], dtype=float), -12.0, 12.0)
    elif op not in ("holes", "bone", "part", "none"):
        raise ValueError("no such mend: %s" % op)
    me = ob.data
    moved = np.linalg.norm(R - Q, axis=1)
    if moved.max(initial=0.0) > 0.0:
        inv = np.linalg.inv(np.array(ob.matrix_world))
        X = R[w] @ inv[:3, :3].T + inv[:3, 3]
        me.vertices.foreach_set("co", X.reshape(-1))
        me.update()
    if op == "bone":
        g = ob.vertex_groups.get(ask["bone"]) or ob.vertex_groups.new(name=ask["bone"])
        go = [int(i) for i in np.nonzero(on[w] > 0.3)[0]]
        for other in ob.vertex_groups:
            other.remove(go)
        g.add(go, 1.0, "REPLACE")
        moved = (on > 0.3).astype(float)
    if op == "part":
        bm = bmesh.new()
        bm.from_mesh(me)
        bm.faces.ensure_lookup_table()
        drop = [bm.faces[i] for i in ask["drop"]]
        rim = {x for f in drop for x in f.edges}
        bmesh.ops.delete(bm, geom=drop, context="FACES")
        rim = [x for x in rim if x.is_valid and x.is_boundary]
        filled = _close(bm, rim)
        bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
        bm.to_mesh(me)
        me.update()
        bm.free()
        moved = np.ones(1)
    if op == "holes":
        bm = bmesh.new()
        bm.from_mesh(me)
        bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=1e-3)
        c = np.array(a["c"])
        rim = [x for x in bm.edges if x.is_boundary and np.linalg.norm(np.array(ob.matrix_world @ ((x.verts[0].co + x.verts[1].co) * 0.5)) - c) <= a["r"]]
        if rim:
            filled = _close(bm, rim)
            bm.to_mesh(me)
            me.update()
        bm.free()
    P2, T2, B2 = _read(ob)
    return {"points": int((moved > 1e-6).sum()), "moved": float(moved[moved > 1e-6].mean()) if (moved > 1e-6).any() else 0.0,
            "most": float(moved.max(initial=0.0)), "filled": filled,
            "pos": [round(float(x), 5) for x in P2.reshape(-1)], "tris": [int(x) for x in T2.reshape(-1)], "bone": B2}


def main():
    import sys
    with open(sys.argv[sys.argv.index("--") + 1], "r", encoding="ascii") as f:
        job = json.load(f)
    if job["blend"]:
        bpy.ops.wm.open_mainfile(filepath=job["blend"])
    r = touch(job["ask"])
    with open(job["out"], "w", encoding="ascii") as f:
        json.dump(r, f)
    print("H9TOUCH %d points, %d faces filled" % (r["points"], r["filled"]))


main()
