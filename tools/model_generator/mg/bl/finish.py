"""Run inside Blender (mg/blender.py starts it: blender --background --factory-startup --python finish.py -- JOB.json).

mode "build": the fitted body (points, quads, the head's weights) and the skeleton (bones: name, head, tail, parent, deform) in
from JOB's .npz, all in h9modelgen's working frame (player units, Z up). Blender:
    0  makes mittens of the hands (the .npz's "hand_L", "hand_R": each hand's points): the hand's faces are taken out and the
       closed convex hull of its points put in their place, one solid piece with the thumb (a 2000 triangle cut-down mangles
       five thin fingers, and they tear when the skeleton's fingers curl); the open wrist is closed
    1  makes the mesh, closes its holes (the eyes' and the mouth's openings of the base body) and makes it one closed surface
    2  makes the armature from the bones and binds the mesh to it with automatic weights (bone heat), every point weighted
    3  cuts the mesh down to the triangle budget (Decimate, collapse, mirrored across X; the weights go along) and triangulates it
    4  saves NAME.blend (the mesh bound to the armature, for fixing by hand through the Blender MCP)
mode "export": opens a .blend made by "build" (and maybe fixed by hand) and only reads it out.
Both write OUT.npz: pos (n, 3), tris (m, 3), bone (n,) the index into the bones of the point's heaviest one, weight (n,) that
bone's share, and JOB's bone names in order.

Only Blender's own Python (bpy, bmesh, numpy). ASCII only.
"""
import json
import sys

import bmesh
import bpy
import numpy as np


def job():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    with open(argv[0], "r", encoding="ascii") as f:
        return json.load(f)


def clear():
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    for coll in (bpy.data.meshes, bpy.data.armatures, bpy.data.cameras, bpy.data.lights, bpy.data.materials):
        for d in list(coll):
            coll.remove(d)


def hull_tris(P):
    """The convex hull of points P as triangles of indices into P (outward). Points closer than 0.01 units count as one (two
    points in one place give the hull faces of no area and edges shared three ways)."""
    key = np.round(np.asarray(P, dtype=np.float64) / 0.01).astype(np.int64)
    _, first = np.unique(key, axis=0, return_index=True)
    first = np.sort(first)
    bm = bmesh.new()
    vs = [bm.verts.new(tuple(map(float, P[i]))) for i in first]
    for j, v in enumerate(vs):
        v.index = j
    res = bmesh.ops.convex_hull(bm, input=vs, use_existing_faces=False)
    hull = [f for f in res["geom"] if isinstance(f, bmesh.types.BMFace)]
    for g in res["geom_interior"] + res["geom_unused"]:
        if isinstance(g, bmesh.types.BMVert) and g.is_valid and not g.link_faces:
            bm.verts.remove(g)
    bmesh.ops.triangulate(bm, faces=[f for f in bm.faces])
    bmesh.ops.dissolve_degenerate(bm, dist=1e-4, edges=bm.edges[:])
    bmesh.ops.triangulate(bm, faces=[f for f in bm.faces])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    out = [tuple(int(first[v.index]) for v in f.verts) for f in bm.faces if len(f.verts) == 3]
    bm.free()
    return out


def mittens(quads, groups):
    """The faces with each hand's faces taken out and its convex hull put in (indices of the same points)."""
    faces = [tuple(int(i) for i in q) for q in quads]
    for g in groups:
        g = np.asarray(g, dtype=np.int64)
        if len(g) < 8:
            continue
        inside = set(int(i) for i in g)
        faces = [f for f in faces if not all(i in inside for i in f)]
        # the hull from the hand's points the forearm does not keep: the forearm's open end stays a clean loop (closed by
        # make_mesh), the mitten a closed piece of its own over it
        kept = set(i for f in faces for i in f)
        hg = np.asarray([i for i in g if int(i) not in kept], dtype=np.int64)
        if len(hg) >= 8:
            faces += [tuple(int(hg[i]) for i in t) for t in hull_tris(np.asarray(POS)[hg])]
    return faces


def make_mesh(name, pos, quads, paint=None, fill_holes=True, outward=True):
    me = bpy.data.meshes.new(name)
    me.from_pydata([tuple(map(float, p)) for p in pos], [], [tuple(int(i) for i in q) for q in quads])
    me.validate()
    me.update()
    if paint is not None:
        # where each point was in the pictures, carried through the cut-down as two UV maps (x, y) and (z, 0), which Decimate keeps
        vi = np.zeros(len(me.loops), dtype=np.int64)
        me.loops.foreach_get("vertex_index", vi)
        for nm, cols in (("h9_pxy", (0, 1)), ("h9_pz", (2, None))):
            uv = me.uv_layers.new(name=nm)
            a = np.zeros((len(vi), 2))
            a[:, 0] = paint[vi, cols[0]]
            if cols[1] is not None:
                a[:, 1] = paint[vi, cols[1]]
            uv.data.foreach_set("uv", a.reshape(-1))
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    bm = bmesh.new()
    bm.from_mesh(me)
    open_edges = [e for e in bm.edges if e.is_boundary]
    filled = 0
    if open_edges and fill_holes:
        res = bmesh.ops.holes_fill(bm, edges=open_edges, sides=0)
        filled = len(res.get("faces", []))
    if outward:                             # (the carve path's mesh faces the right way already, and Blender can guess an open piece wrong)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    me.update()
    return ob, filled


def make_armature(bones):
    arm = bpy.data.armatures.new("skeleton")
    ob = bpy.data.objects.new("skeleton", arm)
    bpy.context.scene.collection.objects.link(ob)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.object.mode_set(mode="EDIT")
    eb = {}
    for b in bones:
        e = arm.edit_bones.new(b["name"])
        e.head = b["head"]
        e.tail = b["tail"]
        e.use_deform = bool(b["deform"])
        eb[b["name"]] = e
    for b in bones:
        if b["parent"] is not None and b["parent"] in eb:
            eb[b["name"]].parent = eb[b["parent"]]
            eb[b["name"]].use_connect = False
    bpy.ops.object.mode_set(mode="OBJECT")
    return ob


def bind(mesh_ob, arm_ob):
    bpy.ops.object.select_all(action="DESELECT")
    mesh_ob.select_set(True)
    arm_ob.select_set(True)
    bpy.context.view_layer.objects.active = arm_ob
    bpy.ops.object.parent_set(type="ARMATURE_AUTO")


def head_group(mesh_ob, head):
    g = mesh_ob.vertex_groups.new(name="h9_head")
    for i, w in enumerate(head):
        if w > 0.0:
            g.add([i], float(w), "REPLACE")
    return g


def drop_loose(mesh_ob):
    """Points on no face (a mitten's insides) dropped, after the weights went on by the points' numbers."""
    me = mesh_ob.data
    bm = bmesh.new()
    bm.from_mesh(me)
    loose = [v for v in bm.verts if not v.link_faces]
    if loose:
        bmesh.ops.delete(bm, geom=loose, context="VERTS")
    bm.to_mesh(me)
    bm.free()
    me.update()
    return len(loose)


def decimate(mesh_ob, target):
    tris = sum(len(p.vertices) - 2 for p in mesh_ob.data.polygons)
    if tris > target:
        m = mesh_ob.modifiers.new("h9_decimate", "DECIMATE")
        m.decimate_type = "COLLAPSE"
        m.ratio = float(target) / float(tris)
        m.use_symmetry = True
        m.symmetry_axis = "X"
        m.use_collapse_triangulate = True
        bpy.context.view_layer.objects.active = mesh_ob
        bpy.ops.object.modifier_move_to_index(modifier=m.name, index=0)
        bpy.ops.object.modifier_apply(modifier=m.name)
    t = mesh_ob.modifiers.new("h9_triangulate", "TRIANGULATE")
    bpy.context.view_layer.objects.active = mesh_ob
    bpy.ops.object.modifier_move_to_index(modifier=t.name, index=0)
    bpy.ops.object.modifier_apply(modifier=t.name)


def read_out(mesh_ob, names):
    me = mesh_ob.data
    n = len(me.vertices)
    pos = np.zeros(n * 3)
    me.vertices.foreach_get("co", pos)
    pos = pos.reshape(n, 3)
    # the armature's object transform is identity here: the mesh's points are in the working frame as sent
    mw = np.array(mesh_ob.matrix_world)
    pos = pos @ mw[:3, :3].T + mw[:3, 3]
    me.calc_loop_triangles()
    tris = np.zeros(len(me.loop_triangles) * 3, dtype=np.int64)
    me.loop_triangles.foreach_get("vertices", tris)
    tris = tris.reshape(-1, 3)
    gi = {g.index: g.name for g in mesh_ob.vertex_groups}
    want = {nm: i for i, nm in enumerate(names)}
    bone = np.full(n, -1, dtype=np.int64)
    weight = np.zeros(n)
    for v in me.vertices:
        for g in v.groups:
            nm = gi.get(g.group)
            if nm in want and g.weight > weight[v.index]:
                weight[v.index] = g.weight
                bone[v.index] = want[nm]
    paint = None
    if "h9_pxy" in me.uv_layers and "h9_pz" in me.uv_layers:
        vi = np.zeros(len(me.loops), dtype=np.int64)
        me.loops.foreach_get("vertex_index", vi)
        xy = np.zeros(len(vi) * 2)
        me.uv_layers["h9_pxy"].data.foreach_get("uv", xy)
        zz = np.zeros(len(vi) * 2)
        me.uv_layers["h9_pz"].data.foreach_get("uv", zz)
        paint = np.zeros((n, 3))
        cnt = np.zeros(n)
        np.add.at(paint, vi, np.stack([xy[0::2], xy[1::2], zz[0::2]], axis=1))
        np.add.at(cnt, vi, 1.0)
        paint /= np.maximum(cnt, 1.0)[:, None]
    return pos, tris, bone, weight, paint


def main():
    J = job()
    names = [b["name"] for b in J["bones"]]
    if J["mode"] == "export":
        bpy.ops.wm.open_mainfile(filepath=J["blend"])
        mesh_ob = bpy.data.objects.get("h9_body") or next(o for o in bpy.data.objects if o.type == "MESH")
        pos, tris, bone, weight, paint = read_out(mesh_ob, names)
        np.savez(J["out"], pos=pos, tris=tris, bone=bone, weight=weight, names=np.asarray(names), filled=0,
                 paint=pos if paint is None else paint)
        print("H9FINISH export: %d points, %d triangles, %d without a bone" % (len(pos), len(tris), int((bone < 0).sum())))
        return
    clear()
    z = np.load(J["npz"])
    global POS
    pos, paint = z["pos"], (z["paint"] if "paint" in z.files else None)
    POS = pos
    faces = z["quads"]
    groups = [z[k] for k in sorted(z.files) if k.startswith("hand_")]
    if groups:
        faces = mittens(faces, groups)
        print("H9FINISH mittens: %d hands, each its points' convex hull (%s points)" % (len(groups), ", ".join(str(len(g)) for g in groups)))
    mesh_ob, filled = make_mesh("h9_body", pos, faces, paint, J.get("fill_holes", True), J.get("outward", True))
    head_group(mesh_ob, z["head"])
    arm_ob = make_armature(J["bones"])
    if J.get("weights") == "makehuman" and "weights" in z.files:
        W = z["weights"]
        for bi, b in enumerate(J["bones"]):
            col = W[:, bi]
            on = np.nonzero(col > 0.005)[0]
            if len(on) == 0:
                continue
            g = mesh_ob.vertex_groups.new(name=b["name"])
            for i in on:
                g.add([int(i)], float(col[i]), "REPLACE")
        mesh_ob.parent = arm_ob
        m = mesh_ob.modifiers.new("Armature", "ARMATURE")
        m.object = arm_ob
        print("H9FINISH weights: MakeHuman's own, on %d bones" % len(mesh_ob.vertex_groups))
    else:
        bind(mesh_ob, arm_ob)
        print("H9FINISH weights: Blender's automatic (bone heat)")
    dropped = drop_loose(mesh_ob)
    if dropped:
        print("H9FINISH mittens: %d points inside the hands dropped" % dropped)
    decimate(mesh_ob, int(J["triangles"]))
    pos, tris, bone, weight, paint = read_out(mesh_ob, names)
    bpy.context.preferences.filepaths.save_version = 0        # no NAME.blend1 beside it
    bpy.ops.wm.save_as_mainfile(filepath=J["blend"])
    np.savez(J["out"], pos=pos, tris=tris, bone=bone, weight=weight, names=np.asarray(names), filled=filled,
             paint=pos if paint is None else paint)
    print("H9FINISH build: %d holes' faces filled, %d points, %d triangles, %d without a bone" % (filled, len(pos), len(tris),
                                                                                                 int((bone < 0).sum())))


main()
